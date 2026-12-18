#include "core.h"
#include <math.h>
#include "pug_motion.h"

const unsigned sleep_seconds[5] = {0, 15, 30, 60, 120};
bool due(uint32_t now, uint32_t deadline)
{
    return (int32_t)(now - deadline) >= 0;
}
bool eco(settings_t s, int pct)
{
    return s.mode == 1 || (s.autoeco && pct >= 0 && pct <= 20);
}
uint8_t light_level(settings_t s)
{
    return s.level >= 5 && s.level <= 100 ? s.level : 60;
}
unsigned screen_timeout(settings_t s, int pct)
{
    unsigned n = sleep_seconds[s.timeout < 5 ? s.timeout : 2];
    return eco(s, pct) && n > 15 ? 15 : n;
}
void react(pet_t *p, int clip, int ms, uint32_t now)
{
    p->clip = clip;
    p->until = now + ms;
    p->next = p->until + 5100;
}
void pet_touch(pet_t *p, bool stroke, uint32_t now)
{
    if (stroke) {
        p->taps = 0;
        p->energy = 0;
        react(p, MOOD_LOVE, 3400, now);
        return;
    }
    if (now - p->last_tap > 1250)
        p->taps = 0;
    p->last_tap = now;
    if (p->taps < 14)
        p->taps++;
    int clip = p->taps >= 12  ? MOOD_FURIOUS
               : p->taps >= 6 ? MOOD_ANGRY
               : p->taps >= 4 ? MOOD_ANNOYED
               : p->taps == 1 ? MOOD_HAPPY
                              : MOOD_CHEEKY;
    react(p, clip, 1800, now);
}
void pet_move(pet_t *p, float x, float y, float z, uint32_t now)
{
    float g = sqrtf(x * x + y * y + z * z);
    p->ax += .18f * (x - p->ax);
    p->ay += .18f * (y - p->ay);
    float d = fabsf(g - 1);
    p->energy = .84f * p->energy + .16f * d;
    if (d > .22f && !p->step && now - p->last_step >= 300 && d < .72f) {
        p->step = true;
        p->last_step = now;
        p->steps++;
    }
    if (d < .09f)
        p->step = false;
    if (d > .75f && p->last_g <= .75f && now - p->last_bump > 115) {
        if (p->bumped && now - p->last_bump < 570) {
            p->double_at = now + 260;
            p->bumped = false;
        } else
            p->bumped = true;
        p->last_bump = now;
    }
    p->last_g = d;
    if (p->energy > .39f) {
        p->double_at = 0;
        p->bumped = false;
        if (now - p->shake > 1600) {
            react(p, MOOD_DIZZY, 2300, now);
            p->shake = now;
        }
    }
}
void pet_tick(pet_t *p, uint32_t now)
{
    if (now - p->last_tap > 1250)
        p->taps = 0;
    if (p->clip != MOOD_NEUTRAL && due(now, p->until))
        p->clip = MOOD_NEUTRAL;
    if (due(now, p->next)) {
        static const int idle[] = {PUG_EYE_GLANCE, MOOD_CURIOUS,   MOOD_COMFY,  MOOD_SHY,    MOOD_CONTENT,
                                   MOOD_SKEPTICAL, MOOD_WINK,      MOOD_CAT,    MOOD_BOUNCE, MOOD_PEEK,
                                   MOOD_READ,      MOOD_BUTTERFLY, MOOD_SNEEZE, MOOD_KISS,   MOOD_ORBIT,
                                   MOOD_GIGGLE,    MOOD_YAWN,      MOOD_HICCUP};
        react(p, idle[(now / 53) % (sizeof idle / sizeof idle[0])], 3200, now);
    }
}
