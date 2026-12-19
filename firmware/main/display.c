#include "app.h"
#include "bsp/esp-bsp.h"
#include "bsp/display.h"
#include "bsp/touch.h"
#include "esp_lcd_co5300.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_io.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define DMA_BYTES (466 * 2 * 18)
static esp_lcd_panel_handle_t panel;
static esp_lcd_panel_io_handle_t bus;
static esp_lcd_touch_handle_t tp;
static lv_display_t *disp;
static bool block_touch;
static void even_area(lv_event_t *ev)
{
    lv_area_t *r = lv_event_get_param(ev);
    r->x1 &= ~1;
    r->y1 &= ~1;
    r->x2 |= 1;
    r->y2 |= 1;
}
static bool IRAM_ATTR complete(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *evt, void *arg)
{
    lv_display_flush_ready(disp);
    return false;
}
static void flush(lv_display_t *d, const lv_area_t *r, uint8_t *buf)
{
    unsigned n = lv_area_get_size(r);
    app.pixels += n;
    lv_draw_sw_rgb565_swap(buf, n);
    if (esp_lcd_panel_draw_bitmap(panel, r->x1, r->y1, r->x2 + 1, r->y2 + 1, buf) != ESP_OK)
        lv_display_flush_ready(d);
}
static void touch(lv_indev_t *dev, lv_indev_data_t *data)
{
    static lv_point_t last;
    uint8_t count = 0;
    esp_lcd_touch_point_data_t pt;
    if (tp && esp_lcd_touch_read_data(tp) == ESP_OK)
        esp_lcd_touch_get_data(tp, &pt, &count, 1);
    if (!count)
        block_touch = false;
    if (count)
        last = (lv_point_t){pt.x, pt.y};
    data->point = last;
    data->state = (count && !block_touch) ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    on_touch(data->state == LV_INDEV_STATE_PRESSED, last.x, last.y);
}
static void reg(uint8_t cmd, const uint8_t *p)
{
    esp_lcd_panel_io_tx_param(bus, 0x02000000 | (cmd << 8), p, p ? 1 : 0);
}
void set_light(void)
{
    uint8_t v = light_level(app.prefs) * 255 / 100;
    reg(0x51, &v);
}
void screen(bool on)
{
    if (on == !app.dark)
        return;
    if (on) {
        reg(0x11, NULL);
        vTaskDelay(pdMS_TO_TICKS(125));
        set_light();
        esp_lcd_panel_disp_on_off(panel, true);
        block_touch = true;
        invalidate_eyes();
        lv_obj_invalidate(lv_screen_active());
    } else {
        esp_lcd_panel_disp_on_off(panel, false);
        reg(0x10, NULL);
    }
    app.dark = !on;
    audio_notify();
}
bool finger_down(void)
{
    if (!tp)
        return false;
    esp_lcd_touch_point_data_t pt;
    uint8_t n = 0;
    if (esp_lcd_touch_read_data(tp) == ESP_OK)
        esp_lcd_touch_get_data(tp, &pt, &n, 1);
    return n > 0;
}
void display_init(void)
{
    lv_init();
    lv_tick_set_cb(now_ms);
    const spi_bus_config_t pins = CO5300_PANEL_BUS_QSPI_CONFIG(BSP_LCD_PCLK, BSP_LCD_DATA0, BSP_LCD_DATA1,
                                                               BSP_LCD_DATA2, BSP_LCD_DATA3, DMA_BYTES);
    ESP_ERROR_CHECK(spi_bus_initialize(BSP_LCD_SPI_NUM, &pins, SPI_DMA_CH_AUTO));
    esp_lcd_panel_io_spi_config_t spi = CO5300_PANEL_IO_QSPI_CONFIG(BSP_LCD_CS, complete, NULL);
    spi.pclk_hz = 80000000;
    spi.trans_queue_depth = 3;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)BSP_LCD_SPI_NUM, &spi, &bus));
    // Waveshare 466x466 panel power sequence. Data outlives panel initialization.
    static const co5300_lcd_init_cmd_t init[] = {
        {0xfe, "\x20", 1, 0}, {0x19, "\x10", 1, 0}, {0x1c, "\xa0", 1, 0},       {0xfe, "\0", 1, 0},
        {0xc4, "\x80", 1, 0}, {0x3a, "\x55", 1, 0}, {0x35, "\0", 1, 0},         {0x53, "\x20", 1, 0},
        {0x51, "\0", 1, 0},   {0x63, "\xff", 1, 0}, {0x2a, "\0\6\1\xd7", 4, 0}, {0x2b, "\0\0\1\xd1", 4, 600},
        {0x11, NULL, 0, 600}, {0x29, NULL, 0, 0}};
    co5300_vendor_config_t opt = {
        .flags.use_qspi_interface = true, .init_cmds = init, .init_cmds_size = sizeof init / sizeof *init};
    esp_lcd_panel_dev_config_t cfg = {.bits_per_pixel = 16,
                                      .vendor_config = &opt,
                                      .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
                                      .reset_gpio_num = BSP_LCD_RST};
    ESP_ERROR_CHECK(esp_lcd_new_panel_co5300(bus, &cfg, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel, 6, 0));
    disp = lv_display_create(466, 466);
    void *a = heap_caps_malloc(DMA_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    void *b = heap_caps_malloc(DMA_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    assert(a);
    lv_display_set_buffers(disp, a, b, DMA_BYTES, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, flush);
    lv_display_add_event_cb(disp, even_area, LV_EVENT_INVALIDATE_AREA, NULL);
    bsp_display_cfg_t t = {.touch_flags = {.mirror_x = 1, .mirror_y = 1}};
    app.touch_ok = bsp_touch_new(&t, &tp) == ESP_OK;
    lv_indev_t *input = lv_indev_create();
    lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(input, touch);
    lv_timer_set_period(lv_indev_get_read_timer(input), 12);
    set_light();
}
