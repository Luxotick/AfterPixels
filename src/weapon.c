/*
 * weapon.c - Weapon system, passives, upgrades, and level-up choices
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#include "weapon.h"
#include "projectile.h"
#include "utils.h"
#include "render.h"
#include "xp.h"
#include "drone_data.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

Weapon        g_weapons[MAX_WEAPONS];
PassiveWeapon g_passives[MAX_PASSIVES];
LevelUpChoice g_levelup_choices[LEVELUP_CHOICES];

/* ── Helpers ────────────────────────────────────────────────────────────── */

static Enemy *find_nearest_enemy(float px, float py) {
    Enemy *nearest = NULL;
    float  best_dist = 1e9f;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!g_enemies[i].active) continue;
        float dx = g_enemies[i].x - px;
        float dy = g_enemies[i].y - py;
        float d  = dx * dx + dy * dy;
        if (d < best_dist) {
            best_dist = d;
            nearest   = &g_enemies[i];
        }
    }
    return nearest;
}

/* Apply crit: returns actual damage (possibly with crit multiplier) */
static int apply_crit(const Weapon *w, int base_damage) {
    if (w->crit_chance > 0 && rand_int(0, 99) < w->crit_chance) {
        return (int)(base_damage * w->crit_mult);
    }
    return base_damage;
}

/* ── Default weapon stats per type ──────────────────────────────────────── */

typedef struct {
    float cooldown;
    int   damage;
    float proj_speed;
    int   piercing;
    int   proj_count;
} WeaponDefaults;

static const WeaponDefaults k_weapon_defaults[WEAPON_TYPE_COUNT] = {
    /* ORB      */ { 0.85f,  28, 230.0f, 0, 1 },
    /* SPREAD   */ { 1.2f,   18, 210.0f, 1, 3 },
    /* ORBIT    */ { 0.04f,  12,   0.0f, 99, 4 },
    /* CHAIN    */ { 1.0f,   25, 250.0f, 0, 1 },
    /* BOMB     */ { 2.2f,   60,  90.0f, 0, 1 },
    /* AURA     */ { 0.4f,   16,   0.0f, 0, 0 },
    /* RICOCHET */ { 1.1f,   22, 220.0f, 0, 1 },
    /* DRONE    */ { 0.3f,   12, 200.0f, 0, 2 },
    /* LASER    */ { 2.5f,  120, 550.0f, 5, 1 },
};

/* ── Init ───────────────────────────────────────────────────────────────── */

static void weapon_set_defaults(Weapon *w, WeaponType type) {
    const WeaponDefaults *d = &k_weapon_defaults[type];
    w->type            = type;
    w->active          = 1;
    w->cooldown        = d->cooldown;
    w->timer           = 0.0f;
    w->damage          = d->damage;
    w->proj_speed      = d->proj_speed;
    w->piercing        = d->piercing;
    w->level           = 1;
    w->orbit_angle     = 0.0f;
    w->proj_count      = d->proj_count;
    w->chain_count     = (type == WEAPON_CHAIN) ? 3 : 0;
    w->aoe_radius      = (type == WEAPON_BOMB) ? 50.0f :
                          (type == WEAPON_AURA) ? 60.0f : 0.0f;
    w->crit_chance     = 0;
    w->crit_mult       = 2.0f;
    w->fuse_time       = (type == WEAPON_BOMB) ? 1.5f : 0.0f;
    w->drone_angle     = 0.0f;
    w->drone_fire_timer = 0.0f;
}

void weapon_init(void) {
    for (int i = 0; i < MAX_WEAPONS; i++) {
        memset(&g_weapons[i], 0, sizeof(Weapon));
        g_weapons[i].active = 0;
    }
    /* Give player the starting ORB weapon */
    weapon_set_defaults(&g_weapons[0], WEAPON_ORB);
}

void weapon_add(WeaponType type) {
    for (int i = 0; i < MAX_WEAPONS; i++) {
        if (!g_weapons[i].active) {
            weapon_set_defaults(&g_weapons[i], type);
            return;
        }
    }
}

int weapon_count_active(void) {
    int count = 0;
    for (int i = 0; i < MAX_WEAPONS; i++) {
        if (g_weapons[i].active) count++;
    }
    return count;
}

int weapon_has_type(WeaponType type) {
    for (int i = 0; i < MAX_WEAPONS; i++) {
        if (g_weapons[i].active && g_weapons[i].type == type) return 1;
    }
    return 0;
}

