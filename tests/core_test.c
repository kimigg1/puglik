#include "core.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    pet_t p = {0};
    settings_t s = {.level = 75, .autoeco = 1, .timeout = 3};
    for (int i = 1; i <= 12; i++) {
        pet_touch(&p, false, i * 120);
        if (i < 6)
            assert(p.clip != MOOD_ANGRY);
        if (i == 6)
            assert(p.clip == MOOD_ANGRY);
    }
    assert(p.clip == MOOD_FURIOUS);
    pet_touch(&p, true, 1500);
    assert(p.taps == 0 && p.clip == MOOD_LOVE);
    pet_touch(&p, false, 1700);
    assert(p.clip == MOOD_HAPPY);
    pet_tick(&p, 4000);
    assert(p.clip == MOOD_NEUTRAL);
    assert(screen_timeout(s, 24) == 60 && screen_timeout(s, 20) == 15);
    assert(screen_timeout(s, -1) == 60);
    s.timeout = 0;
    for (int i = 0; i < 101; i++) {
        assert(screen_timeout(s, i) == 0);
        assert(light_level(s) == 75);
    }
    pet_move(&p, 0, 0, 2, 5000);
    pet_move(&p, 0, 0, 1, 5032);
    pet_move(&p, 0, 0, 2, 5310);
    assert(p.double_at == 5570);
    for (int i = 0; i < 24; i++)
        pet_move(&p, 0, 0, 2.1, 6000 + i * 30);
    assert(!p.double_at && p.clip == MOOD_DIZZY);
    assert(due(10, UINT32_MAX - 3) && !due(UINT32_MAX - 3, 10));
    puts("Puglik input, sleep, brightness and rollover OK");
}
