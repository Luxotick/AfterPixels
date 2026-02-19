/*
 * utils.h - Math helpers, collision detection, timer
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#ifndef UTILS_H
#define UTILS_H

#include <pspuser.h>   /* SceInt64, sceKernelGetSystemTimeWide (user-mode) */
#include "render.h"

/* ── Camera + zoom ──────────────────────────────────────────────────────── */
/* Defined in main.c; read by all draw functions.                          */
extern float g_cam_x;
extern float g_cam_y;
extern float g_zoom;   /* < 1 = zoom out, e.g. 0.5 = show 2x world area  */

/* World-to-screen helpers */
static inline float w2sx(float wx) { return (wx - g_cam_x) * g_zoom; }
static inline float w2sy(float wy) { return (wy - g_cam_y) * g_zoom; }
static inline float w2ss(float s)  { return s * g_zoom; }  /* size/radius */

/* ── Timer ─────────────────────────────────────────────────────────────── */

/* Returns current system time in microseconds (via sceKernelGetSystemTimeWide) */
SceInt64 get_time_us(void);

/* ── Math helpers ───────────────────────────────────────────────────────── */

float clampf(float v, float lo, float hi);
float lerpf(float a, float b, float t);

/* Normalize a 2D vector in-place. Returns 0 if zero-length. */
int vec2_normalize(float *x, float *y);

/* Returns length of 2D vector */
float vec2_length(float x, float y);

/* ── Collision ──────────────────────────────────────────────────────────── */

/*
 * Returns 1 if two circles overlap.
 * (x1,y1) center + r1 radius vs (x2,y2) center + r2 radius
 */
int circle_overlap(float x1, float y1, float r1,
                   float x2, float y2, float r2);

/*
 * Returns 1 if two axis-aligned bounding boxes overlap.
 * Each box defined by top-left (x,y) and size (w,h).
 */
int aabb_overlap(float x1, float y1, float w1, float h1,
                 float x2, float y2, float w2, float h2);

/* ── Random ─────────────────────────────────────────────────────────────── */

/* Simple LCG random, seeded from system time */
void rand_seed(unsigned int seed);
int  rand_int(int lo, int hi);   /* inclusive range */
float rand_float(void);          /* [0.0, 1.0) */

#endif /* UTILS_H */