/* ── Infinite Upgrade System ────────────────────────────────────────────── */

void weapon_upgrade(int slot) {
    if (slot < 0 || slot >= MAX_WEAPONS) return;
    Weapon *w = &g_weapons[slot];
    if (!w->active) return;

    w->level++;

    /* ── Scaling per level (diminishing returns to stay balanced) ──── */
    /* Damage: +15% of base per level */
    int base_dmg = k_weapon_defaults[w->type].damage;
    w->damage = base_dmg + (int)(base_dmg * 0.15f * (w->level - 1));

    /* Cooldown: -5% per level, min 0.08s */
    float base_cd = k_weapon_defaults[w->type].cooldown;
    w->cooldown = base_cd * (1.0f - 0.05f * (w->level - 1));
    if (w->cooldown < 0.08f) w->cooldown = 0.08f;

    /* Piercing: +1 every 4 levels */
    w->piercing = k_weapon_defaults[w->type].piercing + (w->level / 4);

    /* ── Threshold-based behavior unlocks ─────────────────────────── */

    /* Extra projectile at level 3, and every 5 levels after */
    if (w->level >= UPGRADE_THRESH_EXTRA_PROJ) {
        int base_proj = k_weapon_defaults[w->type].proj_count;
        int bonus = 1 + (w->level - UPGRADE_THRESH_EXTRA_PROJ) / 5;
        w->proj_count = base_proj + bonus;
    }

    /* Chain: unlock partial chaining at level 5 (for non-chain weapons) */
    if (w->level >= UPGRADE_THRESH_CHAIN) {
        if (w->type == WEAPON_CHAIN) {
            /* Chain weapon: more jumps */
            w->chain_count = 3 + (w->level - UPGRADE_THRESH_CHAIN + 1);
        } else if (w->type == WEAPON_ORB || w->type == WEAPON_SPREAD) {
            /* Other weapons gain 1 chain at level 5, +1 every 5 after */
            w->chain_count = 1 + (w->level - UPGRADE_THRESH_CHAIN) / 5;
        }
    }

    /* Crit chance at level 7: starts at 5%, +3% per level beyond */
    if (w->level >= UPGRADE_THRESH_CRIT) {
        w->crit_chance = 5 + (w->level - UPGRADE_THRESH_CRIT) * 3;
        if (w->crit_chance > 50) w->crit_chance = 50;
    }

    /* Super: level 10+ bonuses */
    if (w->level >= UPGRADE_THRESH_SUPER) {
        w->crit_mult = 2.0f + (w->level - UPGRADE_THRESH_SUPER) * 0.1f;
        if (w->crit_mult > 4.0f) w->crit_mult = 4.0f;
        /* AOE grows for bomb/aura */
        if (w->type == WEAPON_BOMB) {
            w->aoe_radius = 50.0f + (w->level - UPGRADE_THRESH_SUPER) * 5.0f;
        }
        if (w->type == WEAPON_AURA) {
            w->aoe_radius = 60.0f + (w->level - UPGRADE_THRESH_SUPER) * 4.0f;
        }
    }

    /* RICOCHET: more bounces */
    if (w->type == WEAPON_RICOCHET) {
        w->piercing = 0; /* ricochet doesn't pierce, it bounces */
    }
}

/* ── Fire functions ─────────────────────────────────────────────────────── */

static void fire_orb(Weapon *w, float px, float py) {
    Enemy *target = find_nearest_enemy(px, py);
    if (!target) return;

    int dmg = apply_crit(w, w->damage);

    for (int n = 0; n < w->proj_count; n++) {
        float dx = target->x - px;
        float dy = target->y - py;
        vec2_normalize(&dx, &dy);
        /* Slight spread for extra projectiles */
        if (n > 0) {
            float offs = (n % 2 == 0 ? 1.0f : -1.0f) * 0.15f * ((n + 1) / 2);
            float c = cosf(offs), s = sinf(offs);
            float ndx = dx * c - dy * s;
            float ndy = dx * s + dy * c;
            dx = ndx; dy = ndy;
        }
        Projectile *p = proj_spawn(px, py, dx * w->proj_speed, dy * w->proj_speed,
                                   dmg, w->piercing);
        if (p) {
            p->sprite_id = 1;
            if (w->chain_count > 0) {
                p->flags |= PROJ_FLAG_CHAIN;
                p->chain_left = w->chain_count;
                p->chain_range = 80.0f * 80.0f;
            }
        }
    }
}

