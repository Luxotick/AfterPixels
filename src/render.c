/*
 * render.c - GU 2D rendering implementation
 * PSP Vampire Survivors (LuxotSurvivors)
 *
 * PSP GU Overview:
 *   - sceGuInit()         : Initialize the GU library
 *   - sceGuStart()        : Begin recording a display list
 *   - sceGuFinish()       : End the display list
 *   - sceGuSync()         : Wait for GE to finish processing
 *   - sceGuSwapBuffers()  : Swap front/back framebuffers
 *   - sceDisplayWaitVblankStart() : Wait for vertical blank (vsync)
 *
 * All draw calls are recorded into a display list buffer (EDRAM or main RAM),
 * then sent to the GE hardware for execution.
 */
#include "render.h"
#include <math.h>
#include <stdio.h>
#include <stdarg.h>

/* ── 8x8 Bitmap Font (ASCII 32-127) ─────────────────────────────────────── */
static const unsigned char g_font_data[96][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /*   */
    {0x10,0x10,0x10,0x10,0x10,0x00,0x10,0x00}, /* ! */
    {0x28,0x28,0x00,0x00,0x00,0x00,0x00,0x00}, /* " */
    {0x28,0x28,0x7C,0x28,0x7C,0x28,0x28,0x00}, /* # */
    {0x10,0x3C,0x50,0x38,0x14,0x78,0x10,0x00}, /* $ */
    {0x60,0x64,0x08,0x10,0x20,0x4C,0x0C,0x00}, /* % */
    {0x30,0x48,0x50,0x20,0x54,0x48,0x34,0x00}, /* & */
    {0x10,0x10,0x20,0x00,0x00,0x00,0x00,0x00}, /* ' */
    {0x08,0x10,0x20,0x20,0x20,0x10,0x08,0x00}, /* ( */
    {0x20,0x10,0x08,0x08,0x08,0x10,0x20,0x00}, /* ) */
    {0x00,0x10,0x54,0x38,0x54,0x10,0x00,0x00}, /* * */
    {0x00,0x10,0x10,0x7C,0x10,0x10,0x00,0x00}, /* + */
    {0x00,0x00,0x00,0x00,0x00,0x10,0x10,0x20}, /* , */
    {0x00,0x00,0x00,0x7C,0x00,0x00,0x00,0x00}, /* - */
    {0x00,0x00,0x00,0x00,0x00,0x00,0x10,0x00}, /* . */
    {0x00,0x04,0x08,0x10,0x20,0x40,0x00,0x00}, /* / */
    {0x38,0x44,0x4C,0x54,0x64,0x44,0x38,0x00}, /* 0 */
    {0x10,0x30,0x10,0x10,0x10,0x10,0x38,0x00}, /* 1 */
    {0x38,0x44,0x04,0x08,0x10,0x20,0x7C,0x00}, /* 2 */
    {0x38,0x44,0x04,0x18,0x04,0x44,0x38,0x00}, /* 3 */
    {0x08,0x18,0x28,0x48,0x7C,0x08,0x08,0x00}, /* 4 */
    {0x7C,0x40,0x78,0x04,0x04,0x44,0x38,0x00}, /* 5 */
    {0x18,0x20,0x40,0x78,0x44,0x44,0x38,0x00}, /* 6 */
    {0x7C,0x04,0x08,0x10,0x20,0x20,0x20,0x00}, /* 7 */
    {0x38,0x44,0x44,0x38,0x44,0x44,0x38,0x00}, /* 8 */
    {0x38,0x44,0x44,0x3C,0x04,0x08,0x30,0x00}, /* 9 */
    {0x00,0x00,0x10,0x00,0x00,0x10,0x00,0x00}, /* : */
    {0x00,0x00,0x10,0x00,0x00,0x10,0x10,0x20}, /* ; */
    {0x04,0x08,0x10,0x20,0x10,0x08,0x04,0x00}, /* < */
    {0x00,0x00,0x7C,0x00,0x7C,0x00,0x00,0x00}, /* = */
    {0x40,0x20,0x10,0x08,0x10,0x20,0x40,0x00}, /* > */
    {0x38,0x44,0x04,0x08,0x10,0x00,0x10,0x00}, /* ? */
    {0x38,0x44,0x5C,0x54,0x5C,0x40,0x38,0x00}, /* @ */
    {0x38,0x44,0x44,0x7C,0x44,0x44,0x44,0x00}, /* A */
    {0x78,0x44,0x44,0x78,0x44,0x44,0x78,0x00}, /* B */
    {0x38,0x44,0x40,0x40,0x40,0x44,0x38,0x00}, /* C */
    {0x78,0x44,0x44,0x44,0x44,0x44,0x78,0x00}, /* D */
    {0x7C,0x40,0x40,0x78,0x40,0x40,0x7C,0x00}, /* E */
    {0x7C,0x40,0x40,0x78,0x40,0x40,0x40,0x00}, /* F */
    {0x38,0x44,0x40,0x5C,0x44,0x44,0x38,0x00}, /* G */
    {0x44,0x44,0x44,0x7C,0x44,0x44,0x44,0x00}, /* H */
    {0x38,0x10,0x10,0x10,0x10,0x10,0x38,0x00}, /* I */
    {0x1C,0x08,0x08,0x08,0x08,0x48,0x30,0x00}, /* J */
    {0x44,0x48,0x50,0x60,0x50,0x48,0x44,0x00}, /* K */
    {0x40,0x40,0x40,0x40,0x40,0x40,0x7C,0x00}, /* L */
    {0x44,0x6C,0x54,0x54,0x44,0x44,0x44,0x00}, /* M */
    {0x44,0x64,0x54,0x4C,0x44,0x44,0x44,0x00}, /* N */
    {0x38,0x44,0x44,0x44,0x44,0x44,0x38,0x00}, /* O */
    {0x78,0x44,0x44,0x78,0x40,0x40,0x40,0x00}, /* P */
    {0x38,0x44,0x44,0x44,0x54,0x48,0x34,0x00}, /* Q */
    {0x78,0x44,0x44,0x78,0x50,0x48,0x44,0x00}, /* R */
    {0x38,0x44,0x40,0x38,0x04,0x44,0x38,0x00}, /* S */
    {0x7C,0x10,0x10,0x10,0x10,0x10,0x10,0x00}, /* T */
    {0x44,0x44,0x44,0x44,0x44,0x44,0x38,0x00}, /* U */
    {0x44,0x44,0x44,0x44,0x28,0x28,0x10,0x00}, /* V */
    {0x44,0x44,0x44,0x54,0x54,0x6C,0x44,0x00}, /* W */
    {0x44,0x44,0x28,0x10,0x28,0x44,0x44,0x00}, /* X */
    {0x44,0x44,0x28,0x10,0x10,0x10,0x10,0x00}, /* Y */
    {0x7C,0x04,0x08,0x10,0x20,0x40,0x7C,0x00}, /* Z */
    {0x38,0x20,0x20,0x20,0x20,0x20,0x38,0x00}, /* [ */
    {0x00,0x40,0x20,0x10,0x08,0x04,0x00,0x00}, /* \\ */
    {0x38,0x08,0x08,0x08,0x08,0x08,0x38,0x00}, /* ] */
    {0x10,0x28,0x44,0x00,0x00,0x00,0x00,0x00}, /* ^ */
    {0x00,0x00,0x00,0x00,0x00,0x00,0x7C,0x00}, /* _ */
    {0x20,0x10,0x08,0x00,0x00,0x00,0x00,0x00}, /* ` */
    {0x00,0x00,0x38,0x04,0x3C,0x44,0x3C,0x00}, /* a */
    {0x40,0x40,0x78,0x44,0x44,0x44,0x78,0x00}, /* b */
    {0x00,0x00,0x38,0x44,0x40,0x44,0x38,0x00}, /* c */
    {0x04,0x04,0x3C,0x44,0x44,0x44,0x3C,0x00}, /* d */
    {0x00,0x00,0x38,0x44,0x7C,0x40,0x38,0x00}, /* e */
    {0x18,0x24,0x20,0x78,0x20,0x20,0x20,0x00}, /* f */
    {0x00,0x00,0x3C,0x44,0x44,0x3C,0x04,0x38}, /* g */
    {0x40,0x40,0x58,0x64,0x44,0x44,0x44,0x00}, /* h */
    {0x10,0x00,0x30,0x10,0x10,0x10,0x38,0x00}, /* i */
    {0x08,0x00,0x18,0x08,0x08,0x08,0x48,0x30}, /* j */
    {0x40,0x40,0x48,0x50,0x60,0x50,0x48,0x00}, /* k */
    {0x30,0x10,0x10,0x10,0x10,0x10,0x38,0x00}, /* l */
    {0x00,0x00,0x68,0x54,0x54,0x44,0x44,0x00}, /* m */
    {0x00,0x00,0x58,0x64,0x44,0x44,0x44,0x00}, /* n */
    {0x00,0x00,0x38,0x44,0x44,0x44,0x38,0x00}, /* o */
    {0x00,0x00,0x78,0x44,0x44,0x78,0x40,0x40}, /* p */
    {0x00,0x00,0x3C,0x44,0x44,0x3C,0x04,0x04}, /* q */
    {0x00,0x00,0x58,0x64,0x40,0x40,0x40,0x00}, /* r */
    {0x00,0x00,0x3C,0x40,0x38,0x04,0x78,0x00}, /* s */
    {0x20,0x20,0x78,0x20,0x20,0x24,0x18,0x00}, /* t */
    {0x00,0x00,0x44,0x44,0x44,0x4C,0x34,0x00}, /* u */
    {0x00,0x00,0x44,0x44,0x44,0x28,0x10,0x00}, /* v */
    {0x00,0x00,0x44,0x44,0x54,0x54,0x28,0x00}, /* w */
    {0x00,0x00,0x44,0x28,0x10,0x28,0x44,0x00}, /* x */
    {0x00,0x00,0x44,0x44,0x44,0x3C,0x04,0x38}, /* y */
    {0x00,0x00,0x7C,0x08,0x10,0x20,0x7C,0x00}, /* z */
    {0x0C,0x10,0x10,0x60,0x10,0x10,0x0C,0x00}, /* { */
    {0x10,0x10,0x10,0x00,0x10,0x10,0x10,0x00}, /* | */
    {0x60,0x10,0x10,0x0C,0x10,0x10,0x60,0x00}, /* } */
    {0x00,0x24,0x54,0x48,0x00,0x00,0x00,0x00}, /* ~ */
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* DEL */
};

