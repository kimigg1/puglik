#pragma once
#include "core.h"
#include "lvgl.h"
#include "gb.h"
#include "pug_motion.h"
LV_FONT_DECLARE(manrope)
typedef enum {
    HOME,
    MENU,
    MOBILE,
    CLOCK,
    FOCUS,
    TIMER,
    STEP,
    SOUND,
    SETTINGS,
    POWER,
    ANDROID,
    MUSIC,
    MESSAGES,
    WEATHER,
    BREATH,
    WATCH,
    GAMES,
    REACTION,
    DICE,
    COIN,
    LAMP,
    MOODS,
    MAZE,
    XO,
    CAMERA,
    INFO,
    CARE,
    GOAL,
    ALERT,
    LOOK,
    REMOTE,
    THEMES,
    LABYRINTH,
    HEARTS,
    ORACLE,
    ROUTE,
    CALENDAR,
    ALARMS,
    REPLIES,
    DETAILS,
    HISTORY,
    LAST
} page_t;
typedef struct {
    settings_t prefs;
    pet_t pet;
    int pct, mv, code, zone, peak;
    bool usb, charging, dark, charge_rest, linked, connected, imu_ok, touch_ok, face_down, inverted;
    uint32_t frames, skipped, last_input, pixels, startup, alert_at, last_sync;
    int fps, unlocked, minutes;
    int16_t az;
    int db;
    page_t page;
} state_t;
extern state_t app;
uint32_t now_ms(void);
void lock(void);
void unlock(void);
void go(page_t);
void ui_init(void);
void ui_tick(uint32_t);
void key_press(int);
void on_touch(bool, int, int);
void trigger_alert(const char *);
void display_init(void);
void set_light(void);
void screen(bool on);
void battery_poll(void);
void sensors_init(void);
void sensors_tick(uint32_t);
void audio_notify(void);
bool finger_down(void);
void audio_start(void);
void chirp(int pitch);
void motion_event(int);
void life_save(void);
void life_start(void);
void life_tick(uint32_t);
extern int joy[5];
void care(int, int);
void slide(bool);
void pointer(int, int, int, int);
void reset_links(void);
void ble_start(void);
void ble_tick(void);
void ble_media(int key);
void usb_start(void);
void persist(void);
void sync_clock(int64_t, int);
lv_obj_t *box(lv_obj_t *, int, int, int, int, int, uint32_t);
void eyes_init(lv_obj_t *);
void eyes_draw(uint32_t, float, float, bool);
void invalidate_eyes(void);
void ui_wake(void);