static void fire_spread(Weapon *w, float px, float py) {
    Enemy *target = find_nearest_enemy(px, py);
    float base_angle = target ? atan2f(target->y - py, target->x - px) : 0.0f;

    int dmg = apply_crit(w, w->damage);
    int count = w->proj_count;
    float total_arc = 0.7f; /* ~40 degrees total */
    float step = (count > 1) ? total_arc / (count - 1) : 0.0f;
    float start = -total_arc * 0.5f;

    for (int i = 0; i < count; i++) {
        float angle = base_angle + start + step * i;
        float vx = cosf(angle) * w->proj_speed;
        float vy = sinf(angle) * w->proj_speed;
        Projectile *p = proj_spawn(px, py, vx, vy, dmg, w->piercing);
        if (p && w->chain_count > 0) {
            p->flags |= PROJ_FLAG_CHAIN;
            p->chain_left = w->chain_count;
            p->chain_range = 80.0f * 80.0f;
        }
    }
}

static void fire_orbit(Weapon *w, float px, float py) {
    w->orbit_angle += 0.1f;
    if (w->orbit_angle > 6.2832f) w->orbit_angle -= 6.2832f;

    float orbit_r = 40.0f + w->level * 2.0f;
    int count = w->proj_count;
    float angle_step = 6.2832f / count;

    for (int i = 0; i < count; i++) {
        float angle = w->orbit_angle + i * angle_step;
        float ox = px + cosf(angle) * orbit_r;
        float oy = py + sinf(angle) * orbit_r;
        float speed = 120.0f;
        float vx = -sinf(angle) * speed;
        float vy =  cosf(angle) * speed;

        Projectile *p = proj_spawn(ox, oy, vx, vy, w->damage, w->piercing);
        if (p) p->lifetime = 0.08f;
    }
}

static void fire_chain(Weapon *w, float px, float py) {
    Enemy *target = find_nearest_enemy(px, py);
    if (!target) return;

    int dmg = apply_crit(w, w->damage);

    for (int n = 0; n < w->proj_count; n++) {
        float dx = target->x - px;
        float dy = target->y - py;
        vec2_normalize(&dx, &dy);
        if (n > 0) {
            float offs = (n % 2 == 0 ? 1.0f : -1.0f) * 0.2f * ((n + 1) / 2);
            float c = cosf(offs), s = sinf(offs);
            float ndx = dx * c - dy * s;
            float ndy = dx * s + dy * c;
            dx = ndx; dy = ndy;
        }
        Projectile *p = proj_spawn(px, py, dx * w->proj_speed, dy * w->proj_speed,
                                   dmg, 0);
        if (p) {
            p->flags = PROJ_FLAG_CHAIN;
            p->chain_left = w->chain_count;
            p->chain_range = 100.0f * 100.0f;
        }
    }
}

static void fire_bomb(Weapon *w, float px, float py) {
    Enemy *target = find_nearest_enemy(px, py);
    if (!target) return;

    int dmg = apply_crit(w, w->damage);
    float dx = target->x - px;
    float dy = target->y - py;
    vec2_normalize(&dx, &dy);

    for (int n = 0; n < w->proj_count; n++) {
        float ox = 0, oy = 0;
        if (n > 0) {
            ox = (float)rand_int(-15, 15);
            oy = (float)rand_int(-15, 15);
        }
        Projectile *p = proj_spawn(px + ox, py + oy,
                                   dx * w->proj_speed, dy * w->proj_speed,
                                   dmg, 0);
        if (p) {
            p->flags      = PROJ_FLAG_BOMB;
            p->fuse_timer = w->fuse_time;
            p->aoe_radius = w->aoe_radius;
            p->lifetime   = w->fuse_time + 0.5f;
            p->sprite_id  = 4;  /* bomb sprite */
        }
    }
}

static void fire_aura(Weapon *w, float px, float py) {
    /* No projectiles — direct AOE damage around player */
    int dmg = apply_crit(w, w->damage);
    float r_sq = w->aoe_radius * w->aoe_radius;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!g_enemies[i].active) continue;
        float dx = g_enemies[i].x - px;
        float dy = g_enemies[i].y - py;
        if (dx * dx + dy * dy < r_sq) {
            g_enemies[i].hp -= dmg;
            if (g_enemies[i].hp <= 0) {
                g_enemies[i].hp = 0;
                enemy_kill(&g_enemies[i]);
            }
        }
    }
}

