#include "app.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_heap_caps.h"
#include "esp_pm.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <inttypes.h>

static void send(const char *line)
{
    int n = strlen(line);
    if (usb_serial_jtag_write_bytes(line, n, pdMS_TO_TICKS(60)) != n)
        usb_serial_jtag_write_bytes("\n", 1, pdMS_TO_TICKS(10));
}
static void status(char *out, int n)
{
    snprintf(
        out, n,
        "@S {\"m\":%d,\"v\":\"2.1.0\",\"scr\":%d,\"bat\":%d,\"mv\":%d,\"usb\":%d,\"ch\":%d,"
        "\"cc\":%d,\"dim\":false,\"brightness\":%d,\"sleep\":%d,\"touch\":%d,\"imu\":%d,\"ble\":%d,"
        "\"fps\":%d,\"drawn\":%lu,\"skipped\":%lu,\"pixels\":%lu,\"steps\":%lu,\"heap\":%u,\"up\":%lu}\n",
        app.pet.clip, app.page, app.pct, app.mv, app.usb, app.charging, app.code, light_level(app.prefs),
        app.dark, app.touch_ok, app.imu_ok, app.linked, app.fps, (unsigned long)app.frames,
        (unsigned long)app.skipped, (unsigned long)app.pixels, (unsigned long)app.pet.steps,
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned long)now_ms());
}
static void command(char *line, char *out, int n)
{
    *out = 0;
    int64_t utc;
    int offset, id;
    if (sscanf(line, "time %" SCNd64 " %d", &utc, &offset) == 2)
        sync_clock(utc, offset);
    else if (!strcmp(line, "status"))
        status(out, n);
    else if (!strcmp(line, "home") || !strcmp(line, "phone") || !strcmp(line, "eyes") ||
             !strcmp(line, "menu")) {
        ui_wake();
        go(!strcmp(line, "home")   ? HOME
           : !strcmp(line, "eyes") ? LOOK
           : !strcmp(line, "menu") ? MENU
                                   : MOBILE);
    } else if (sscanf(line, "page %d", &id) == 1 && id >= 0 && id < LAST && id != ALERT && id != SOUND &&
               id != REPLIES) {
        ui_wake();
        go(id);
    } else if (sscanf(line, "mood %d", &id) == 1 && id >= 0 && id < MOOD_COUNT) {
        ui_wake();
        go(HOME);
        react(&app.pet, id, 3700, now_ms());
    } else if (!strcmp(line, "sleep")) {
        go(HOME);
        screen(false);
    }
}
static void usb_worker(void *arg)
{
    static char line[1024], response[1664];
    int len = 0;
    uint32_t report = 0;
    bool overflow = false;
    usb_serial_jtag_driver_config_t options = {.tx_buffer_size = 4096, .rx_buffer_size = 3072};
    if (usb_serial_jtag_driver_install(&options) != ESP_OK) {
        vTaskDelete(NULL);
        return;
    }
    esp_pm_lock_handle_t link = NULL;
    ESP_ERROR_CHECK(esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "usb-link", &link));
    bool active = false;
    uint32_t until = 0;
    for (;;) {
        if (active && due(now_ms(), until)) {
            active = false;
            esp_pm_lock_release(link);
        }
        // SOF monitoring can briefly miss frames under DMA/interrupt load.
        if (!active && !usb_serial_jtag_is_connected()) {
            len = 0;
            overflow = false;
            vTaskDelay(pdMS_TO_TICKS(300));
            continue;
        }
        uint8_t bytes[128];
        int n = usb_serial_jtag_read_bytes(bytes, sizeof bytes, pdMS_TO_TICKS(90));
        if (n > 0) {
            if (!active)
                esp_pm_lock_acquire(link);
            active = true;
            until = now_ms() + 4500;
        }
        for (int i = 0; i < n; i++) {
            char ch = bytes[i];
            if (ch == '\n') {
                if (len && !overflow) {
                    line[len] = 0;
                    lock();
                    command(line, response, sizeof response);
                    unlock();
                    if (*response)
                        send(response);
                }
                len = 0;
                overflow = false;
            } else if (ch != '\r') {
                if (len >= sizeof line - 1)
                    overflow = true;
                else
                    line[len++] = ch;
            }
        }
        if (due(now_ms(), report)) {
            lock();
            status(response, sizeof response);
            unlock();
            send(response);
            report = now_ms() + 2000;
        }
    }
}
void usb_start(void)
{
    xTaskCreatePinnedToCore(usb_worker, "usb", 7168, NULL, 5, NULL, 0);
}
