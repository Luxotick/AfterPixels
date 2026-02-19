/*
 * enemy.h - Enemy entity pool and AI
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#ifndef ENEMY_H
#define ENEMY_H

/* Maximum simultaneous enemies (object pool size) */
#define MAX_ENEMIES 128

/* Enemy collision radius (world px = screen px at zoom=1.0) */
#define ENEMY_RADIUS_NORMAL   5.0f   /* 10×10 px on screen — smaller than player */
#define ENEMY_RADIUS_FAST     3.0f   /*  6×6 px  — fastest, smallest */
#define ENEMY_RADIUS_TANK     9.0f   /* 18×18 px — big slow tank */

typedef enum {
    ENEMY_NORMAL = 0,  /* Balanced stats */
    ENEMY_FAST,        /* Low HP, high speed */
    ENEMY_TANK,        /* High HP, slow, high damage */
    ENEMY_TYPE_COUNT
} EnemyType;

typedef struct {
    float     x, y;       /* World position (center) */
    float     speed;      /* Movement speed (px/s) */
    int       hp, max_hp; /* Health */
    int       damage;     /* Contact damage to player per hit */
    float     radius;     /* Collision radius */
    EnemyType type;
    int       active;     /* 0 = slot is free */
    int       xp_value;   /* XP dropped on death */
} Enemy;

/* Global enemy pool */
extern Enemy g_enemies[MAX_ENEMIES];
extern int   g_enemy_count;  /* Number of active enemies */

/* Initialize the enemy pool */
void enemy_pool_init(void);

/*
 * Spawn an enemy of given type at position (x, y).
 * Applies difficulty multipliers from elapsed game time.
 * Returns pointer to spawned enemy, or NULL if pool is full.
 */
Enemy *enemy_spawn(EnemyType type, float x, float y, float elapsed);

/* Update all active enemies: move toward player, check contact */
void enemy_update_all(float px, float py, float dt);

/* Draw all active enemies */
void enemy_draw_all(void);

/* Deactivate an enemy (called on death) */
void enemy_kill(Enemy *e);

/*
 * Spawn manager: called each frame.
 * Manages spawn timer and increasing spawn rate over time.
 */
void enemy_spawn_manager(float px, float py, float elapsed, float dt);

#endif /* ENEMY_H */