static void fire_ricochet(Weapon *w, float px, float py) {
    Enemy *target = find_nearest_enemy(px, py);
    if (!target) return;

    int dmg = apply_crit(w, w->damage);

    for (int n = 0; n < w->proj_count; n++) {
        float dx = target->x - px;
        float dy = target->y - py;
        vec2_normalize(&dx, &dy);
        if (n > 0) {
            float offs = (n % 2 == 0 ? 1.0f : -1.0f) * 0.25f * ((n + 1) / 2);
            float c = cosf(offs), s = sinf(offs);
            float ndx = dx * c - dy * s;
            float ndy = dx * s + dy * c;
            dx = ndx; dy = ndy;
        }
        Projectile *p = proj_spawn(px, py, dx * w->proj_speed, dy * w->proj_speed,
                                   dmg, 0);
        if (p) {
            p->flags = PROJ_FLAG_RICOCHET;
            p->bounces = 3 + w->level / 3;
            p->last_hit_id = -1;
        }
    }
}

static void fire_drone(Weapon *w, float px, float py) {
    /* Advance orbit angle: rotate drones around player */
    w->drone_angle += 0.08f;
    if (w->drone_angle > 6.2832f) w->drone_angle -= 6.2832f;

    float orbit_r = 50.0f;
    int drone_count = w->proj_count;
    float angle_step = 6.2832f / drone_count;

    /* Each call to fire_drone fires one bullet per drone — rate is
     * controlled by w->cooldown in weapon_update_all (already correct). */
    for (int d = 0; d < drone_count; d++) {
        float angle = w->drone_angle + d * angle_step;
        float dx = px + cosf(angle) * orbit_r;
        float dy = py + sinf(angle) * orbit_r;

        Enemy *target = find_nearest_enemy(dx, dy);
        if (!target) continue;

        float tdx = target->x - dx;
        float tdy = target->y - dy;
        vec2_normalize(&tdx, &tdy);

        int dmg = apply_crit(w, w->damage);
        Projectile *bullet = proj_spawn(dx, dy, tdx * w->proj_speed, tdy * w->proj_speed,
                                        dmg, w->piercing);
        if (bullet) bullet->sprite_id = 2;  /* pizza.png */
    }
}

void weapon_draw_drones(float px, float py) {
    for (int i = 0; i < MAX_WEAPONS; i++) {
        Weapon *w = &g_weapons[i];
        if (!w->active || w->type != WEAPON_DRONE) continue;

        float orbit_r = 50.0f;
        int drone_count = w->proj_count;
        float angle_step = 6.2832f / drone_count;

        for (int d = 0; d < drone_count; d++) {
            float angle = w->drone_angle + d * angle_step;
            float ddx = w2sx(px) + cosf(angle) * w2ss(orbit_r);
            float ddy = w2sy(py) + sinf(angle) * w2ss(orbit_r);

            /* Draw drone body at native pixel size (no size scaling) */
            render_sprite_static(drone_texture_data,
                                 DRONE_TEX_W, DRONE_TEX_H,
                                 DRONE_IMG_W, DRONE_IMG_H,
                                 ddx, ddy);
        }
    }
}

static void fire_laser(Weapon *w, float px, float py) {
    Enemy *target = find_nearest_enemy(px, py);
    if (!target) return;

    int dmg = apply_crit(w, w->damage);
    float dx = target->x - px;
    float dy = target->y - py;
    vec2_normalize(&dx, &dy);

    /* Spawn a fast, high-pierce projectile (beam effect) */
    for (int n = 0; n < w->proj_count; n++) {
        float ox = 0, oy = 0;
        if (n > 0) {
            ox = (float)rand_int(-5, 5);
            oy = (float)rand_int(-5, 5);
        }
        Projectile *p = proj_spawn(px + ox, py + oy,
                                   dx * w->proj_speed, dy * w->proj_speed,
                                   dmg, w->piercing);
        if (p) {
            p->flags     = PROJ_FLAG_LASER;
            p->lifetime  = 1.5f;
            p->sprite_id = 3;  /* mermi animated sprite */
        }
    }
}

