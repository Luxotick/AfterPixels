/*
 * player.c - Player entity implementation
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#include "player.h"
#include "input.h"
#include "render.h"
#include "utils.h"

/* XP required to reach each level (index = target level) */
const int g_xp_table[PLAYER_MAX_LEVEL + 1] = {
    0,    /* level 0 -> unused */
    20,   /* level 1 -> 2 */
    45,   /* level 2 -> 3 */
    80,   /* level 3 -> 4 */
    130,  /* level 4 -> 5 */
    200,  /* level 5 -> 6 */
    290,  /* level 6 -> 7 */
    400,  /* level 7 -> 8 */
    540,  /* level 8 -> 9 */
    710,  /* level 9 -> 10 */
    920,  /* level 10 -> 11 */
    1170, /* level 11 -> 12 */
    1470, /* level 12 -> 13 */
    1820, /* level 13 -> 14 */
    2220, /* level 14 -> 15 */
    2680, /* level 15 -> 16 */
    3200, /* level 16 -> 17 */
    3800, /* level 17 -> 18 */
    4500, /* level 18 -> 19 */
    5300, /* level 19 -> 20 */
    9999  /* level 20 -> max */
};

void player_init(Player *p) {
    p->x          = SCREEN_W / 2.0f;
    p->y          = SCREEN_H / 2.0f;
    p->speed      = PLAYER_START_SPEED;
    p->hp         = PLAYER_START_HP;
    p->max_hp     = PLAYER_START_HP;
    p->level      = 1;
    p->xp         = 0;
    p->xp_to_next = g_xp_table[1];
    p->regen_timer = 0.0f;
    p->inv_timer   = 0.0f;
    p->kills       = 0;
    p->alive       = 1;
}

void player_update(Player *p, float dt) {
    if (!p->alive) return;

    /* ── Movement ─────────────────────────────────────────────────────── */
    float dx = 0.0f, dy = 0.0f;

    /* Analog stick (primary) */
    dx = input_analog_x();
    dy = input_analog_y();

    /* D-pad fallback (or combined) */
    if (input_held(PSP_CTRL_LEFT))  dx -= 1.0f;
    if (input_held(PSP_CTRL_RIGHT)) dx += 1.0f;
    if (input_held(PSP_CTRL_UP))    dy -= 1.0f;
    if (input_held(PSP_CTRL_DOWN))  dy += 1.0f;

    /* Normalize diagonal movement */
    vec2_normalize(&dx, &dy);

    p->x += dx * p->speed * dt;
    p->y += dy * p->speed * dt;

    /* No world bounds — infinite world, player roams freely */

    /* ── HP Regen ─────────────────────────────────────────────────────── */
    if (p->hp < p->max_hp) {
        p->regen_timer += dt;
        if (p->regen_timer >= 1.0f) {
            p->regen_timer -= 1.0f;
            p->hp += (int)PLAYER_REGEN_RATE;
            if (p->hp > p->max_hp) p->hp = p->max_hp;
        }
    }

    /* ── Invincibility timer ──────────────────────────────────────────── */
    if (p->inv_timer > 0.0f) {
        p->inv_timer -= dt;
        if (p->inv_timer < 0.0f) p->inv_timer = 0.0f;
    }
}

void player_damage(Player *p, int amount) {
    if (!p->alive) return;
    if (p->inv_timer > 0.0f) return;  /* Invincible, ignore damage */

    p->hp -= amount;
    p->inv_timer = 0.8f;  /* 0.8 seconds of invincibility after hit */

    if (p->hp <= 0) {
        p->hp = 0;
        p->alive = 0;
    }
}

int player_add_xp(Player *p, int amount) {
    if (!p->alive) return 0;
    if (p->level >= PLAYER_MAX_LEVEL) return 0;

    p->xp += amount;
    if (p->xp >= p->xp_to_next) {
        p->xp -= p->xp_to_next;
        p->level++;
        if (p->level < PLAYER_MAX_LEVEL) {
            p->xp_to_next = g_xp_table[p->level];
        } else {
            p->xp_to_next = 9999;
        }
        return 1;  /* Leveled up! */
    }
    return 0;
}

void player_draw(const Player *p) {
    if (!p->alive) return;

    /* Flash white during invincibility frames */
    unsigned int color = COLOR_WHITE;
    if (p->inv_timer > 0.0f) {
        /* Blink: alternate every 0.1s */
        int blink = (int)(p->inv_timer * 10.0f) % 2;
        if (blink) color = 0xFF8888FF;  /* Light red tint */
    }

    /* Player body: white square — converted to screen space with zoom */
    float spx = w2sx(p->x);
    float spy = w2sy(p->y);
    int ps = (int)(w2ss(PLAYER_RADIUS * 2));
    int pr = (int)(w2ss(PLAYER_RADIUS));
    int px = (int)(spx - pr);
    int py = (int)(spy - pr);
    render_rect_i(px, py, ps, ps, color);

    /* Small direction indicator: tiny dot at top */
    int dot = (int)(w2ss(2.0f)); if (dot < 1) dot = 1;
    render_rect_i((int)spx - dot, py - (int)(w2ss(3.0f)), dot*2, (int)(w2ss(3.0f)), COLOR_CYAN);
}
