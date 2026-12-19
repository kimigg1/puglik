#include "app.h"
#include "bsp/esp-bsp.h"
#include "esp_timer.h"
#include "esp_pm.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <sys/time.h>

state_t app = {.pct = -1,
               .zone = 240,
               .code = -1,
               .minutes = -1,
               .prefs = {.level = 60, .timeout = 2, .sound = 1, .autoeco = 1, .fx = 1}};
static SemaphoreHandle_t gate;
static nvs_handle_t config;
uint32_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}
void lock(void)
{
    xSemaphoreTakeRecursive(gate, portMAX_DELAY);
}
void unlock(void)
{
    xSemaphoreGiveRecursive(gate);
}
void sync_clock(int64_t epoch, int zone)
{
    if (epoch < 1700000000LL || epoch > 4102444800LL || zone < -720 || zone > 840)
        return;
    app.zone = zone;
    app.last_sync = now_ms();
    struct timeval t = {.tv_sec = epoch};
    settimeofday(&t, NULL);
}
void persist(void)
{
    if (config && nvs_set_blob(config, "view", &app.prefs, sizeof app.prefs) == ESP_OK)
        nvs_commit(config);
}
static void load(void)
{
    if (nvs_flash_init() != ESP_OK || nvs_open("puglik2", NVS_READWRITE, &config) != ESP_OK)
        return;
    settings_t s = app.prefs;
    size_t n = sizeof s;
    if (nvs_get_blob(config, "view", &s, &n) == ESP_OK && (n == sizeof s || n == 10) && s.timeout < 5 &&
        s.color < 10 && s.theme < 4 && s.layout < 4 && s.style < 6 && s.mode < 3 && s.radio < 3 &&
        s.level >= 5 && s.level <= 100)
        app.prefs = s;
}
void app_main(void)
{
    gate = xSemaphoreCreateRecursiveMutex();
    load();
    esp_pm_config_t pm = {.max_freq_mhz = 240, .min_freq_mhz = 40, .light_sleep_enable = true};
    esp_pm_lock_handle_t boost, awake;
    ESP_ERROR_CHECK(esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "frame", &boost));
    ESP_ERROR_CHECK(esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "init", &awake));
    esp_pm_lock_acquire(awake);
    ESP_ERROR_CHECK(esp_pm_configure(&pm));
    esp_pm_lock_acquire(boost);
    ESP_ERROR_CHECK(bsp_i2c_init());
    display_init();
    sensors_init();
    int pins[] = {BSP_LCD_CS, BSP_LCD_RST, BSP_LCD_TOUCH_RST, BSP_POWER_AMP_IO, BSP_I2C_SDA, BSP_I2C_SCL, 0};
    for (int i = 0; i < sizeof pins / sizeof *pins; i++)
        gpio_sleep_sel_dis(pins[i]);
    gpio_wakeup_enable(0, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
    app.last_input = app.startup = now_ms();
    life_start();
    ui_init();
    audio_start();
    usb_start();
    ble_start();
    esp_pm_lock_release(boost);
    esp_pm_lock_release(awake);
    uint32_t last = now_ms(), count = 0;
    int64_t next = esp_timer_get_time();
    for (;;) {
        lock();
        uint32_t now = now_ms();
        sensors_tick(now);
        life_tick(now);
        if (app.dark && (finger_down() || (app.charge_rest && !app.usb)))
            ui_wake();
        ble_tick();
        now = now_ms();
        bool fast = !app.dark && (app.page == HOME || app.page == LOOK || app.page == HEARTS ||
                                  app.page == LABYRINTH || app.page == MAZE || app.page == MOODS ||
                                  app.prefs.mode == 2 || now - app.last_input < 800);
        if (fast)
            esp_pm_lock_acquire(boost);
        ui_tick(now);
        if (!app.dark) {
            lv_timer_handler();
            if (app.page == HOME || app.page == LOOK || app.page == MOODS)
                lv_refr_now(NULL);
        }
        if (fast)
            esp_pm_lock_release(boost);
        if (now - last >= 1000) {
            app.fps = (app.frames - count) * 1000 / (now - last);
            last = now;
            count = app.frames;
        }
        int period = app.dark ? (app.charge_rest ? 110000 : 80000)
                     : fast   ? 16667

                            : 20000;
        unlock();
        next += period;
        int64_t delay = next - esp_timer_get_time();
        if (delay < 0)
            next = esp_timer_get_time();
        vTaskDelay(pdMS_TO_TICKS(delay >= 1000 ? delay / 1000 : 1));
    }
}