/* ── Update ─────────────────────────────────────────────────────────────── */

void weapon_update_all(float px, float py, float dt) {
    for (int i = 0; i < MAX_WEAPONS; i++) {
        Weapon *w = &g_weapons[i];
        if (!w->active) continue;

        w->timer += dt;
        if (w->timer < w->cooldown) continue;
        w->timer -= w->cooldown;

        switch (w->type) {
            case WEAPON_ORB:      fire_orb(w, px, py);      break;
            case WEAPON_SPREAD:   fire_spread(w, px, py);   break;
            case WEAPON_ORBIT:    fire_orbit(w, px, py);    break;
            case WEAPON_CHAIN:    fire_chain(w, px, py);    break;
            case WEAPON_BOMB:     fire_bomb(w, px, py);     break;
            case WEAPON_AURA:     fire_aura(w, px, py);     break;
            case WEAPON_RICOCHET: fire_ricochet(w, px, py); break;
            case WEAPON_DRONE:    fire_drone(w, px, py);    break;
            case WEAPON_LASER:    fire_laser(w, px, py);    break;
            default: break;
        }
    }
}

/* ══════════════════════════════════════════════════════════════════════════
 *  PASSIVE WEAPONS
 * ══════════════════════════════════════════════════════════════════════════ */

static const char *k_passive_names[PASSIVE_TYPE_COUNT] = {
    "Damage Aura",
    "Thorns",
    "XP Vacuum",
    "Orbit Shards",
};

void passive_init(void) {
    for (int i = 0; i < MAX_PASSIVES; i++) {
        memset(&g_passives[i], 0, sizeof(PassiveWeapon));
        g_passives[i].active = 0;
    }
}

void passive_add(PassiveType type) {
    /* Check if already owned — if so, upgrade it instead */
    for (int i = 0; i < MAX_PASSIVES; i++) {
        if (g_passives[i].active && g_passives[i].type == type) {
            passive_upgrade(i);
            return;
        }
    }
    /* Find empty slot */
    for (int i = 0; i < MAX_PASSIVES; i++) {
        if (!g_passives[i].active) {
            g_passives[i].type   = type;
            g_passives[i].active = 1;
            g_passives[i].level  = 1;
            g_passives[i].timer  = 0.0f;
            g_passives[i].orbit_angle = 0.0f;
            switch (type) {
                case PASSIVE_DAMAGE_AURA: g_passives[i].value = 5.0f;  break;
                case PASSIVE_THORNS:      g_passives[i].value = 8.0f;  break;
                case PASSIVE_XP_VACUUM:   g_passives[i].value = 15.0f; break;
                case PASSIVE_ORBIT_SHARDS:g_passives[i].value = 6.0f;  break;
                default: break;
            }
            return;
        }
    }
}

void passive_upgrade(int slot) {
    if (slot < 0 || slot >= MAX_PASSIVES) return;
    PassiveWeapon *p = &g_passives[slot];
    if (!p->active) return;

    p->level++;
    /* Scale value: +20% per level */
    switch (p->type) {
        case PASSIVE_DAMAGE_AURA:
            p->value = 5.0f * (1.0f + 0.2f * (p->level - 1));
            break;
        case PASSIVE_THORNS:
            p->value = 8.0f * (1.0f + 0.25f * (p->level - 1));
            break;
        case PASSIVE_XP_VACUUM:
            p->value = 15.0f + 5.0f * (p->level - 1);
            break;
        case PASSIVE_ORBIT_SHARDS:
            p->value = 6.0f * (1.0f + 0.2f * (p->level - 1));
            break;
        default: break;
    }
}

