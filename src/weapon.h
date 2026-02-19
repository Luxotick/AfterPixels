/*
 * weapon.h - Weapon definitions, auto-fire, passives, and upgrades
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#ifndef WEAPON_H
#define WEAPON_H

#include "enemy.h"

/* ── Weapon slot limits ─────────────────────────────────────────────────── */
#define MAX_WEAPONS  4   /* Active weapon slots (never increased) */

/* ── Weapon types ───────────────────────────────────────────────────────── */
typedef enum {
    WEAPON_ORB = 0,     /* Fires at nearest enemy */
    WEAPON_SPREAD,      /* Fires projectiles in a spread */
    WEAPON_ORBIT,       /* Orbiting projectiles (area weapon) */
    WEAPON_CHAIN,       /* Lightning that jumps between enemies */
    WEAPON_BOMB,        /* Delayed AOE explosion */
    WEAPON_AURA,        /* Constant damage area around player */
    WEAPON_RICOCHET,    /* Bounces between enemies */
    WEAPON_DRONE,       /* Orbiting helper that fires independently */
    WEAPON_LASER,       /* High-damage beam, long cooldown */
    WEAPON_TYPE_COUNT
} WeaponType;

/* ── Upgrade thresholds for behavior unlocks ────────────────────────────── */
#define UPGRADE_THRESH_EXTRA_PROJ   3   /* +1 projectile at level 3 */
#define UPGRADE_THRESH_CHAIN        5   /* partial chaining at level 5 */
#define UPGRADE_THRESH_CRIT         7   /* crit chance at level 7 */
#define UPGRADE_THRESH_SUPER       10   /* super behavior at level 10 */

/* ── Weapon struct ──────────────────────────────────────────────────────── */
typedef struct {
    WeaponType type;
    int        active;        /* Is this weapon slot in use? */

    /* Base stats (modified by upgrades) */
    float      cooldown;      /* Seconds between shots */
    float      timer;         /* Time since last shot */
    int        damage;        /* Damage per projectile */
    float      proj_speed;    /* Projectile speed (px/s) */
    int        piercing;      /* How many enemies projectile passes through */

    /* Infinite upgrade level */
    int        level;         /* Upgrade level (starts at 1, infinite) */

    /* Rotating/orbit state */
    float      orbit_angle;   /* For ORBIT, DRONE */

    /* Behavior modifiers (unlocked at upgrade thresholds) */
    int        proj_count;    /* Number of projectiles per fire */
    int        chain_count;   /* Number of chain jumps (CHAIN, or unlocked) */
    float      aoe_radius;    /* Explosion/aura radius */
    int        crit_chance;   /* Crit chance 0-100 (percent) */
    float      crit_mult;     /* Crit damage multiplier (e.g. 2.0) */

    /* BOMB: fuse timer */
    float      fuse_time;     /* Seconds before bomb detonates */

    /* DRONE: fire timer independent of main cooldown */
    float      drone_angle;
    float      drone_fire_timer;
} Weapon;

/* Player's weapon slots */
extern Weapon g_weapons[MAX_WEAPONS];

/* ── Passive weapons (slot-free) ────────────────────────────────────────── */

#define MAX_PASSIVES  4

typedef enum {
    PASSIVE_DAMAGE_AURA = 0,  /* Constant AOE damage around player */
    PASSIVE_THORNS,           /* Contact damage reflection */
    PASSIVE_XP_VACUUM,        /* Increased XP pickup range */
    PASSIVE_ORBIT_SHARDS,     /* Orbiting shards that damage enemies */
    PASSIVE_TYPE_COUNT
} PassiveType;

typedef struct {
    PassiveType type;
    int         active;
    int         level;         /* Upgrade level (starts at 1, infinite) */
    float       timer;         /* Internal timer */
    float       value;         /* Primary stat (damage, range, etc.) */
    float       orbit_angle;   /* For ORBIT_SHARDS */
} PassiveWeapon;

extern PassiveWeapon g_passives[MAX_PASSIVES];

/* ── Level-up choice system ─────────────────────────────────────────────── */

#define LEVELUP_CHOICES  4

typedef enum {
    CHOICE_UPGRADE_WEAPON = 0,  /* Upgrade existing weapon */
    CHOICE_NEW_WEAPON,          /* Add new weapon (if slot available) */
    CHOICE_PASSIVE_UPGRADE,     /* Upgrade/add passive */
} ChoiceCategory;

typedef struct {
    ChoiceCategory category;
    int            target_slot;  /* Weapon slot or passive index */
    WeaponType     weapon_type;  /* For new weapon choices */
    PassiveType    passive_type; /* For passive choices */
    char           name[32];
    char           desc[48];
} LevelUpChoice;

extern LevelUpChoice g_levelup_choices[LEVELUP_CHOICES];

/* ── API ────────────────────────────────────────────────────────────────── */

void weapon_init(void);
void weapon_update_all(float px, float py, float dt);
void weapon_draw_drones(float px, float py); /* Draw drone body sprites */
void weapon_add(WeaponType type);

/* Upgrade a weapon by 1 level (handles all stat scaling + threshold unlocks) */
void weapon_upgrade(int slot);

/* Passive weapons */
void passive_init(void);
void passive_update_all(float px, float py, float dt);
void passive_add(PassiveType type);
void passive_upgrade(int slot);
void passive_draw_all(float px, float py);

/* Get effective XP pickup range (base + vacuum passive bonus) */
float passive_get_xp_range(void);

/* Get thorns damage (0 if not active) */
int passive_get_thorns_damage(void);

/* Level-up choice generation */
void levelup_generate_choices(void);
void levelup_apply_choice(int choice_index);

/* Count active weapon slots */
int weapon_count_active(void);

/* Check if player has a specific weapon type */
int weapon_has_type(WeaponType type);

#endif /* WEAPON_H */
