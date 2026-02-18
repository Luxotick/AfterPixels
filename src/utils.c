/*
 * utils.c - Math helpers, collision detection, timer
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#include "utils.h"
#include <math.h>   /* sqrtf */

/* ── Timer ─────────────────────────────────────────────────────────────── */

SceInt64 get_time_us(void) {
    /*
     * sceKernelGetSystemTimeWide: returns microseconds since boot as SceInt64.
     * No arguments — the value is the return value, not an output pointer.
     */
    return sceKernelGetSystemTimeWide();
}

/* ── Math helpers ───────────────────────────────────────────────────────── */

float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

float vec2_length(float x, float y) {
    return sqrtf(x * x + y * y);
}

int vec2_normalize(float *x, float *y) {
    float len = vec2_length(*x, *y);
    if (len < 0.0001f) return 0;
    *x /= len;
    *y /= len;
    return 1;
}

/* ── Collision ──────────────────────────────────────────────────────────── */

int circle_overlap(float x1, float y1, float r1,
                   float x2, float y2, float r2) {
    float dx = x2 - x1;
    float dy = y2 - y1;
    float dist_sq = dx * dx + dy * dy;
    float rad_sum = r1 + r2;
    return dist_sq < (rad_sum * rad_sum);
}

int aabb_overlap(float x1, float y1, float w1, float h1,
                 float x2, float y2, float w2, float h2) {
    return (x1 < x2 + w2) && (x1 + w1 > x2) &&
           (y1 < y2 + h2) && (y1 + h1 > y2);
}

/* ── Random (LCG) ───────────────────────────────────────────────────────── */

static unsigned int g_rand_state = 12345;

void rand_seed(unsigned int seed) {
    g_rand_state = seed;
}

/* LCG parameters from Numerical Recipes */
static unsigned int rand_next(void) {
    g_rand_state = g_rand_state * 1664525u + 1013904223u;
    return g_rand_state;
}

int rand_int(int lo, int hi) {
    if (hi <= lo) return lo;
    return lo + (int)(rand_next() % (unsigned int)(hi - lo + 1));
}

float rand_float(void) {
    return (float)(rand_next() & 0x7FFFFFFF) / (float)0x7FFFFFFF;
}
