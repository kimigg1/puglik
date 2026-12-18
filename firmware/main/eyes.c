#include "app.h"
#include <math.h>
#include <string.h>
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "paint.h"
static uint16_t *pixels;
static lv_obj_t *canvas;
static face_t face;
static pug_motion_t motor;
static pug_eye_t eyes[2];
static uint32_t last;
static bool redraw;
void invalidate_eyes(void)
{
    redraw = true;
}
void eyes_init(lv_obj_t *parent)
{
    if (!pixels)
        pixels = heap_caps_calloc(466 * 466, 2, MALLOC_CAP_SPIRAM);
    assert(pixels);
    canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(canvas, pixels, 466, 466, LV_COLOR_FORMAT_RGB565);
    lv_obj_remove_flag(canvas, LV_OBJ_FLAG_CLICKABLE);
    redraw = true;
    last = now_ms();
}
static bool stable(pug_eye_t a, pug_eye_t b)
{
    return fabsf(a.x - b.x) < .28f && fabsf(a.y - b.y) < .28f && fabsf(a.width - b.width) < .24f &&
           fabsf(a.height - b.height) < .24f && fabsf(a.opening - b.opening) < .004f &&
           fabsf(a.blink - b.blink) < .004f && fabsf(a.tilt - b.tilt) < .003f &&
           fabsf(a.smile - b.smile) < .005f && fabsf(a.slope - b.slope) < .004f &&
           fabsf(a.pupil_x - b.pupil_x) < .29f && fabsf(a.pupil_y - b.pupil_y) < .29f &&
           fabsf(a.pupil_size - b.pupil_size) < .15f;
}
void eyes_draw(uint32_t now, float x, float y, bool held)
{
    float dt = mn(.1f, mx(0, (int32_t)(now - last) * .001f));
    last = now;
    pet_t *p = &app.pet;
    int id = p->clip;
    float blink = clamp01(1 - fabsf((float)(now % 3970) - 150) * .011f);
    pug_motion(&motor, eyes, id, dt, id == PUG_EYE_WAKE ? 1.1f : 3.6f, 466, blink, 0, x, y,
               mx(-1, mn(1, p->ax)), mx(-1, mn(1, p->ay)), p->ax * .18f, held ? .08f : 0);
    if (!redraw &&
        !(app.prefs.fx && (effect(id) || id == MOOD_RAINBOW || face.drawn[2].x1 <= face.drawn[2].x2)) &&
        stable(eyes[0], face.pug[0]) && stable(eyes[1], face.pug[1])) {
        app.skipped++;
        return;
    }
    redraw = false;
    memcpy(face.pug, eyes, sizeof eyes);
    face_rect_t r =
        paint(&face, pixels, app.prefs.style, app.prefs.color, app.prefs.fx, id, fmodf(motor.age / 3.6f, 1));
    if (r.x1 <= r.x2) {
        lv_area_t region = {r.x1, r.y1, r.x2, r.y2};
        lv_obj_invalidate_area(canvas, &region);
        app.frames++;
    }
}