/* ── Framebuffer layout ─────────────────────────────────────────────────── */
/*
 * PSP VRAM starts at 0x04000000 (accessed via GU as offset from base).
 * We use two framebuffers for double-buffering.
 * Each buffer: BUFFER_W * SCREEN_H * 4 bytes (32-bit color)
 */
#define FRAMEBUF_SIZE  (BUFFER_W * SCREEN_H * 4)

/* GU VRAM base pointer (PSP EDRAM) */
static void *g_draw_buf = (void *)0x00000000;  /* Back buffer  (draw here) */
static void *g_disp_buf = (void *)(FRAMEBUF_SIZE); /* Front buffer (display) */

/* Display list: commands written here, then sent to GE */
/* Must be 64-byte aligned; placed in uncached memory for DMA */
static unsigned int __attribute__((aligned(64))) g_disp_list[32768];

/* ── Vertex type ────────────────────────────────────────────────────────── */

/*
 * Float vertex: 16 bytes, naturally aligned.
 * Used for all 2D primitives with GU_COLOR_8888 | GU_VERTEX_32BITF.
 * Avoids MIPS alignment issues that packed 16-bit structs can cause.
 */
typedef struct {
    unsigned int color;
    float x, y, z;
} Vertex;

/* ── Init / Shutdown ────────────────────────────────────────────────────── */

