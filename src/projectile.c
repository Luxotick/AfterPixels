/*
 * projectile.c - Projectile pool implementation
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#include "projectile.h"
#include "render.h"
#include "utils.h"
#include "pizza_data.h"
#include "bomb_data.h"
#include <math.h>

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

        /* Deactivate only when lifetime expires (infinite world, no OOB culling) */
        if (p->lifetime <= 0.0f) {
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
        /* Frustum cull */
        float sx = w2sx(p->x);
        float sy = w2sy(p->y);
        if (sx < -16 || sx > SCREEN_W + 16 || sy < -16 || sy > SCREEN_H + 16) continue;
        if (!orbs_found) { render_orb_begin(); orbs_found = 1; }

        render_orb_draw(sx, sy, 0);
    }
    if (orbs_found) render_orb_end();

    /* Pass 2: Mermi sprites — animated laser bullets (sprite_id == 3) */
    int mermi_found = 0;
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        const Projectile *p = &g_projectiles[i];
        if (!p->active || p->sprite_id != 3) continue;
        float sx = w2sx(p->x);
        float sy = w2sy(p->y);
        if (sx < -16 || sx > SCREEN_W + 16 || sy < -16 || sy > SCREEN_H + 16) continue;
        if (!mermi_found) { render_mermi_begin(); mermi_found = 1; }

        float age = PROJ_LIFETIME - p->lifetime;
        int frame = ((int)(age * 6.0f)) % 2;  /* 2-frame animation at ~6fps */
        float angle = atan2f(p->vy, p->vx);   /* direction of travel */
        render_mermi_draw(sx, sy, frame, angle);
    }
    if (mermi_found) render_mermi_end();

    /* Pass 3: Bomb sprites (sprite_id == 4) */
    int bomb_found = 0;
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        const Projectile *p = &g_projectiles[i];
        if (!p->active || p->sprite_id != 4) continue;
        float sx = w2sx(p->x);
        float sy = w2sy(p->y);
        if (sx < -16 || sx > SCREEN_W + 16 || sy < -16 || sy > SCREEN_H + 16) continue;
        if (!bomb_found) { render_bomb_begin(); bomb_found = 1; }

        int is_exploding = (p->fuse_timer <= 0.0f) ? 1 : 0;
        /* Idle bomb: 2-frame animation at 4fps (wiggling fuse) */
        float age = (p->flags & PROJ_FLAG_BOMB)
                    ? (p->fuse_timer > 0 ? (p->fuse_timer * 4.0f) : 0.0f)
                    : 0.0f;
        int frame = ((int)age) % BOMB_IDLE_FRAMES;
        render_bomb_draw(sx, sy, frame, is_exploding);
    }
    if (bomb_found) render_bomb_end();

    /* Pass 4: All other projectiles (colored rects or static sprites) */
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        const Projectile *p = &g_projectiles[i];
        if (!p->active || p->sprite_id == 1 || p->sprite_id == 3 || p->sprite_id == 4) continue;

        float sx = w2sx(p->x);
        float sy = w2sy(p->y);
        float sr = w2ss(PROJ_RADIUS);
        /* Frustum cull */
        if (sx < -sr-8 || sx > SCREEN_W + sr+8 || sy < -sr-8 || sy > SCREEN_H + sr+8) continue;

        /* sprite_id 2 = pizza.png (drone bullets) */
        if (p->sprite_id == 2) {
            render_sprite_static(pizza_texture_data,
                                 PIZZA_TEX_W, PIZZA_TEX_H,
                                 PIZZA_IMG_W, PIZZA_IMG_H,
                                 sx, sy);
            continue;
        }

        int px = (int)(sx - sr);
        int py = (int)(sy - sr);
        int ps = (int)(sr * 2); if (ps < 1) ps = 1;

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