void passive_update_all(float px, float py, float dt) {
    for (int i = 0; i < MAX_PASSIVES; i++) {
        PassiveWeapon *p = &g_passives[i];
        if (!p->active) continue;

        switch (p->type) {
            case PASSIVE_DAMAGE_AURA: {
                p->timer += dt;
                if (p->timer < 0.5f) break; /* Tick every 0.5s */
                p->timer -= 0.5f;
                int dmg = (int)p->value;
                float range_sq = (40.0f + p->level * 5.0f);
                range_sq *= range_sq;
                for (int e = 0; e < MAX_ENEMIES; e++) {
                    if (!g_enemies[e].active) continue;
                    float dx = g_enemies[e].x - px;
                    float dy = g_enemies[e].y - py;
                    if (dx * dx + dy * dy < range_sq) {
                        g_enemies[e].hp -= dmg;
                        if (g_enemies[e].hp <= 0) {
                            g_enemies[e].hp = 0;
                            enemy_kill(&g_enemies[e]);
                        }
                    }
                }
                break;
            }
            case PASSIVE_THORNS:
                /* Handled in collision resolution (main.c queries thorns damage) */
                break;
            case PASSIVE_XP_VACUUM:
                /* Handled by passive_get_xp_range() */
                break;
            case PASSIVE_ORBIT_SHARDS: {
                p->orbit_angle += 2.5f * dt;
                if (p->orbit_angle > 6.2832f) p->orbit_angle -= 6.2832f;
                /* Damage enemies that touch the shard positions */
                int shard_count = 3 + p->level / 3;
                if (shard_count > 8) shard_count = 8;
                float orbit_r = 35.0f;
                int dmg = (int)p->value;
                float angle_step = 6.2832f / shard_count;
                for (int s = 0; s < shard_count; s++) {
                    float angle = p->orbit_angle + s * angle_step;
                    float sx = px + cosf(angle) * orbit_r;
                    float sy = py + sinf(angle) * orbit_r;
                    for (int e = 0; e < MAX_ENEMIES; e++) {
                        if (!g_enemies[e].active) continue;
                        if (circle_overlap(sx, sy, 6.0f,
                                           g_enemies[e].x, g_enemies[e].y, g_enemies[e].radius)) {
                            g_enemies[e].hp -= dmg;
                            if (g_enemies[e].hp <= 0) {
                                g_enemies[e].hp = 0;
                                enemy_kill(&g_enemies[e]);
                            }
                        }
                    }
                }
                break;
            }
            default: break;
        }
    }
}

void passive_draw_all(float px, float py) {
    for (int i = 0; i < MAX_PASSIVES; i++) {
        PassiveWeapon *p = &g_passives[i];
        if (!p->active) continue;

        switch (p->type) {
            case PASSIVE_DAMAGE_AURA: {
                float r = w2ss(40.0f + p->level * 5.0f);
                render_circle(w2sx(px), w2sy(py), r, 0x220044FF, 16);
                break;
            }
            case PASSIVE_ORBIT_SHARDS: {
                int shard_count = 3 + p->level / 3;
                if (shard_count > 8) shard_count = 8;
                float orbit_r = w2ss(35.0f);
                float angle_step = 6.2832f / shard_count;
                float csx = w2sx(px);
                float csy = w2sy(py);
                for (int s = 0; s < shard_count; s++) {
                    float angle = p->orbit_angle + s * angle_step;
                    int sx = (int)(csx + cosf(angle) * orbit_r);
                    int sy = (int)(csy + sinf(angle) * orbit_r);
                    int ss = (int)(w2ss(2.0f)); if (ss < 1) ss = 1;
                    render_rect_i(sx - ss, sy - ss, ss*2, ss*2, COLOR_MAGENTA);
                }
                break;
            }
            default:
                break;
        }
    }
}

float passive_get_xp_range(void) {
    float range = PICKUP_RANGE; /* From xp.h: 20.0f */
    for (int i = 0; i < MAX_PASSIVES; i++) {
        if (g_passives[i].active && g_passives[i].type == PASSIVE_XP_VACUUM) {
            range += g_passives[i].value;
        }
    }
    return range;
}

int passive_get_thorns_damage(void) {
    for (int i = 0; i < MAX_PASSIVES; i++) {
        if (g_passives[i].active && g_passives[i].type == PASSIVE_THORNS) {
            return (int)g_passives[i].value;
        }
    }
    return 0;
}

/* ══════════════════════════════════════════════════════════════════════════
 *  LEVEL-UP CHOICE GENERATION
 * ══════════════════════════════════════════════════════════════════════════ */

static const char *k_weapon_names[WEAPON_TYPE_COUNT] = {
    "Orb", "Spread", "Orbit", "Chain", "Bomb",
    "Aura", "Ricochet", "Drone", "Laser"
};

