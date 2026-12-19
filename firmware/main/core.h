#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "moods.h"
typedef struct {
    int clip, taps, steps;
    uint32_t until, last_tap, last_step, last_bump, shake, double_at, next;
    float ax, ay, energy, last_g;
    bool step, bumped;
} pet_t;
typedef struct {
    uint8_t level, timeout, radio, sound, autoeco, mode, quiet, color, style, fx;
    uint8_t theme, layout, no_shake, no_flip, no_lift, breath, noise, no_clock, no_bat, no_notify, no_loss,
        no_nav, dev;
    uint16_t goal;
} settings_t;
extern const unsigned sleep_seconds[5];
void react(pet_t *, int, int, uint32_t);
void pet_touch(pet_t *, bool, uint32_t);
void pet_move(pet_t *, float, float, float, uint32_t);
void pet_tick(pet_t *, uint32_t);
unsigned screen_timeout(settings_t, int);
bool eco(settings_t, int);
uint8_t light_level(settings_t);
bool due(uint32_t, uint32_t);