void render_init(void) {
    sceGuInit();

    sceGuStart(GU_DIRECT, g_disp_list);

    /* Set draw buffer: format, pointer, line stride */
    sceGuDrawBuffer(GU_PSM_8888, g_draw_buf, BUFFER_W);

    /* Set display buffer (what's shown on screen) */
    sceGuDispBuffer(SCREEN_W, SCREEN_H, g_disp_buf, BUFFER_W);

    /* Set depth buffer (not strictly needed for 2D, but good practice) */
    sceGuDepthBuffer((void *)(FRAMEBUF_SIZE * 2), BUFFER_W);

    /*
     * sceGuOffset: Set the rendering offset.
     * PSP uses a 4096x4096 virtual coordinate space; we center our 480x272.
     */
    sceGuOffset(2048 - (SCREEN_W / 2), 2048 - (SCREEN_H / 2));

    /* Set viewport: maps normalized coords to screen pixels */
    sceGuViewport(2048, 2048, SCREEN_W, SCREEN_H);

    /* Depth range (for 2D we don't care much) */
    sceGuDepthRange(65535, 0);

    /* Scissor test: clip rendering to screen bounds */
    sceGuScissor(0, 0, SCREEN_W, SCREEN_H);
    sceGuEnable(GU_SCISSOR_TEST);

    /* Disable depth test for 2D (painter's algorithm) */
    sceGuDisable(GU_DEPTH_TEST);

    /* Disable lighting and back-face culling (pure 2D) */
    sceGuDisable(GU_LIGHTING);
    sceGuDisable(GU_CULL_FACE);

    /* Enable alpha blending for semi-transparent elements */
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);

    /* Disable textures by default (we draw solid colors) */
    sceGuDisable(GU_TEXTURE_2D);

    /* Use flat/smooth shading for colored vertices */
    sceGuShadeModel(GU_SMOOTH);

    /* Finish init display list */
    sceGuFinish();
    sceGuSync(0, 0);

    /* Turn on display — GU takes over from pspDebugScreen */
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

