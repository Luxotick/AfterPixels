/*
 * main.c - Game loop, state machine, and collision resolution
 * PSP Vampire Survivors (LuxotSurvivors)
 *
 * PSP Module Setup:
 *   PSP_MODULE_INFO: declares the module name, attributes, and version.
 *   PSP_MAIN_THREAD_ATTR: sets the main thread attributes.
 *     PSP_THREAD_ATTR_USER: run in user mode (required for most homebrew).
 *   PSP_HEAP_SIZE_KB: amount of heap memory to allocate.
 *
 * Game States:
 *   MENU     - Title screen, press START to play
 *   PLAYING  - Main gameplay loop
 *   LEVELUP  - Paused, showing upgrade choices
 *   GAMEOVER - Death screen, showing stats
 */
#include <pspuser.h>     /* PSP user-mode: kernel macros + thread functions */
#include <pspctrl.h>     /* Controller */
#include <pspgu.h>       /* Graphics */
#include <psprtc.h>      /* sceKernelGetSystemTimeWide */
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "render.h"
#include "input.h"
#include "utils.h"
#include "player.h"
#include "enemy.h"
#include "weapon.h"
#include "projectile.h"
#include "xp.h"

/* ── Helper: find nearest enemy by index (for chain/ricochet) ───────────── */
static int find_nearest_enemy_idx(float px, float py, int exclude_idx, float max_range_sq) {
    int   best = -1;
    float best_dist = max_range_sq;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (i == exclude_idx) continue;
        if (!g_enemies[i].active) continue;
        float dx = g_enemies[i].x - px;
        float dy = g_enemies[i].y - py;
        float d  = dx * dx + dy * dy;
        if (d < best_dist) {
            best_dist = d;
            best = i;
        }
    }
    return best;
}

/* ── PSP Module Registration ────────────────────────────────────────────── */
/*
 * PSP_MODULE_INFO: Required macro. Registers this as a PSP module.
 * Args: name, attributes (0 = user mode), major version, minor version.
 */
PSP_MODULE_INFO("LuxotSurvivors", 0, 1, 0);

/*
 * PSP_MAIN_THREAD_ATTR: Sets main thread to user mode.
 * PSP_THREAD_ATTR_USER is required for most homebrew applications.
 */
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER);

/*
 * PSP_HEAP_SIZE_KB: Allocate 12MB of heap.
 * PSP-1000 has ~24MB total; leave room for static data, stack, and VRAM.
 */
PSP_HEAP_SIZE_KB(12288);

/* ── Game State ─────────────────────────────────────────────────────────── */

typedef enum {
    GAME_STATE_MENU = 0,
    GAME_STATE_PLAYING,
    GAME_STATE_LEVELUP,
    GAME_STATE_GAMEOVER
} GameState;

/* ── Exit callback ──────────────────────────────────────────────────────── */
/*
 * PSP requires a callback thread to handle system events like HOME button.
 * Without this, pressing HOME will not exit cleanly.
 */
static int g_running = 1;

static int exit_callback(int arg1, int arg2, void *common) {
    (void)arg1; (void)arg2; (void)common;
    g_running = 0;
    return 0;
}

static int callback_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    /*
     * sceKernelCreateCallback: create a callback for system events.
     * sceKernelRegisterExitCallback: register it for HOME button exit.
     */
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();  /* Sleep until callback fires */
    return 0;
}

static void setup_callbacks(void) {
    /*
     * Create a separate thread for the callback handler.
     * sceKernelCreateThread: creates a new thread.
     * Args: name, entry, priority, stack size, attrs, options.
     */
    int thid = sceKernelCreateThread("update_thread", callback_thread,
                                     0x11, 0xFA0, 0, 0);
    if (thid >= 0) {
        sceKernelStartThread(thid, 0, 0);
    }
}

/* ── Global game state ──────────────────────────────────────────────────── */

static GameState  g_state       = GAME_STATE_MENU;
static Player     g_player;
static float      g_elapsed     = 0.0f;   /* Total play time in seconds */
static int        g_pending_lvl = 0;      /* Pending level-ups to process */
static int        g_upgrade_cursor = 0;   /* Selected upgrade (0-3) */

/* ── Camera state ───────────────────────────────────────────────────────── */
/* These are read as extern by all draw functions via utils.h */
float g_cam_x = 0.0f;
float g_cam_y = 0.0f;
float g_zoom  = 0.6f; /* 0.6 = shows ~800x453 world units — more breathing room */

