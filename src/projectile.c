/*
 * projectile.c - Projectile pool implementation
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#include "projectile.h"
#include "render.h"

Projectile g_projectiles[MAX_PROJECTILES];

void proj_pool_init(void) {
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        g_projectiles[i].active = 0;
    }
}

Projectile *proj_spawn(float x, float y, float vx, float vy,
                       int damage, int piercing) {
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        if (!g_projectiles[i].active) {
            Projectile *p = &g_projectiles[i];
            p->x        = x;
            p->y        = y;
            p->vx       = vx;
            p->vy       = vy;
            p->damage   = damage;
            p->piercing = piercing;
            p->lifetime = PROJ_LIFETIME;
            p->active   = 1;
            /* Default extended fields */
            p->flags       = PROJ_FLAG_NONE;
            p->chain_left  = 0;
            p->chain_range = 0.0f;
            p->aoe_radius  = 0.0f;
            p->fuse_timer  = 0.0f;
            p->bounces     = 0;
            p->last_hit_id = -1;
            p->sprite_id   = 0;
            return p;
        }
    }
    return NULL;
}

void proj_update_all(float dt) {
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        Projectile *p = &g_projectiles[i];
        if (!p->active) continue;

        /* BOMB: stationary, count down fuse */
        if (p->flags & PROJ_FLAG_BOMB) {
            p->fuse_timer -= dt;
            if (p->fuse_timer <= 0.0f) {
                /* Mark for detonation (handled in collision resolution) */
                p->fuse_timer = 0.0f;
            }
            p->lifetime -= dt;
            if (p->lifetime <= 0.0f) p->active = 0;
            continue;
        }

        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->lifetime -= dt;

        /* Deactivate if lifetime expired or off-screen */
        if (p->lifetime <= 0.0f ||
            p->x < -20.0f || p->x > SCREEN_W + 20.0f ||
            p->y < -20.0f || p->y > SCREEN_H + 20.0f) {
            p->active = 0;
        }
    }
}

void proj_draw_all(void) {
    /* Pass 1: Orb sprites (batched — single texture bind) */
    int orbs_found = 0;
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        const Projectile *p = &g_projectiles[i];
        if (!p->active || p->sprite_id != 1) continue;
        if (!orbs_found) { render_orb_begin(); orbs_found = 1; }

        /* Animate: 3 frames at ~8 FPS based on projectile age */
        float age = PROJ_LIFETIME - p->lifetime;
        int frame = ((int)(age * 8.0f)) % 3;
        render_orb_draw(p->x, p->y, frame);
    }
    if (orbs_found) render_orb_end();

    /* Pass 2: All other projectiles (colored rects) */
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        const Projectile *p = &g_projectiles[i];
        if (!p->active || p->sprite_id == 1) continue;

        int px = (int)(p->x - PROJ_RADIUS);
        int py = (int)(p->y - PROJ_RADIUS);
        int ps = (int)(PROJ_RADIUS * 2);

        if (p->flags & PROJ_FLAG_BOMB) {
            unsigned int col = (p->fuse_timer < 0.5f) ? COLOR_RED : COLOR_ORANGE;
            render_rect_i(px - 2, py - 2, ps + 4, ps + 4, col);
        } else if (p->flags & PROJ_FLAG_CHAIN) {
            render_rect_i(px, py, ps, ps, COLOR_CYAN);
        } else if (p->flags & PROJ_FLAG_RICOCHET) {
            render_rect_i(px, py, ps, ps, COLOR_GREEN);
        } else if (p->flags & PROJ_FLAG_LASER) {
            render_rect_i(px, py, ps, ps, COLOR_WHITE);
        } else {
            render_rect_i(px, py, ps, ps, COLOR_YELLOW);
        }
    }
}
