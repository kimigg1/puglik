#pragma once
#include <stdbool.h>
#include <stdint.h>
enum {
    PHONE_OFF,
    PHONE_ON,
    PHONE_PLAY_PAUSE,
    PHONE_NEXT,
    PHONE_PREV,
    PHONE_VOL_UP,
    PHONE_VOL_DOWN,
    PHONE_CALL_ANSWER,
    PHONE_CALL_DECLINE,
    PHONE_NOTE_DISMISS,
    PHONE_NOTE_OPEN
};
void phone_link(int, int);
void phone_note(uint32_t, const char *, const char *, const char *, int, int, bool);
void phone_note_gone(uint32_t);
void phone_track(const char *, const char *, int, float, bool);
void phone_call(uint32_t, const char *, const char *);
