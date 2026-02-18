/*
 * xp.h - XP gem pool and pickup logic
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#ifndef XP_H
#define XP_H

#define MAX_GEMS     256
#define GEM_RADIUS   5.0f   /* Collision pickup radius */
#define PICKUP_RANGE 20.0f  /* Auto-pickup range from player center */

typedef struct {
    float x, y;
    int   value;   /* XP amount */
    int   active;
} XpGem;

extern XpGem g_gems[MAX_GEMS];

void xp_pool_init(void);

/* Spawn a gem at (x, y) with given XP value */
void xp_gem_spawn(float x, float y, int value);

/*
 * Check all gems vs player position.
 * Collects gems within PICKUP_RANGE.
 * Returns total XP collected this frame.
 */
int xp_update(float px, float py);

/*
 * Same as xp_update but with custom pickup range (for XP vacuum passive).
 */
int xp_update_range(float px, float py, float range);

/* Draw all active gems */
void xp_draw_all(void);

#endif /* XP_H */
