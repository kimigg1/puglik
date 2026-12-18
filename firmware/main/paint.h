#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include "pug_motion.h"
#ifndef ESP_PLATFORM
#define IRAM_ATTR
#endif
#define FACE_HOT IRAM_ATTR
#define MAX_W 466
typedef struct {
    int x1, y1, x2, y2;
} face_rect_t;
typedef struct {
    pug_eye_t pug[2];
    face_rect_t drawn[4];
    bool swapped;
} face_t;
static inline int mini(int a, int b)
{
    return a < b ? a : b;
}
static inline int maxi(int a, int b)
{
    return a > b ? a : b;
}
static inline float mx(float a, float b)
{
    return a > b ? a : b;
}
static inline float mn(float a, float b)
{
    return a < b ? a : b;
}
static inline float sqrt_fast(float a)
{
    return a > 0 ? sqrtf(a) : 0;
}
static inline float clamp01(float x)
{
    return mx(0, mn(1, x));
}
static inline uint16_t swap_if(uint16_t c, bool swap)
{
    return swap ? __builtin_bswap16(c) : c;
}
static face_rect_t rect_union(face_rect_t a, face_rect_t b)
{
    if (a.x1 > a.x2)
        return b;
    if (b.x1 > b.x2)
        return a;
    return (face_rect_t){mini(a.x1, b.x1), mini(a.y1, b.y1), maxi(a.x2, b.x2), maxi(a.y2, b.y2)};
}
#include "effects.inc"