/* Build an upgrade choice for an existing weapon */
static void build_weapon_upgrade_choice(LevelUpChoice *c, int slot) {
    Weapon *w = &g_weapons[slot];
    c->category    = CHOICE_UPGRADE_WEAPON;
    c->target_slot = slot;
    c->weapon_type = w->type;

    int next_level = w->level + 1;
    snprintf(c->name, sizeof(c->name), "%s Lv%d", k_weapon_names[w->type], next_level);

    /* Show what the next upgrade unlocks */
    if (next_level == UPGRADE_THRESH_EXTRA_PROJ) {
        snprintf(c->desc, sizeof(c->desc), "Extra projectile!");
    } else if (next_level == UPGRADE_THRESH_CHAIN) {
        snprintf(c->desc, sizeof(c->desc), "Gains chaining!");
    } else if (next_level == UPGRADE_THRESH_CRIT) {
        snprintf(c->desc, sizeof(c->desc), "Gains crit chance!");
    } else if (next_level == UPGRADE_THRESH_SUPER) {
        snprintf(c->desc, sizeof(c->desc), "SUPER upgrade!");
    } else {
        snprintf(c->desc, sizeof(c->desc), "Dmg/Speed boost");
    }
}

/* Build a new weapon choice */
static void build_new_weapon_choice(LevelUpChoice *c, WeaponType type) {
    c->category    = CHOICE_NEW_WEAPON;
    c->target_slot = -1;
    c->weapon_type = type;
    snprintf(c->name, sizeof(c->name), "New: %s", k_weapon_names[type]);

    switch (type) {
        case WEAPON_CHAIN:    snprintf(c->desc, sizeof(c->desc), "Lightning chain"); break;
        case WEAPON_BOMB:     snprintf(c->desc, sizeof(c->desc), "Delayed AOE bomb"); break;
        case WEAPON_AURA:     snprintf(c->desc, sizeof(c->desc), "Damage aura"); break;
        case WEAPON_RICOCHET: snprintf(c->desc, sizeof(c->desc), "Bouncing shots"); break;
        case WEAPON_DRONE:    snprintf(c->desc, sizeof(c->desc), "Orbiting helper"); break;
        case WEAPON_LASER:    snprintf(c->desc, sizeof(c->desc), "High-dmg beam"); break;
        case WEAPON_SPREAD:   snprintf(c->desc, sizeof(c->desc), "3-way spread shot"); break;
        case WEAPON_ORBIT:    snprintf(c->desc, sizeof(c->desc), "Orbiting projectiles"); break;
        default:              snprintf(c->desc, sizeof(c->desc), "Fires at enemies"); break;
    }
}

/* Build a passive upgrade/add choice */
static void build_passive_choice(LevelUpChoice *c, PassiveType type) {
    c->category    = CHOICE_PASSIVE_UPGRADE;
    c->target_slot = -1;
    c->passive_type = type;

    /* Check if player already has this passive */
    int owned = 0;
    int lvl = 0;
    for (int i = 0; i < MAX_PASSIVES; i++) {
        if (g_passives[i].active && g_passives[i].type == type) {
            owned = 1;
            lvl = g_passives[i].level;
            c->target_slot = i;
            break;
        }
    }

    if (owned) {
        snprintf(c->name, sizeof(c->name), "%s Lv%d", k_passive_names[type], lvl + 1);
        snprintf(c->desc, sizeof(c->desc), "Upgrade passive");
    } else {
        snprintf(c->name, sizeof(c->name), "New: %s", k_passive_names[type]);
        switch (type) {
            case PASSIVE_DAMAGE_AURA:  snprintf(c->desc, sizeof(c->desc), "AOE dmg around you"); break;
            case PASSIVE_THORNS:       snprintf(c->desc, sizeof(c->desc), "Contact dmg reflect"); break;
            case PASSIVE_XP_VACUUM:    snprintf(c->desc, sizeof(c->desc), "XP pickup range+"); break;
            case PASSIVE_ORBIT_SHARDS: snprintf(c->desc, sizeof(c->desc), "Orbiting shard dmg"); break;
            default: break;
        }
    }
}