/* ── Debug panel state ──────────────────────────────────────────────────── */
static int g_debug_active  = 0;
static int g_debug_weapon_sel = 0;  /* Selected weapon type index (0..WEAPON_TYPE_COUNT-1) */

/* ── Collision: projectiles vs enemies ──────────────────────────────────── */

static void resolve_proj_enemy_collisions(void) {
    for (int pi = 0; pi < MAX_PROJECTILES; pi++) {
        Projectile *p = &g_projectiles[pi];
        if (!p->active) continue;

        /* BOMB: check if fuse expired, then explode */
        if (p->flags & PROJ_FLAG_BOMB) {
            if (p->fuse_timer <= 0.0f) {
                /* 
                 * AOE damage to all enemies in radius.
                 * We use a specific fuse_timer value (-1.0f) to mark that 
                 * damage has already been applied, while keeping it active
                 * for the explosion visual.
                 */
                if (p->fuse_timer > -0.5f) {
                    float r_sq = p->aoe_radius * p->aoe_radius;
                    for (int ei = 0; ei < MAX_ENEMIES; ei++) {
                        Enemy *e = &g_enemies[ei];
                        if (!e->active) continue;
                        float dx = e->x - p->x;
                        float dy = e->y - p->y;
                        if (dx * dx + dy * dy < r_sq) {
                            e->hp -= p->damage;
                            if (e->hp <= 0) {
                                e->hp = 0;
                                g_player.kills++;
                                enemy_kill(e);
                            }
                        }
                    }
                    p->fuse_timer = -1.0f; /* Mark damage applied */
                }
                
                /* Deactivate only when lifetime expires (shows explosion) */
                if (p->lifetime <= 0.0f) p->active = 0;
            }
            continue;
        }

        for (int ei = 0; ei < MAX_ENEMIES; ei++) {
            Enemy *e = &g_enemies[ei];
            if (!e->active) continue;

            /* Ricochet: skip enemy we just hit */
            if ((p->flags & PROJ_FLAG_RICOCHET) && ei == p->last_hit_id) continue;

            if (circle_overlap(p->x, p->y, PROJ_RADIUS,
                               e->x, e->y, e->radius)) {
                e->hp -= p->damage;

                if (e->hp <= 0) {
                    e->hp = 0;
                    g_player.kills++;
                    enemy_kill(e);
                }

                /* CHAIN: jump to nearest enemy */
                if ((p->flags & PROJ_FLAG_CHAIN) && p->chain_left > 0) {
                    p->chain_left--;
                    int next = find_nearest_enemy_idx(e->x, e->y, ei, p->chain_range);
                    if (next >= 0) {
                        float dx = g_enemies[next].x - p->x;
                        float dy = g_enemies[next].y - p->y;
                        float len = sqrtf(dx * dx + dy * dy);
                        if (len > 0.001f) {
                            p->vx = (dx / len) * 250.0f;
                            p->vy = (dy / len) * 250.0f;
                        }
                        p->last_hit_id = ei;
                        break; /* Continue flying to next target */
                    } else {
                        p->active = 0;
                        break;
                    }
                }

                /* RICOCHET: bounce to another enemy */
                if ((p->flags & PROJ_FLAG_RICOCHET) && p->bounces > 0) {
                    p->bounces--;
                    int next = find_nearest_enemy_idx(e->x, e->y, ei, 120.0f * 120.0f);
                    if (next >= 0) {
                        float dx = g_enemies[next].x - p->x;
                        float dy = g_enemies[next].y - p->y;
                        float len = sqrtf(dx * dx + dy * dy);
                        if (len > 0.001f) {
                            float spd = sqrtf(p->vx * p->vx + p->vy * p->vy);
                            p->vx = (dx / len) * spd;
                            p->vy = (dy / len) * spd;
                        }
                        p->last_hit_id = ei;
                        break;
                    } else {
                        p->active = 0;
                        break;
                    }
                }

                /* Normal piercing */
                if (p->piercing > 0) {
                    p->piercing--;
                } else {
                    p->active = 0;
                    break;
                }
            }
        }
    }
}

/* ── Collision: player vs enemies ───────────────────────────────────────── */

