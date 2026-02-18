/*
 * projectile.h - Projectile pool
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#ifndef PROJECTILE_H
#define PROJECTILE_H

#define MAX_PROJECTILES  256
#define PROJ_RADIUS      4.0f
#define PROJ_LIFETIME    3.0f  /* seconds before auto-despawn */

/* Projectile behavior flags */
typedef enum {
    PROJ_FLAG_NONE     = 0,
    PROJ_FLAG_CHAIN    = (1 << 0),  /* Jumps to nearby enemy on hit */
    PROJ_FLAG_BOMB     = (1 << 1),  /* Explodes after fuse timer */
    PROJ_FLAG_RICOCHET = (1 << 2),  /* Bounces to another enemy on hit */
    PROJ_FLAG_LASER    = (1 << 3),  /* Beam visual, instant hit */
} ProjFlags;

typedef struct {
    float x, y;
    float vx, vy;      /* Velocity (px/s) */
    int   damage;
    int   piercing;    /* How many enemies it can pass through */
    float lifetime;    /* Remaining lifetime in seconds */
    int   active;

    /* Extended behavior */
    int   flags;       /* ProjFlags bitmask */
    int   chain_left;  /* Remaining chain jumps */
    float chain_range; /* Range for chain jump (squared for perf) */
    float aoe_radius;  /* Explosion radius (BOMB) */
    float fuse_timer;  /* Countdown to detonation (BOMB) */
    int   bounces;     /* Remaining bounces (RICOCHET) */
    int   last_hit_id; /* Enemy index last hit (avoid re-hitting) */
    int   sprite_id;   /* 0 = colored rect, 1 = orb sprite */
} Projectile;

extern Projectile g_projectiles[MAX_PROJECTILES];

void proj_pool_init(void);

/* Spawn a projectile. Returns pointer or NULL if pool full. */
Projectile *proj_spawn(float x, float y, float vx, float vy,
                       int damage, int piercing);

/*
 * Update all projectiles: move, check lifetime.
 * Collision vs enemies is handled in main.c.
 */
void proj_update_all(float dt);

/* Draw all active projectiles */
void proj_draw_all(void);

#endif /* PROJECTILE_H */
