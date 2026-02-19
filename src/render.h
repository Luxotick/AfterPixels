/*
 * render.h - GU 2D rendering helpers
 * PSP Vampire Survivors (LuxotSurvivors)
 *
 * Uses sceGu (PSP Graphics Utility) for 2D rendering.
 * The GU works with a display list: commands are written to a buffer,
 * then submitted to the GE (Graphics Engine) hardware.
 */
#ifndef RENDER_H
#define RENDER_H

#include <pspgu.h>      /* sceGu* functions, GU_* constants */
#include <pspdisplay.h> /* sceDisplaySetMode, sceDisplayWaitVblankStart */

/* PSP screen dimensions */
#define SCREEN_W  480
#define SCREEN_H  272

/* PSP framebuffer line width (must be power of 2, >= SCREEN_W) */
#define BUFFER_W  512

/* Color format: ABGR 8888 */
#define COLOR_WHITE   0xFFFFFFFF
#define COLOR_BLACK   0xFF000000
#define COLOR_RED     0xFF0000FF
#define COLOR_GREEN   0xFF00FF00
#define COLOR_BLUE    0xFFFF0000
#define COLOR_YELLOW  0xFF00FFFF
#define COLOR_CYAN    0xFFFFFF00
#define COLOR_MAGENTA 0xFFFF00FF
#define COLOR_GRAY    0xFF808080
#define COLOR_ORANGE  0xFF0080FF
#define COLOR_PURPLE  0xFF800080

/* ABGR helper macro: render.h uses ABGR byte order (PSP native) */
#define ABGR(a,b,g,r) (((a)<<24)|((b)<<16)|((g)<<8)|(r))

/* ── Lifecycle ──────────────────────────────────────────────────────────── */

/* Initialize GU, set up display lists and framebuffers */
void render_init(void);

/* Shutdown GU */
void render_shutdown(void);

/* Begin a new frame: clear screen, start display list */
void render_begin(void);

/* End frame: finish display list, swap buffers, wait vsync */
void render_end(void);

/* ── Primitives ─────────────────────────────────────────────────────────── */

/* Draw a filled rectangle */
void render_rect(float x, float y, float w, float h, unsigned int color);

/* Draw a filled rectangle with integer coords (faster) */
void render_rect_i(int x, int y, int w, int h, unsigned int color);

/* Draw a simple circle approximation (filled polygon) */
void render_circle(float cx, float cy, float radius, unsigned int color, int segments);

/* ── UI ─────────────────────────────────────────────────────────────────── */

/*
 * Draw text using pspDebugScreen (overlaid on GU frame).
 * pspDebugScreenPrintf is the simplest text output on PSP —
 * it writes directly to the framebuffer using a built-in 8x8 font.
 */
void render_text(int x, int y, unsigned int color, const char *fmt, ...);

/* Draw HP bar at top-left */
void render_hpbar(int hp, int max_hp);

/* Draw XP bar at bottom */
void render_xpbar(int xp, int xp_to_next, int level);

/* Draw elapsed time and level at top-right */
void render_hud(float elapsed, int level, int kills);

/* ── Sprite rendering (textured quads) ──────────────────────────────────── */

/* Begin/end batched orb sprite drawing (minimizes GU state changes) */
void render_orb_begin(void);
void render_orb_draw(float cx, float cy, int frame);
void render_orb_end(void);

/* Begin/end batched mermi (laser bullet) sprite drawing */
void render_mermi_begin(void);
void render_mermi_draw(float cx, float cy, int frame, float angle);
void render_mermi_end(void);

/* Bomb sprite batch: idle (8x8, 2-frame) or explosion (16x16) */
void render_bomb_begin(void);
void render_bomb_draw(float cx, float cy, int frame, int is_exploding);
void render_bomb_end(void);

/*
 * Static (non-animated) textured sprite.
 *   tex_data : RGBA pixel data (aligned(16))
 *   tex_w    : texture width  (must be POT, e.g. 16)
 *   tex_h    : texture height (must be POT, e.g. 16)
 *   img_w    : actual image width  (draw size, e.g. 16)
 *   img_h    : actual image height (draw size, e.g. 16)
 *   cx, cy   : center position on screen
 */
void render_sprite_static(const unsigned char *tex_data,
                          int tex_w, int tex_h,
                          int img_w, int img_h,
                          float cx, float cy);

#endif /* RENDER_H */