static void resolve_player_enemy_collisions(void) {
    int thorns_dmg = passive_get_thorns_damage();
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &g_enemies[i];
        if (!e->active) continue;

        if (circle_overlap(g_player.x, g_player.y, PLAYER_RADIUS,
                           e->x, e->y, e->radius)) {
            player_damage(&g_player, e->damage);

            /* Thorns: deal contact damage back */
            if (thorns_dmg > 0) {
                e->hp -= thorns_dmg;
                if (e->hp <= 0) {
                    e->hp = 0;
                    g_player.kills++;
                    enemy_kill(e);
                }
            }
        }
    }
}

/* ── Level-up screen ────────────────────────────────────────────────────── */

static void update_levelup(void) {
    if (input_pressed(PSP_CTRL_UP)) {
        g_upgrade_cursor--;
        if (g_upgrade_cursor < 0) g_upgrade_cursor = LEVELUP_CHOICES - 1;
    }
    if (input_pressed(PSP_CTRL_DOWN)) {
        g_upgrade_cursor++;
        if (g_upgrade_cursor >= LEVELUP_CHOICES) g_upgrade_cursor = 0;
    }
    if (input_pressed(PSP_CTRL_CROSS) || input_pressed(PSP_CTRL_CIRCLE)) {
        levelup_apply_choice(g_upgrade_cursor);
        g_pending_lvl--;
        if (g_pending_lvl > 0) {
            levelup_generate_choices();
            g_upgrade_cursor = 0;
        } else {
            g_state = GAME_STATE_PLAYING;
        }
    }
}

static void draw_levelup(void) {
    /* Semi-transparent overlay */
    render_rect_i(50, 30, 380, 220, 0xCC111122);

    /* Border */
    render_rect_i(50, 30, 380, 2, COLOR_YELLOW);
    render_rect_i(50, 248, 380, 2, COLOR_YELLOW);
    render_rect_i(50, 30, 2, 220, COLOR_YELLOW);
    render_rect_i(428, 30, 2, 220, COLOR_YELLOW);

    render_text(160, 38, COLOR_YELLOW, "LEVEL UP!");
    render_text(90, 52, COLOR_WHITE, "Choose an upgrade:");

    for (int i = 0; i < LEVELUP_CHOICES; i++) {
        int uy = 68 + i * 42;
        int ux = 68;
        int uw = 340;

        /* Highlight selected */
        if (i == g_upgrade_cursor) {
            render_rect_i(ux, uy, uw, 36, 0xFF332244);
            render_rect_i(ux, uy, uw, 2, COLOR_YELLOW);
            render_rect_i(ux, uy + 34, uw, 2, COLOR_YELLOW);
        }

        LevelUpChoice *c = &g_levelup_choices[i];
        unsigned int name_color = (i == g_upgrade_cursor) ? COLOR_YELLOW : COLOR_WHITE;
        render_text(ux + 8, uy + 4, name_color, "%s", c->name);
        render_text(ux + 8, uy + 18, COLOR_GRAY, "%s", c->desc);
    }

    render_text(110, 236, COLOR_GRAY, "X/O to confirm  Up/Down to select");
}

/* ── Menu ───────────────────────────────────────────────────────────────── */

static void update_menu(void) {
    if (input_pressed(PSP_CTRL_START) || input_pressed(PSP_CTRL_CROSS)) {
        /* Start game */
        player_init(&g_player);
        enemy_pool_init();
        proj_pool_init();
        xp_pool_init();
        weapon_init();
        passive_init();
        g_elapsed     = 0.0f;
        g_pending_lvl = 0;
        rand_seed((unsigned int)get_time_us());
        g_state = GAME_STATE_PLAYING;
    }
}

static void draw_menu(void) {
    /* Title */
    render_text(140, 80, COLOR_YELLOW,  "LUXOT SURVIVORS");
    render_text(148, 100, 0xFFAAAAAA,   "Vampire Survivors for PSP");

    /* Instructions */
    render_text(148, 140, COLOR_WHITE,  "Analog / D-Pad : Move");
    render_text(148, 156, COLOR_WHITE,  "Auto-attack    : Automatic");
    render_text(148, 172, COLOR_WHITE,  "Survive as long as possible!");

    render_text(148, 210, COLOR_CYAN,   "Press START or X to begin");

    /* Decorative enemies */
    render_rect_i(80,  100, 16, 16, 0xFF3355FF);
    render_rect_i(370, 120, 12, 12, 0xFF33FFAA);
    render_rect_i(60,  160, 28, 28, 0xFF8833FF);
}

/* ── Game Over ──────────────────────────────────────────────────────────── */