void render_shutdown(void) {
    sceGuDisplay(GU_FALSE);
    sceGuTerm();
}

/* ── Frame management ───────────────────────────────────────────────────── */

void render_begin(void) {
    /* Start a new display list for this frame */
    sceGuStart(GU_DIRECT, g_disp_list);

    /* Clear color and depth buffers */
    sceGuClearColor(0xFF1a0a2e);  /* Dark purple background */
    sceGuClearDepth(0);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
}

void render_end(void) {
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

/* ── Primitives ─────────────────────────────────────────────────────────── */

void render_rect(float x, float y, float w, float h, unsigned int color) {
    Vertex *v = (Vertex *)sceGuGetMemory(2 * sizeof(Vertex));
    v[0].color = color; v[0].x = x;     v[0].y = y;     v[0].z = 0;
    v[1].color = color; v[1].x = x + w; v[1].y = y + h; v[1].z = 0;
    sceGuDrawArray(GU_SPRITES,
        GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
        2, 0, v);
}

void render_rect_i(int x, int y, int w, int h, unsigned int color) {
    /* Use float vertices (naturally aligned, no packing issues on MIPS) */
    Vertex *v = (Vertex *)sceGuGetMemory(2 * sizeof(Vertex));
    v[0].color = color; v[0].x = (float)x;       v[0].y = (float)y;       v[0].z = 0;
    v[1].color = color; v[1].x = (float)(x + w); v[1].y = (float)(y + h); v[1].z = 0;
    sceGuDrawArray(GU_SPRITES,
        GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
        2, 0, v);
}

void render_circle(float cx, float cy, float radius, unsigned int color, int segments) {
    /*
     * Approximate a circle with a triangle fan.
     * GU_TRIANGLE_FAN: first vertex is center, rest form the perimeter.
     */
    if (segments < 3) segments = 3;
    if (segments > 32) segments = 32;

    typedef struct { unsigned int color; float x, y, z; } V;
    int count = segments + 2;
    V *v = (V *)sceGuGetMemory(count * sizeof(V));

    /* Center vertex */
    v[0].color = color; v[0].x = cx; v[0].y = cy; v[0].z = 0;

    float step = (2.0f * 3.14159265f) / (float)segments;
    for (int i = 0; i <= segments; i++) {
        float angle = step * i;
        v[i + 1].color = color;
        v[i + 1].x = cx + cosf(angle) * radius;
        v[i + 1].y = cy + sinf(angle) * radius;
        v[i + 1].z = 0;
    }

    sceGuDrawArray(GU_TRIANGLE_FAN,
        GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
        count, 0, v);
}

/* ── Text rendering ─────────────────────────────────────────────────────── */

void render_text(int x, int y, unsigned int color, const char *fmt, ...) {
    char buf[128];
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (len <= 0) return;
    if ((unsigned)len >= sizeof(buf)) len = sizeof(buf) - 1;

    /*
     * Optimized font renderer: instead of 1 sprite per pixel, we merge
     * consecutive horizontal set-pixels into a single sprite (run).
     * Worst case: 96 runs per glyph * 128 chars = 12288 sprites = ~400KB.
     * Typical text is far less.
     */
    /* First pass: count runs */
    int runs = 0;
    for (int i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)buf[i];
        if (ch < 32 || ch > 127) continue;
        const unsigned char *gl = g_font_data[ch - 32];
        for (int r = 0; r < 8; r++) {
            unsigned char bits = gl[r];
            int in_run = 0;
            for (int c = 0; c < 8; c++) {
                if (bits & (0x80 >> c)) {
                    if (!in_run) { runs++; in_run = 1; }
                } else {
                    in_run = 0;
                }
            }
        }
    }
    if (runs == 0) return;

    Vertex *v = (Vertex *)sceGuGetMemory(runs * 2 * sizeof(Vertex));
    int vi = 0;
    int cx = x;
    for (int i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)buf[i];
        if (ch < 32 || ch > 127) { cx += 8; continue; }
        const unsigned char *gl = g_font_data[ch - 32];
        for (int r = 0; r < 8; r++) {
            unsigned char bits = gl[r];
            int c = 0;
            while (c < 8) {
                if (bits & (0x80 >> c)) {
                    int start = c;
                    while (c < 8 && (bits & (0x80 >> c))) c++;
                    /* Emit one sprite for this horizontal run */
                    v[vi].color = color;
                    v[vi].x = (float)(cx + start);
                    v[vi].y = (float)(y + r);
                    v[vi].z = 0;
                    vi++;
                    v[vi].color = color;
                    v[vi].x = (float)(cx + c);
                    v[vi].y = (float)(y + r + 1);
                    v[vi].z = 0;
                    vi++;
                } else {
                    c++;
                }
            }
        }
        cx += 8;
    }

    sceGuDrawArray(GU_SPRITES,
        GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
        runs * 2, 0, v);
}

