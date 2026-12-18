#pragma once
#include "core.h"
#include "lvgl.h"
#include "chat.h"
#include "gb.h"
#include "pug_motion.h"
LV_FONT_DECLARE(manrope)
typedef enum {
    HOME,
    MENU,
    CHAT,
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
    CARD_QR,
    INFO,
    CARE,
    GOAL,
    ALERT,
    LOOK,
    REMOTE,
    BADGE,
    LAST
} page_t;
typedef struct {
    settings_t prefs;
    pet_t pet;
    int pct, mv, code, zone, peak;
    bool usb, charging, dark, charge_rest, linked, connected, imu_ok, touch_ok, muted, sleeping;
    uint32_t frames, skipped, last_input, pixels, startup, alert_at, audio_bytes;
    int fps, unlocked, minutes;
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
void audio_stop_live(void);
bool audio_chunk(const char *, unsigned, unsigned *);
void audio_commit(void);
bool audio_busy(void);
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
