static int palette, style;
static const uint8_t colors[][6] = {{238, 51, 142, 254, 92, 194},  {19, 132, 250, 104, 235, 255},
                                    {0, 186, 142, 136, 255, 201},  {249, 97, 41, 255, 216, 94},
                                    {118, 72, 235, 221, 162, 255}, {171, 196, 220, 246, 254, 255},
                                    {237, 42, 63, 255, 125, 94},   {148, 210, 29, 229, 255, 90},
                                    {230, 67, 180, 69, 219, 255},  {91, 53, 230, 255, 113, 74}};
static uint16_t pigment(float v)
{
    const uint8_t *p = colors[palette];
    int r = p[0] + v * (p[3] - p[0]), g = p[1] + v * (p[4] - p[1]), b = p[2] + v * (p[5] - p[2]);
    return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
}
#include "pug_draw.inc"
enum { HEART = 1, SPARK, BLUSH, TEAR, BUBBLE, RING, WHISKERS, FROST, NOTE, PARTY, ZED, BOLT, WINGS, SWEAT };
static int effect(int clip)
{
    switch (clip) {
    case MOOD_CRUSH:
    case MOOD_KISS:
    case MOOD_LOVE:
        return HEART;
    case MOOD_HAPPY:
    case MOOD_STARRY:
    case MOOD_EUREKA:
    case MOOD_AMAZED:
        return SPARK;
    case MOOD_BASHFUL:
    case MOOD_SHY:
    case MOOD_COMFY:
    case MOOD_GIGGLE:
        return BLUSH;
    case MOOD_SAD:
    case MOOD_RAIN:
    case MOOD_LONELY:
        return TEAR;
    case MOOD_BUBBLES:
    case MOOD_DREAM:
        return BUBBLE;
    case MOOD_DIZZY:
    case MOOD_SPIN:
    case MOOD_ORBIT:
        return RING;
    case MOOD_CAT:
        return WHISKERS;
    case MOOD_FREEZE:
        return FROST;
    case MOOD_SING:
        return NOTE;
    case MOOD_POP:
    case MOOD_CONFETTI:
        return PARTY;
    case MOOD_SLEEPY:
    case MOOD_YAWN:
    case MOOD_ASLEEP:
        return ZED;
    case MOOD_BOLT:
    case MOOD_FURIOUS:
        return BOLT;
    case MOOD_BUTTERFLY:
        return WINGS;
    case MOOD_HEAT:
    case MOOD_NERVOUS:
    case MOOD_SNEEZE:
        return SWEAT;
    default:
        return 0;
    }
}
// The third damage rectangle tracks the previous decoration.
static void stamp(uint16_t *pixels, face_rect_t *damage, int shape, int x, int y, int r, uint16_t ink)
{
    if (r < 2)
        return;
    face_rect_t b = {maxi(0, x - r), maxi(0, y - r), mini(465, x + r), mini(465, y + r)};
    *damage = rect_union(*damage, b);
    float inv = 1.f / r;
    for (int j = b.y1; j <= b.y2; j++) {
        float v = (j - y) * inv;
        for (int i = b.x1; i <= b.x2; i++) {
            float u = (i - x) * inv, a = fabsf(u), h = fabsf(v), q = a * a + h * h;
            float d = 0;
            switch (shape) {
            case HEART:
                d = mn(mn(v + .27f, .84f - a - v * .94f), 1 - a);
                d = mx(d, .19f - (a - .37f) * (a - .37f) - (v + .29f) * (v + .29f));
                break;
            case SPARK:
                d = .89f - a - h - 4 * a * h;
                break;
            case BLUSH:
                d = (1 - q - 5 * v * v) * .4f / r;
                break;
            case TEAR:
            case SWEAT:
                d = v < .3f ? .39f + .5f * v - a : .29f - q + .6f * v - .09f;
                break;
            case BUBBLE:
            case RING:
                d = .14f - fabsf(q - .72f);
                if (shape == BUBBLE && u < -.22f && v < -.2f) {
                    d = mx(d, .08f - fabsf(q - .36f));
                }
                break;
            case WHISKERS:
                d = .067f - fabsf(v - .19f * u);
                break;
            case FROST:
                d = mn(.8f - q, .075f - mn(a, fabsf(h - .58f * a)));
                break;
            case NOTE:
                d = mx(mn(.1f - fabsf(u - .18f), .4f - v),
                       .12f - (u + .08f) * (u + .08f) - (v - .46f) * (v - .46f));
                if (u > .17f && u < .74f) {
                    d = mx(d, .12f - fabsf(v + .9f - u * .4f));
                }
                break;
            case PARTY:
                d = mn(.72f - a, .32f - h);
                break;
            case ZED:
                d = mn(.69f - mx(a, h), .11f - mn(fabsf(h - .58f), fabsf(u + v)));
                break;
            case BOLT:
                d = mn(.9f - h, .25f - fabsf(u + .62f * v - (v > 0 ? .25f : -.25f)));
                break;
            case WINGS:
                d = mx(.2f - (a - .45f) * (a - .45f) - (v + .26f) * (v + .26f),
                       .1f - (a - .32f) * (a - .32f) - (v - .29f) * (v - .29f));
                break;
            }
            if (d > 0) {
                uint16_t *p = &pixels[j * 466 + i];
                *p = pug_mix565(*p, ink, (int)(32 * clamp01(d * r)));
            }
        }
    }
}
static face_rect_t paint(face_t *f, uint16_t *pix, int mode, int tint, int fx, int clip, float t)
{
    style = mode;
    palette = clip == MOOD_RAINBOW && fx ? (int)(t * 10) % 10 : tint;
    face_rect_t r = pug_draw(f, pix, 466, 466);
    int s = fx ? effect(clip) : 0;
    if (!s)
        return r;
    face_rect_t *d = &f->drawn[2];
    float phase = 6.283185f * t;
    for (int i = 0; i < 2; i++) {
        int dir = i ? 1 : -1;
        float z = t + .5f * i;
        z -= floorf(z);
        int x = f->pug[i].x, y = f->pug[i].y;
        int w = 12, yy = y - 74 - 24 * z, xx = x + dir * (47 + 7 * sinf(phase));
        uint16_t ink = pigment(.98f);
        switch (s) {
        case HEART:
            ink = 0xfb33;
            w = 11 + 9 * sinf(3.14f * z);
            yy -= 19 * z;
            break;
        case SPARK:
            ink = 0xff34;
            w = 15 + 6 * sinf(phase * 2 + i);
            stamp(pix, d, s, xx + dir * 20, yy + 22, 8, 0xffff);
            break;
        case BLUSH:
            xx = x + dir * 24;
            yy = y + 49;
            w = 23 + 4 * sinf(phase);
            ink = 0xfaae;
            break;
        case TEAR:
            xx = x + dir * 9;
            yy = y + 42 + 52 * z * z;
            ink = 0x5e9f;
            w = 13;
            break;
        case SWEAT:
            xx = x + dir * 68;
            yy = y - 45 + 46 * z;
            ink = 0x5e9f;
            break;
        case BUBBLE:
            xx = x + dir * 24;
            w = 10 + 12 * z;
            yy -= 24 * z;
            ink = 0xb7bf;
            break;
        case RING:
            xx = 233 + 91 * cosf(phase * 2 + 3.14159f * i);
            yy = 137 + 16 * sinf(phase * 2 + 3.14159f * i);
            ink = 0xff94;
            break;
        case WHISKERS:
            xx = x + dir * 78;
            yy = y + 26;
            w = 19;
            stamp(pix, d, s, xx, yy + 14, w, ink);
            break;
        case FROST:
            ink = 0x9f3f;
            yy = y - 106 + 42 * z;
            break;
        case NOTE:
            w = 17;
            ink = i ? 0xcdbf : 0x7ffc;
            break;
        case PARTY:
            for (int k = 0; k < 5; k++)
                stamp(pix, d, s, x + dir * (k * 31 - 50), 125 + (int)(t * 208 + k * 65) % 201, 6,
                      (uint16_t[]){0x47fb, 0xff65, 0xeeff, 0xfb33, 0x765f}[k]);
            continue;
        case ZED:
            xx = 307 + 42 * z;
            yy = 165 - 65 * z;
            w = 12 + 9 * z;
            ink = 0xc6ff;
            break;
        case BOLT:
            w = 20;
            ink = 0xff46;
            break;
        case WINGS:
            if (i)
                continue;
            xx = 233 + 95 * cosf(phase);
            yy = 135 + 18 * sinf(phase * 3);
            w = 14 + 6 * cosf(phase * 8);
            ink = 0xbdbf;
            break;
        }
        stamp(pix, d, s, xx, yy, w, ink);
    }
    return rect_union(r, *d);
}