/* ── UI elements ────────────────────────────────────────────────────────── */

void render_hpbar(int hp, int max_hp) {
    if (max_hp <= 0) return;

    int bar_x = 8, bar_y = 8;
    int bar_w = 120, bar_h = 10;

    /* Background */
    render_rect_i(bar_x, bar_y, bar_w, bar_h, 0xFF333333);

    /* Fill */
    int fill = (hp * bar_w) / max_hp;
    if (fill < 0) fill = 0;
    if (fill > bar_w) fill = bar_w;

    unsigned int fill_color = (hp > max_hp / 4) ? 0xFF00CC44 : 0xFF0044FF;
    render_rect_i(bar_x, bar_y, fill, bar_h, fill_color);

    /* Border */
    render_rect_i(bar_x,           bar_y,           bar_w, 1, 0xFFAAAAAA);
    render_rect_i(bar_x,           bar_y + bar_h-1, bar_w, 1, 0xFFAAAAAA);
    render_rect_i(bar_x,           bar_y,           1, bar_h, 0xFFAAAAAA);
    render_rect_i(bar_x + bar_w-1, bar_y,           1, bar_h, 0xFFAAAAAA);

    /* HP text */
    render_text(bar_x + bar_w + 4, bar_y, COLOR_WHITE, "%d/%d", hp, max_hp);
}

void render_xpbar(int xp, int xp_to_next, int level) {
    if (xp_to_next <= 0) return;

    int bar_x = 0, bar_y = SCREEN_H - 6;
    int bar_w = SCREEN_W, bar_h = 6;

    render_rect_i(bar_x, bar_y, bar_w, bar_h, 0xFF222222);

    int fill = (xp * bar_w) / xp_to_next;
    if (fill < 0) fill = 0;
    if (fill > bar_w) fill = bar_w;

    render_rect_i(bar_x, bar_y, fill, bar_h, 0xFFFFAA00);
}

