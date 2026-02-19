/*
 * player.h - Player entity definition
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#ifndef PLAYER_H
#define PLAYER_H

/* Player collision radius (pixels) */
#define PLAYER_RADIUS   8.0f   /* 16×16 px on PSP screen at zoom=1.0 */

/* Starting stats */
#define PLAYER_START_HP     100
#define PLAYER_START_SPEED  120.0f  /* pixels per second */
#define PLAYER_REGEN_RATE   0.5f    /* HP per second */

/* XP thresholds per level (index = level, value = XP needed) */
#define PLAYER_MAX_LEVEL    20
extern const int g_xp_table[PLAYER_MAX_LEVEL + 1];

typedef struct {
    float x, y;           /* World position (center) */
    float speed;          /* Movement speed (px/s) */
    int   hp, max_hp;     /* Current and max health */
    int   level;          /* Current level (starts at 1) */
    int   xp;             /* Current XP */
    int   xp_to_next;     /* XP needed for next level */
    float regen_timer;    /* Accumulates for HP regen */
    float inv_timer;      /* Invincibility frames after hit (seconds) */
    int   kills;          /* Total enemies killed */
    int   alive;          /* 0 = dead */
} Player;

/* Initialize player at screen center */
void player_init(Player *p);

/* Update player: movement, regen, invincibility timer */
void player_update(Player *p, float dt);

/* Apply damage to player (respects invincibility frames) */
void player_damage(Player *p, int amount);

/* Add XP; returns 1 if leveled up */
int player_add_xp(Player *p, int amount);

/* Draw the player */
void player_draw(const Player *p);

#endif /* PLAYER_H */
