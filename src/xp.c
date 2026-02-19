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
        /* Camera+zoom space position */
        float sx = w2sx(g_gems[i].x);
        float sy = w2sy(g_gems[i].y);
        int gs = (int)(w2ss(4.0f)); if (gs < 1) gs = 1;
        /* Only draw if in viewport */
        if (sx < -gs || sx > SCREEN_W + gs) continue;
        if (sy < -gs || sy > SCREEN_H + gs) continue;

        /* Small cyan diamond shape */
        int gx = (int)sx;
        int gy = (int)sy;
        render_rect_i(gx - gs, gy - 1,  gs*2, (gs > 1 ? 2 : 1), COLOR_CYAN);
        render_rect_i(gx - 1,  gy - gs, (gs > 1 ? 2 : 1), gs*2, COLOR_CYAN);
    }
}
