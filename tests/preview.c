#include <stdio.h>
#include <stdlib.h>
#include "paint.h"
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
static uint16_t pixels[466 * 466];
int main(int argc, char **argv)
{
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    int clips[] = {MOOD_NEUTRAL,   MOOD_STARRY, MOOD_CAT,  MOOD_KISS,     MOOD_BOLT,    MOOD_BUBBLES,
                   MOOD_BUTTERFLY, MOOD_SING,   MOOD_RAIN, MOOD_CONFETTI, MOOD_BASHFUL, MOOD_DREAM};
    int index = argc > 1 ? atoi(argv[1]) : -1;
    for (int k = 0; k < (index < 0 ? PUG_EYE_COUNT : 1); k++) {
        int id = index < 0 ? k : index >= 12 ? index - 12 : clips[index];
        if (id >= PUG_EYE_COUNT)
            return 2;
        face_t f = {0};
        pug_motion_t motor = {0};
        memset(pixels, 0, sizeof pixels);
        for (int i = 0; i < 108; i++) {
            pug_motion(&motor, f.pug, id, 1.f / 30, 3.6f, 466, 0, 0, 0, 0, 0, 0, 0, 0);
            face_rect_t r = paint(&f, pixels,
                                  index < 0     ? k % 6
                                  : index >= 12 ? 0
                                                : index % 6,
                                  index < 0     ? k % 10
                                  : index >= 12 ? 0
                                                : (int[]){0, 1, 2, 4, 3, 8, 7, 9, 1, 0, 3, 5}[index],
                                  1, id, (i + 1) / 108.f);
            if (r.x1 < 0 || r.y1 < 0 || r.x2 >= 466 || r.y2 >= 466 || r.x2 < r.x1)
                return 1;
            if (index >= 0)
                fwrite(pixels, 2, 466 * 466, stdout);
        }
    }
    return 0;
}
