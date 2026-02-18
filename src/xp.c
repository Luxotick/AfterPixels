/*
 * xp.c - XP gem pool and pickup logic
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#include "xp.h"
#include "render.h"
#include "utils.h"

XpGem g_gems[MAX_GEMS];

void xp_pool_init(void) {
    for (int i = 0; i < MAX_GEMS; i++) {
        g_gems[i].active = 0;
    }
}

void xp_gem_spawn(float x, float y, int value) {
    for (int i = 0; i < MAX_GEMS; i++) {
        if (!g_gems[i].active) {
            g_gems[i].x      = x;
            g_gems[i].y      = y;
            g_gems[i].value  = value;
            g_gems[i].active = 1;
            return;
        }
    }
    /* Pool full: silently drop (rare at MAX_GEMS=256) */
}

int xp_update(float px, float py) {
    return xp_update_range(px, py, PICKUP_RANGE);
}

int xp_update_range(float px, float py, float range) {
    int total = 0;
    for (int i = 0; i < MAX_GEMS; i++) {
        if (!g_gems[i].active) continue;
        if (circle_overlap(px, py, range,
                           g_gems[i].x, g_gems[i].y, GEM_RADIUS)) {
            total += g_gems[i].value;
            g_gems[i].active = 0;
        }
    }
    return total;
}

void xp_draw_all(void) {
    for (int i = 0; i < MAX_GEMS; i++) {
        if (!g_gems[i].active) continue;
        /* Only draw if on screen */
        if (g_gems[i].x < 0 || g_gems[i].x > SCREEN_W) continue;
        if (g_gems[i].y < 0 || g_gems[i].y > SCREEN_H) continue;

        /* Small cyan diamond shape (two overlapping rects rotated) */
        int gx = (int)g_gems[i].x;
        int gy = (int)g_gems[i].y;
        render_rect_i(gx - 3, gy - 1, 6, 3, COLOR_CYAN);
        render_rect_i(gx - 1, gy - 3, 2, 6, COLOR_CYAN);
    }
}