void render_hud(float elapsed, int level, int kills) {
    int mins = (int)(elapsed / 60.0f);
    int secs = (int)(elapsed) % 60;

    /* Timer at top-right */
    render_text(SCREEN_W - 80, 8, COLOR_WHITE, "%02d:%02d", mins, secs);

    /* Level */
    render_text(SCREEN_W - 80, 20, COLOR_YELLOW, "LVL %d", level);

    /* Kill count */
    render_text(SCREEN_W - 80, 32, COLOR_CYAN, "K:%d", kills);
}

/* ── Sprite rendering ───────────────────────────────────────────────────── */

#include "orb_data.h"

/* Textured vertex: UV + position (no color — texture replaces it) */
typedef struct {
    float u, v;
    float x, y, z;
} TexVertex;

void render_orb_begin(void) {
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexImage(0, ORB_TEX_W, ORB_TEX_H, ORB_TEX_W,
                  (const void *)orb_texture_data);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
}

void render_orb_draw(float cx, float cy, int frame) {
    if (frame < 0 || frame >= ORB_FRAME_COUNT) frame = 0;

    float u0 = (float)(frame * ORB_FRAME_W);
    float v0 = 0.0f;
    float u1 = u0 + (float)ORB_FRAME_W;
    float v1 = (float)ORB_FRAME_H;

    float hw = ORB_FRAME_W * 0.5f;
    float hh = ORB_FRAME_H * 0.5f;

    TexVertex *v = (TexVertex *)sceGuGetMemory(2 * sizeof(TexVertex));
    v[0].u = u0; v[0].v = v0;
    v[0].x = cx - hw; v[0].y = cy - hh; v[0].z = 0;
    v[1].u = u1; v[1].v = v1;
    v[1].x = cx + hw; v[1].y = cy + hh; v[1].z = 0;

    sceGuDrawArray(GU_SPRITES,
        GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
        2, 0, v);
}

void render_orb_end(void) {
    sceGuDisable(GU_TEXTURE_2D);
}

/* ── Mermi (laser bullet) sprite renderer ──────────────────────────────── */

#include "mermi_data.h"

void render_mermi_begin(void) {
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexImage(0, MERMI_TEX_W, MERMI_TEX_H, MERMI_TEX_W,
                  (const void *)mermi_texture_data);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
}

void render_mermi_draw(float cx, float cy, int frame, float angle) {
    if (frame < 0 || frame >= MERMI_FRAME_COUNT) frame = 0;

    float u0 = (float)(frame * MERMI_FRAME_W);
    float v0 = 0.0f;
    float u1 = u0 + (float)MERMI_FRAME_W;
    float v1 = (float)MERMI_FRAME_H;

    float hw = MERMI_FRAME_W * 0.5f;
    float hh = MERMI_FRAME_H * 0.5f;

    /*
     * Sprite default faces "north" (up = -Y), but atan2(vy,vx) gives the
     * angle from the +X axis.  Offset by +PI/2 so that the sprite tip
     * points in the direction of travel.
     */
    float ca = cosf(angle + 1.5707963f);   /* cos(angle + pi/2) */
    float sa = sinf(angle + 1.5707963f);   /* sin(angle + pi/2) */

    /*
     * Rotate the four corners of the sprite quad around the center (cx,cy).
     * Local space corners (before rotation):
     *   TL = (-hw, -hh),  TR = ( hw, -hh)
     *   BL = (-hw,  hh),  BR = ( hw,  hh)
     * Rotation:  x' = x*ca - y*sa + cx
     *            y' = x*sa + y*ca + cy
     */
    /* GU_TRIANGLE_STRIP with UV-textured vertices (no per-vertex color) */
    TexVertex *v = (TexVertex *)sceGuGetMemory(4 * sizeof(TexVertex));

    /* Top-left */
    v[0].u = u0; v[0].v = v0;
    v[0].x = (-hw)*ca - (-hh)*sa + cx;
    v[0].y = (-hw)*sa + (-hh)*ca + cy;
    v[0].z = 0;

    /* Top-right */
    v[1].u = u1; v[1].v = v0;
    v[1].x = ( hw)*ca - (-hh)*sa + cx;
    v[1].y = ( hw)*sa + (-hh)*ca + cy;
    v[1].z = 0;

    /* Bottom-left */
    v[2].u = u0; v[2].v = v1;
    v[2].x = (-hw)*ca - ( hh)*sa + cx;
    v[2].y = (-hw)*sa + ( hh)*ca + cy;
    v[2].z = 0;

    /* Bottom-right */
    v[3].u = u1; v[3].v = v1;
    v[3].x = ( hw)*ca - ( hh)*sa + cx;
    v[3].y = ( hw)*sa + ( hh)*ca + cy;
    v[3].z = 0;

    sceGuDrawArray(GU_TRIANGLE_STRIP,
        GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
        4, 0, v);
}