static void update_gameover(void) {
    if (input_pressed(PSP_CTRL_START) || input_pressed(PSP_CTRL_CROSS)) {
        g_state = GAME_STATE_MENU;
    }
}

static void draw_gameover(void) {
    render_rect_i(80, 60, 320, 152, 0xCC110011);
    render_rect_i(80, 60, 320, 2, COLOR_RED);
    render_rect_i(80, 210, 320, 2, COLOR_RED);

    render_text(180, 76, COLOR_RED,    "GAME OVER");

    int mins = (int)(g_elapsed / 60.0f);
    int secs = (int)(g_elapsed) % 60;
    render_text(120, 108, COLOR_WHITE, "Survived: %02d:%02d", mins, secs);
    render_text(120, 124, COLOR_WHITE, "Level:    %d", g_player.level);
    render_text(120, 140, COLOR_WHITE, "Kills:    %d", g_player.kills);

    render_text(140, 180, COLOR_CYAN,  "Press START or X to retry");
}

/* ── Main gameplay update ───────────────────────────────────────────────── */

static void update_playing(float dt) {
    g_elapsed += dt;

    /* Update subsystems */
    player_update(&g_player, dt);
    enemy_spawn_manager(g_player.x, g_player.y, g_elapsed, dt);
    enemy_update_all(g_player.x, g_player.y, dt);
    weapon_update_all(g_player.x, g_player.y, dt);
    passive_update_all(g_player.x, g_player.y, dt);
    proj_update_all(dt);

    /* Collect XP gems (use vacuum-extended range) */
    float xp_range = passive_get_xp_range();
    int xp_gained = xp_update_range(g_player.x, g_player.y, xp_range);
    if (xp_gained > 0) {
        int leveled = player_add_xp(&g_player, xp_gained);
        if (leveled) {
            g_pending_lvl++;
            levelup_generate_choices();
            g_upgrade_cursor = 0;
            g_state = GAME_STATE_LEVELUP;
        }
    }

    /* Collision resolution */
    resolve_proj_enemy_collisions();
    resolve_player_enemy_collisions();

    /* Check death */
    if (!g_player.alive) {
        g_state = GAME_STATE_GAMEOVER;
    }

    /* SELECT = pause to menu */
    if (input_pressed(PSP_CTRL_SELECT) && !input_held(PSP_CTRL_LTRIGGER)) {
        g_state = GAME_STATE_MENU;
    }

    /* ── Camera update: follow player freely (infinite world) ──────────── */
    /* With zoom, camera origin = player position - half viewport in world units */
    g_cam_x = g_player.x - (SCREEN_W * 0.5f) / g_zoom;
    g_cam_y = g_player.y - (SCREEN_H * 0.5f) / g_zoom;

    /* ── Debug panel input (L + SELECT to toggle) ──────────────────────── */
    if (input_held(PSP_CTRL_LTRIGGER) && input_pressed(PSP_CTRL_SELECT)) {
        g_debug_active = !g_debug_active;
    }
    if (g_debug_active) {
        /* D-pad left/right: cycle weapon type */
        if (input_pressed(PSP_CTRL_LEFT)) {
            g_debug_weapon_sel--;
            if (g_debug_weapon_sel < 0) g_debug_weapon_sel = WEAPON_TYPE_COUNT - 1;
        }
        if (input_pressed(PSP_CTRL_RIGHT)) {
            g_debug_weapon_sel++;
            if (g_debug_weapon_sel >= WEAPON_TYPE_COUNT) g_debug_weapon_sel = 0;
        }
        /* Triangle: give weapon (or add if not owned) */
        if (input_pressed(PSP_CTRL_TRIANGLE)) {
            if (!weapon_has_type((WeaponType)g_debug_weapon_sel)) {
                weapon_add((WeaponType)g_debug_weapon_sel);
            }
        }
        /* Square: upgrade existing weapon of that type */
        if (input_pressed(PSP_CTRL_SQUARE)) {
            for (int wi = 0; wi < MAX_WEAPONS; wi++) {
                if (g_weapons[wi].active &&
                    g_weapons[wi].type == (WeaponType)g_debug_weapon_sel) {
                    weapon_upgrade(wi);
                    break;
                }
            }
        }
    }
}

