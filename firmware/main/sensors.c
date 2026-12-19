#include "app.h"
#include "driver/i2c_master.h"
#include "driver/gpio.h"
#include "bsp/esp-bsp.h"
#include <math.h>

static i2c_master_dev_handle_t power, motion;
static i2c_master_dev_handle_t at(unsigned addr)
{
    i2c_master_bus_handle_t master = bsp_i2c_get_handle();
    i2c_master_dev_handle_t dev = NULL;
    i2c_device_config_t cfg = {
        .device_address = addr, .scl_speed_hz = 400000, .dev_addr_length = I2C_ADDR_BIT_LEN_7};
    if (i2c_master_probe(master, addr, 40) == ESP_OK)
        i2c_master_bus_add_device(master, &cfg, &dev);
    return dev;
}
static int read8(i2c_master_dev_handle_t dev, uint8_t reg)
{
    uint8_t x;
    return dev && i2c_master_transmit_receive(dev, &reg, 1, &x, 1, 25) == ESP_OK ? x : -1;
}
static bool write8(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t x)
{
    uint8_t cmd[] = {reg, x};
    return dev && i2c_master_transmit(dev, cmd, 2, 25) == ESP_OK;
}
void battery_poll(void)
{
    int a = read8(power, 0), b = read8(power, 1), level = read8(power, 0xa4);
    if (a < 0 || b < 0)
        return;
    app.usb = (a & 32) != 0;
    app.charging = ((b >> 5) & 3) == 1;
    app.pct = (a & 8) && level >= 0 && level <= 100 ? level : -1;
    int hi = read8(power, 0x34), lo = read8(power, 0x35);
    app.mv = hi < 0 || lo < 0 ? 0 : ((hi & 63) << 8) + lo;
    static int base = -1;
    static uint32_t started;
    uint32_t now = now_ms(), age = now - started;
    if (app.usb || app.pct < 1 || base < app.pct || (base > app.pct && age < 60000)) {
        base = app.pct;
        started = now;
        app.minutes = -1;
    } else if (base - app.pct >= 2 && age >= 120000) {
        app.minutes = (int)((int64_t)age * app.pct / 60000 / (base - app.pct));
    }
    if (app.pct >= 0)
        gb_battery(app.pct, app.charging);
}
void sensors_init(void)
{
    gpio_config_t button = {.pin_bit_mask = 1ULL, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    gpio_config(&button);
    power = at(0x34);
    if (power && read8(power, 3) == 0x4a) {
        // Gauge, VBAT ADC and short key IRQ. Charger settings are read-only.
        uint8_t r[] = {0x18, 0x30, 0x41}, mask[] = {8, 1, 8};
        for (int i = 0; i < 3; i++) {
            int old = read8(power, r[i]);
            if (old >= 0)
                write8(power, r[i], old | mask[i]);
        }
        write8(power, 0x49, 8);
        int val = read8(power, 0x62);
        if (val >= 0)
            app.code = val & 31;
    }
    battery_poll();
    motion = at(0x6b);
    if (!motion)
        motion = at(0x6a);
    app.imu_ok = read8(motion, 0) == 5 && write8(motion, 2, 64) && write8(motion, 3, 0x16) &&
                 write8(motion, 4, 0x56) && write8(motion, 8, 1);
}
void sensors_tick(uint32_t now)
{
    static uint32_t next_bat, next_motion, next_key, last_key;
    static bool held;
    static int mode = 1;
    if (due(now, next_bat)) {
        battery_poll();
        next_bat = now + (app.dark ? 15000 : 5000);
    }
    bool down = !gpio_get_level(0);
    if (down && !held && now - last_key > 220) {
        last_key = now;
        key_press(0);
    }
    held = down;
    if (due(now, next_key)) {
        next_key = now + 120;
        int irq = read8(power, 0x49);
        if (irq >= 0 && (irq & 8)) {
            write8(power, 0x49, 8);
            key_press(1);
        }
    }
    if (!app.imu_ok || !due(now, next_motion))
        return;
    int want = app.charge_rest
                   ? 0
                   : (!app.dark && (app.page == MAZE || app.page == HEARTS || app.page == LABYRINTH) ? 3 : 1);
    if (mode != want && write8(motion, 8, want))
        mode = want;
    next_motion = now + (app.dark ? 100 : mode == 3 ? 16 : eco(app.prefs, app.pct) ? 48 : 32);
    if (!mode)
        return;
    uint8_t start = 0x35;
    int16_t v[6];
    if (i2c_master_transmit_receive(motion, &start, 1, (uint8_t *)v, mode == 3 ? 12 : 6, 25) != ESP_OK)
        return;
    static uint32_t flat_since, fall_since, lift_since;
    static bool flipped;
    uint32_t old = app.pet.shake;
    int previous = app.pet.clip;
    uint32_t prev_until = app.pet.until, prev_next = app.pet.next;
    pet_move(&app.pet, v[0] / 8192.f, v[1] / 8192.f, v[2] / 8192.f, now);
    app.az = v[2];
    if (app.pet.shake != old) {
        if (app.prefs.no_shake || app.page != HOME) {
            app.pet.clip = previous;
            app.pet.until = prev_until;
            app.pet.next = prev_next;
        }
        if (!app.dark)
            motion_event(1);
    }
    if (v[2] < -6500 && !app.prefs.no_flip) {
        if (!flat_since)
            flat_since = now;
        if (!app.dark && app.page == HOME && now - flat_since > 950) {
            app.face_down = true;
            screen(false);
        }
    } else {
        flat_since = 0;
        if (app.face_down && v[2] > -3400) {
            app.face_down = false;
            if (!app.prefs.no_lift && !app.charge_rest)
                ui_wake();
        }
    }
    if (app.dark && !app.face_down && !app.charge_rest && !app.prefs.no_lift && now - app.last_input > 1200) {
        if (app.pet.last_g > .23f)
            lift_since = now;
        if (lift_since && now - lift_since < 650 && now - lift_since > 120 && v[2] > -1200 &&
            (abs(v[1]) > 2200 || abs(v[0]) > 2000)) {
            ui_wake();
            lift_since = 0;
        }
    }
    if (app.page == HOME && !app.dark && !app.prefs.no_flip) {
        if (v[1] < -6850 && !flipped) {
            react(&app.pet, MOOD_SPIN, 3100, now);
            flipped = true;
        }
        if (v[1] > -4200)
            flipped = false;
        if (abs(v[0]) + abs(v[1]) + abs(v[2]) < 3100) {
            if (!fall_since)
                fall_since = now;
            if (now - fall_since > 80)
                react(&app.pet, MOOD_AFRAID, 1900, now);
        } else
            fall_since = 0;
    }
    if (mode == 3) {
        app.pet.ax += v[4] * .000015f;
        app.pet.ay -= v[3] * .000015f;
    }
    if (app.pet.double_at && due(now, app.pet.double_at)) {
        app.pet.double_at = 0;
        if (app.page == HOME && app.pet.energy < .18f) {
            ui_wake();
            go(CLOCK);
        }
    }
}