void levelup_generate_choices(void) {
    int active_count = weapon_count_active();
    int slots_free = MAX_WEAPONS - active_count;

    /* Track which choices we've already generated to avoid duplicates */
    int used_weapon_slots[MAX_WEAPONS] = {0};
    int used_weapon_types[WEAPON_TYPE_COUNT] = {0};
    int used_passive_types[PASSIVE_TYPE_COUNT] = {0};

    /* Mark owned weapon types */
    for (int i = 0; i < MAX_WEAPONS; i++) {
        if (g_weapons[i].active) {
            used_weapon_types[g_weapons[i].type] = 1;
        }
    }

    for (int i = 0; i < LEVELUP_CHOICES; i++) {
        int roll = rand_int(0, 99);
        LevelUpChoice *c = &g_levelup_choices[i];
        memset(c, 0, sizeof(LevelUpChoice));

        if (roll < 60 || (slots_free == 0 && roll < 90)) {
            /* 60% (or 90% if no slots): upgrade existing weapon */
            /* Pick a random active weapon we haven't chosen yet */
            int found = 0;
            for (int tries = 0; tries < 10; tries++) {
                int slot = rand_int(0, MAX_WEAPONS - 1);
                if (g_weapons[slot].active && !used_weapon_slots[slot]) {
                    build_weapon_upgrade_choice(c, slot);
                    used_weapon_slots[slot] = 1;
                    found = 1;
                    break;
                }
            }
            if (!found) {
                /* Fallback: pick first available active */
                for (int s = 0; s < MAX_WEAPONS; s++) {
                    if (g_weapons[s].active && !used_weapon_slots[s]) {
                        build_weapon_upgrade_choice(c, s);
                        used_weapon_slots[s] = 1;
                        found = 1;
                        break;
                    }
                }
            }
            if (!found) {
                /* All upgrades exhausted, offer passive */
                PassiveType pt = (PassiveType)rand_int(0, PASSIVE_TYPE_COUNT - 1);
                build_passive_choice(c, pt);
            }
        } else if (roll < 90 && slots_free > 0) {
            /* 30%: new weapon */
            int found = 0;
            for (int tries = 0; tries < 20; tries++) {
                WeaponType wt = (WeaponType)rand_int(0, WEAPON_TYPE_COUNT - 1);
                if (!used_weapon_types[wt]) {
                    build_new_weapon_choice(c, wt);
                    used_weapon_types[wt] = 1;
                    found = 1;
                    break;
                }
            }
            if (!found) {
                /* All types owned, fall back to upgrade */
                for (int s = 0; s < MAX_WEAPONS; s++) {
                    if (g_weapons[s].active && !used_weapon_slots[s]) {
                        build_weapon_upgrade_choice(c, s);
                        used_weapon_slots[s] = 1;
                        found = 1;
                        break;
                    }
                }
                if (!found) {
                    PassiveType pt = (PassiveType)rand_int(0, PASSIVE_TYPE_COUNT - 1);
                    build_passive_choice(c, pt);
                }
            }
        } else {
            /* 10%: passive upgrade */
            int found = 0;
            for (int tries = 0; tries < 10; tries++) {
                PassiveType pt = (PassiveType)rand_int(0, PASSIVE_TYPE_COUNT - 1);
                if (!used_passive_types[pt]) {
                    build_passive_choice(c, pt);
                    used_passive_types[pt] = 1;
                    found = 1;
                    break;
                }
            }
            if (!found) {
                /* Passive fallback: upgrade a weapon */
                for (int s = 0; s < MAX_WEAPONS; s++) {
                    if (g_weapons[s].active && !used_weapon_slots[s]) {
                        build_weapon_upgrade_choice(c, s);
                        used_weapon_slots[s] = 1;
                        found = 1;
                        break;
                    }
                }
                if (!found) {
                    PassiveType pt = (PassiveType)(i % PASSIVE_TYPE_COUNT);
                    build_passive_choice(c, pt);
                }
            }
        }
    }
}

void levelup_apply_choice(int choice_index) {
    if (choice_index < 0 || choice_index >= LEVELUP_CHOICES) return;
    LevelUpChoice *c = &g_levelup_choices[choice_index];

    switch (c->category) {
        case CHOICE_UPGRADE_WEAPON:
            weapon_upgrade(c->target_slot);
            break;
        case CHOICE_NEW_WEAPON:
            if (weapon_count_active() < MAX_WEAPONS) {
                weapon_add(c->weapon_type);
            } else {
                /* Slots full — shouldn't happen, but upgrade random weapon */
                int s = rand_int(0, MAX_WEAPONS - 1);
                if (g_weapons[s].active) weapon_upgrade(s);
            }
            break;
        case CHOICE_PASSIVE_UPGRADE:
            if (c->target_slot >= 0) {
                passive_upgrade(c->target_slot);
            } else {
                passive_add(c->passive_type);
            }
            break;
    }
}