static void draw_playing(void) {
    /* Draw world objects (back to front) */
    xp_draw_all();
    enemy_draw_all();
    proj_draw_all();
    weapon_draw_drones(g_player.x, g_player.y);
    passive_draw_all(g_player.x, g_player.y);
    player_draw(&g_player);

    /* HUD (screen-space, no camera offset) */
    render_hpbar(g_player.hp, g_player.max_hp);
    render_xpbar(g_player.xp, g_player.xp_to_next, g_player.level);
    render_hud(g_elapsed, g_player.level, g_player.kills);

    /* ── Debug panel overlay ─────────────────────────────────────────────── */
    if (g_debug_active) {
        static const char *k_wnames[WEAPON_TYPE_COUNT] = {
            "Orb","Spread","Orbit","Chain","Bomb","Aura","Ricochet","Drone","Laser"
        };
        int owned = weapon_has_type((WeaponType)g_debug_weapon_sel);

        /* Find level if owned */
        int wlevel = 0;
        for (int wi = 0; wi < MAX_WEAPONS; wi++) {
            if (g_weapons[wi].active && g_weapons[wi].type == (WeaponType)g_debug_weapon_sel) {
                wlevel = g_weapons[wi].level;
                break;
            }
        }

        /* Panel background */
        int px = SCREEN_W - 160, py = 30;
        render_rect_i(px, py, 155, 80, 0xCC111133);
        render_rect_i(px, py, 155, 2, COLOR_YELLOW);
        render_rect_i(px, py + 78, 155, 2, COLOR_YELLOW);

        render_text(px + 4, py + 4,  COLOR_YELLOW, "[DEBUG]");
        render_text(px + 4, py + 16, COLOR_WHITE,  "< %s >", k_wnames[g_debug_weapon_sel]);
        if (owned)
            render_text(px + 4, py + 28, COLOR_GREEN,  "Owned  Lv%d", wlevel);
        else
            render_text(px + 4, py + 28, COLOR_GRAY,   "Not owned");
        render_text(px + 4, py + 44, COLOR_CYAN,   "Tri=Give  Sq=Upgrade");
        render_text(px + 4, py + 56, COLOR_GRAY,   "L+SEL=close panel");
        render_text(px + 4, py + 66, COLOR_GRAY,   "Slots: %d/%d",
                    weapon_count_active(), MAX_WEAPONS);
    }
}

/* ── Entry point ────────────────────────────────────────────────────────── */

int main(void) {
    /* Register HOME button exit callback */
    setup_callbacks();

    /* Initialize rendering (GU + debug screen) */
    render_init();

    /* ── Fixed timestep loop ──────────────────────────────────────────── */
    /*
     * We use a fixed timestep of 1/60s for deterministic simulation.
     * The accumulator pattern ensures physics runs at a consistent rate
     * even if rendering is slower.
     *
     * sceKernelGetSystemTimeWide returns microseconds since boot.
     */
#define TARGET_FPS   60
#define FIXED_DT     (1.0f / (float)TARGET_FPS)
#define MAX_DT       0.1f   /* Cap to prevent spiral of death */

    SceInt64 prev_time = get_time_us();
    float accumulator = 0.0f;

    while (g_running) {
        /* Calculate delta time */
        SceInt64 now = get_time_us();
        float dt = (float)(now - prev_time) / 1000000.0f;
        prev_time = now;

        /* Cap delta time */
        if (dt > MAX_DT) dt = MAX_DT;
        accumulator += dt;

        /* Update input once per frame */
        input_update();

        /* Fixed timestep updates */
        while (accumulator >= FIXED_DT) {
            switch (g_state) {
                case GAME_STATE_MENU:
                    update_menu();
                    break;
                case GAME_STATE_PLAYING:
                    update_playing(FIXED_DT);
                    break;
                case GAME_STATE_LEVELUP:
                    update_levelup();
                    break;
                case GAME_STATE_GAMEOVER:
                    update_gameover();
                    break;
            }
            accumulator -= FIXED_DT;
        }

        /* Render current frame */
        render_begin();

        switch (g_state) {
            case GAME_STATE_MENU:
                draw_menu();
                break;
            case GAME_STATE_PLAYING:
                draw_playing();
                break;
            case GAME_STATE_LEVELUP:
                draw_playing();   /* Draw game world behind */
                draw_levelup();   /* Then overlay level-up UI */
                break;
            case GAME_STATE_GAMEOVER:
                draw_playing();   /* Draw final game state behind */
                draw_gameover();
                break;
        }

        render_end();
    }

    /* Cleanup */
    render_shutdown();

    /*
     * sceKernelExitGame: cleanly exits the homebrew application
     * and returns to the XMB (PSP menu).
     */
    sceKernelExitGame();
    return 0;
}