void render_mermi_end(void) {
    sceGuDisable(GU_TEXTURE_2D);
}

/* ── Bomb / explosion sprite renderer ──────────────────────────────────── */

#include "bomb_data.h"

void render_bomb_begin(void) {
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexImage(0, BOMB_TEX_W, BOMB_TEX_H, BOMB_TEX_W,
                  (const void *)bomb_texture_data);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
}

/*
 * frame        : 0 or 1 for idle bomb animation
 * is_exploding : 0 = draw 8x8 idle bomb, 1 = draw 16x16 explosion
 */
void render_bomb_draw(float cx, float cy, int frame, int is_exploding) {
    float u0, v0, u1, v1, hw, hh;

    if (is_exploding) {
        /* Explosion frame: x=16, y=0, 16x16 */
        u0 = (float)BOMB_EXPL_X;
        v0 = 0.0f;
        u1 = u0 + (float)BOMB_EXPL_W;
        v1 = (float)BOMB_EXPL_H;
        hw = BOMB_EXPL_W * 0.5f;
        hh = BOMB_EXPL_H * 0.5f;
    } else {
        /* Idle bomb frames: x = frame*8, y = 0, 8x8 */
        if (frame < 0 || frame >= BOMB_IDLE_FRAMES) frame = 0;
        u0 = (float)(frame * BOMB_IDLE_FRAME_W);
        v0 = 0.0f;
        u1 = u0 + (float)BOMB_IDLE_FRAME_W;
        v1 = (float)BOMB_IDLE_FRAME_H;
        hw = BOMB_IDLE_FRAME_W * 0.5f;
        hh = BOMB_IDLE_FRAME_H * 0.5f;
    }

    TexVertex *v = (TexVertex *)sceGuGetMemory(2 * sizeof(TexVertex));
    v[0].u = u0; v[0].v = v0;
    v[0].x = cx - hw; v[0].y = cy - hh; v[0].z = 0;
    v[1].u = u1; v[1].v = v1;
    v[1].x = cx + hw; v[1].y = cy + hh; v[1].z = 0;

    sceGuDrawArray(GU_SPRITES,
        GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
        2, 0, v);
}

void render_bomb_end(void) {
    sceGuDisable(GU_TEXTURE_2D);
}

void render_sprite_static(const unsigned char *tex_data,
                          int tex_w, int tex_h,
                          int img_w, int img_h,
                          float cx, float cy) {
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexImage(0, tex_w, tex_h, tex_w, (const void *)tex_data);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);

    float hw = img_w * 0.5f;
    float hh = img_h * 0.5f;

    TexVertex *v = (TexVertex *)sceGuGetMemory(2 * sizeof(TexVertex));
    v[0].u = 0.0f;     v[0].v = 0.0f;
    v[0].x = cx - hw;  v[0].y = cy - hh;  v[0].z = 0;
    v[1].u = (float)img_w; v[1].v = (float)img_h;
    v[1].x = cx + hw;  v[1].y = cy + hh;  v[1].z = 0;

    sceGuDrawArray(GU_SPRITES,
        GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
        2, 0, v);

    sceGuDisable(GU_TEXTURE_2D);
}
