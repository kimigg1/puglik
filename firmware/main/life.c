#include "app.h"
#include "nvs.h"
#include <time.h>
#include <string.h>
#include <math.h>

int joy[5] = {82, 86, 75, 78, 50};
typedef struct {
    int v[5], steps, day;
    int64_t saved;
} snapshot_t;
static nvs_handle_t handle;
static int day, prev_steps;
static uint32_t last, checkpoint;
static bool dirty;
static int64_t restored;
void life_save(void)
{
    if (!handle || !dirty)
        return;
    snapshot_t s = {.steps = app.pet.steps, .day = day, .saved = time(NULL)};
    memcpy(s.v, joy, sizeof joy);
    if (nvs_set_blob(handle, "heart", &s, sizeof s) == ESP_OK && nvs_commit(handle) == ESP_OK)
        dirty = false;
}
void life_start(void)
{
    if (nvs_open("puglik2", NVS_READWRITE, &handle) != ESP_OK)
        return;
    size_t n = sizeof(snapshot_t);
    snapshot_t s;
    if (nvs_get_blob(handle, "heart", &s, &n) == ESP_OK && n == sizeof s) {
        for (int i = 0; i < 5; i++)
            joy[i] = LV_CLAMP(0, s.v[i], 100);
        app.pet.steps = prev_steps = LV_CLAMP(0, s.steps, 300000);
        day = s.day;
        restored = s.saved;
    }
    last = now_ms();
    checkpoint = last + 600000;
}
void care(int i, int delta)
{
    if (i < 0 || i > 4)
        return;
    int next = LV_CLAMP(0, joy[i] + delta, 100);
    dirty |= joy[i] != next;
    joy[i] = next;
}
void life_tick(uint32_t now)
{
    static uint32_t ticks, refresh, after;
    static bool charging, low;
    if (!due(now, refresh))
        return;
    refresh = now + 1000;
    int64_t utc = time(NULL);
    bool set = utc > 1700000000;
    int today = set ? (utc + app.zone * 60) / 86400 : day;
    int hour = set ? ((utc + app.zone * 60) / 3600) % 24 : 12;
    if (restored > 1700000000 && set) {
        if (utc > restored) {
            int dt = (int)LV_CLAMP(0, (utc - restored) / 3600, 12);
            care(0, -dt * 4);
            care(1, dt * 5);
            care(2, -dt * 3);
            care(3, -dt * 3);
        }
        restored = 0;
    }
    if (set && today != day) {
        if (day && today > day) {
            app.pet.steps = prev_steps = 0;
            care(4, -60);
        }
        day = today;
        dirty = true;
    }
    if (app.pet.steps - prev_steps >= 25) {
        int steps = app.pet.steps - prev_steps;
        care(4, steps / 25);
        care(2, 1);
        prev_steps = app.pet.steps;
        dirty = true;
    }
    if (now - last >= 60000) {
        last = now;
        ticks++;
        dirty = true;
        if (ticks % 8 == 0)
            care(0, app.charging ? 1 : -1);
        if (ticks % 5 == 0)
            care(1, app.dark || app.charging ? 2 : -1);
        if (ticks % 12 == 0)
            care(2, -1);
        if (ticks % 10 == 0)
            care(3, -1);
        if (ticks % 15 == 0)
            care(4, -1);
    }
    if (due(now, checkpoint)) {
        life_save();
        checkpoint = now + 600000;
    }
    bool critical = app.pct >= 0 && app.pct <= 10 && !app.usb;
    if (!app.dark && app.page == HOME && !app.prefs.no_bat) {
        if (critical && !low)
            react(&app.pet, MOOD_TIRED, 3500, now);
        if (app.charging && !charging) {
            react(&app.pet, MOOD_BOLT, 2400, now);
            care(0, 3);
        }
    }
    charging = app.charging;
    low = critical;
    if (app.dark || app.page != HOME || !due(now, after) || app.pet.clip != MOOD_NEUTRAL)
        return;
    after = now + 24000;
    int clip = MOOD_NEUTRAL;
    if (joy[0] < 20)
        clip = MOOD_HUNGRY;
    else if (joy[1] < 18)
        clip = MOOD_EXHAUSTED;
    else if (joy[3] < 24)
        clip = MOOD_LONELY;
    else if (joy[2] < 24)
        clip = MOOD_BORED;
    else if (joy[4] < 14)
        clip = MOOD_SAD;
    else if (!app.prefs.no_clock && (hour >= 23 || hour < 7))
        clip = MOOD_YAWN;
    else if (set && hour == (today * 7) % 14 + 8 && (utc / 60) % 60 < 4)
        clip = MOOD_RAINBOW;
    else if (now - app.pet.last_step < 1900 && app.pet.steps > 5)
        clip = MOOD_BOUNCE;
    else if ((today + ticks) % 4 == 0)
        clip = MOOD_CONTENT;
    if (clip != MOOD_NEUTRAL)
        react(&app.pet, clip, 3550, now);
}
