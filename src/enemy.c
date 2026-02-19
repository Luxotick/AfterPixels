/*
 * enemy.c - Enemy entity pool, AI, and spawn manager
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#include "enemy.h"
#include "render.h"
#include "utils.h"
#include "player.h"
#include "xp.h"
#include <math.h>

/* ── Global pool ────────────────────────────────────────────────────────── */
Enemy g_enemies[MAX_ENEMIES];
int   g_enemy_count = 0;

/* ── Base stats per type ────────────────────────────────────────────────── */
typedef struct {
    float speed;
    int   hp;
    int   damage;
    float radius;
    int   xp_value;
} EnemyStats;

static const EnemyStats k_base_stats[ENEMY_TYPE_COUNT] = {
    /* NORMAL */ { 60.0f,  30,  8, ENEMY_RADIUS_NORMAL, 7  },
    /* FAST   */ { 110.0f, 15,  5, ENEMY_RADIUS_FAST,   4  },
    /* TANK   */ { 30.0f, 120, 18, ENEMY_RADIUS_TANK,   20 },
};

/* Colors per enemy type */
static const unsigned int k_enemy_colors[ENEMY_TYPE_COUNT] = {
    0xFF3355FF,  /* NORMAL: red */
    0xFF33FFAA,  /* FAST: green */
    0xFF8833FF,  /* TANK: purple */
};

/* ── Pool management ────────────────────────────────────────────────────── */

void enemy_pool_init(void) {
    for (int i = 0; i < MAX_ENEMIES; i++) {
        g_enemies[i].active = 0;
    }
    g_enemy_count = 0;
}

Enemy *enemy_spawn(EnemyType type, float x, float y, float elapsed) {
    /* Find a free slot */
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!g_enemies[i].active) {
            Enemy *e = &g_enemies[i];
            const EnemyStats *s = &k_base_stats[type];

            e->x      = x;
            e->y      = y;
            e->type   = type;
            e->active = 1;
            e->radius = s->radius;

            /* Apply difficulty scaling based on elapsed time (halved to slow power creep) */
            float hp_mult    = 1.0f + elapsed * 0.002f;
            float speed_mult = 1.0f + elapsed * 0.001f;

            e->max_hp   = (int)(s->hp * hp_mult);
            e->hp       = e->max_hp;
            e->speed    = s->speed * speed_mult;
            e->damage   = s->damage;
            e->xp_value = s->xp_value;

            g_enemy_count++;
            return e;
        }
    }
    return NULL;  /* Pool full */
}

void enemy_kill(Enemy *e) {
    if (!e->active) return;

    /* Drop XP gem at enemy position */
    xp_gem_spawn(e->x, e->y, e->xp_value);

    e->active = 0;
    g_enemy_count--;
    if (g_enemy_count < 0) g_enemy_count = 0;
}

/* ── AI update ──────────────────────────────────────────────────────────── */

void enemy_update_all(float px, float py, float dt) {
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &g_enemies[i];
        if (!e->active) continue;

        /* Simple AI: move directly toward player */
        float dx = px - e->x;
        float dy = py - e->y;
        if (vec2_normalize(&dx, &dy)) {
            e->x += dx * e->speed * dt;
            e->y += dy * e->speed * dt;
        }

        /* Infinite world: no position clamp needed */
    }
}

/* ── Draw ───────────────────────────────────────────────────────────────── */

void enemy_draw_all(void) {
    for (int i = 0; i < MAX_ENEMIES; i++) {
        const Enemy *e = &g_enemies[i];
        if (!e->active) continue;

        /* Frustum cull: skip if outside viewport (accounting for zoom) */
        float sx = w2sx(e->x);
        float sy = w2sy(e->y);
        float sr = w2ss(e->radius);
        if (sx < -sr || sx > SCREEN_W + sr) continue;
        if (sy < -sr || sy > SCREEN_H + sr) continue;

        unsigned int color = k_enemy_colors[e->type];
        int r = (int)sr;
        render_rect_i((int)(sx - r), (int)(sy - r), r*2, r*2, color);

        /* HP bar above enemy (only if damaged) */
        if (e->hp < e->max_hp) {
            int bx = (int)(sx - r);
            int by = (int)(sy - r - w2ss(5.0f));
            int bw = r * 2;
            render_rect_i(bx, by, bw, 2, 0xFF222222);
            int fill = (e->hp * bw) / e->max_hp;
            render_rect_i(bx, by, fill, 2, 0xFF00CC44);
        }
    }
}

/* ── Spawn manager ──────────────────────────────────────────────────────── */

static float g_spawn_timer = 0.0f;

void enemy_spawn_manager(float px, float py, float elapsed, float dt) {
    /* Spawn interval decreases over time (harder) */
    float interval = 2.0f - elapsed * 0.01f;
    if (interval < 0.3f) interval = 0.3f;

    g_spawn_timer += dt;
    if (g_spawn_timer < interval) return;
    g_spawn_timer -= interval;

    /* Determine how many to spawn (increases over time) */
    int count = 1 + (int)(elapsed / 30.0f);
    if (count > 4) count = 4;

    for (int i = 0; i < count; i++) {
        /* Spawn just outside the player's viewport on a random edge */
        float sx, sy;
        float margin = 20.0f;
        float half_w = SCREEN_W * 0.5f + margin;
        float half_h = SCREEN_H * 0.5f + margin;
        int edge = rand_int(0, 3);
        switch (edge) {
            case 0: sx = px + rand_float() * SCREEN_W - SCREEN_W*0.5f; sy = py - half_h; break;
            case 1: sx = px + rand_float() * SCREEN_W - SCREEN_W*0.5f; sy = py + half_h; break;
            case 2: sx = px - half_w; sy = py + rand_float() * SCREEN_H - SCREEN_H*0.5f; break;
            default:sx = px + half_w; sy = py + rand_float() * SCREEN_H - SCREEN_H*0.5f; break;
        }
        /* No clamp needed — infinite world */

        /* Choose type based on elapsed time */
        EnemyType type;
        int roll = rand_int(0, 99);
        if (elapsed < 30.0f) {
            /* Early game: mostly normals */
            type = (roll < 80) ? ENEMY_NORMAL : ENEMY_FAST;
        } else if (elapsed < 90.0f) {
            /* Mid game: mix */
            if (roll < 50) type = ENEMY_NORMAL;
            else if (roll < 80) type = ENEMY_FAST;
            else type = ENEMY_TANK;
        } else {
            /* Late game: all types equally */
            if (roll < 40) type = ENEMY_NORMAL;
            else if (roll < 70) type = ENEMY_FAST;
            else type = ENEMY_TANK;
        }

        enemy_spawn(type, sx, sy, elapsed);
    }
}
