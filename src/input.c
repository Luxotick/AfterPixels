/*
 * input.c - PSP controller input wrapper
 * PSP Vampire Survivors (LuxotSurvivors)
 */
#include "input.h"

/* Dead zone for analog stick: values within this range of center are ignored */
#define ANALOG_DEAD_ZONE 20

static SceCtrlData g_curr;  /* Current frame button state */
static SceCtrlData g_prev;  /* Previous frame button state */

void input_update(void) {
    g_prev = g_curr;
    /*
     * sceCtrlReadBufferedData: reads up to N buffered controller samples.
     * We read 1 sample (latest state).
     * PSP_CTRL_MODE_ANALOG: enables analog stick reporting.
     */
    sceCtrlSetSamplingCycle(0);              /* Sample every vsync */
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    sceCtrlReadBufferPositive(&g_curr, 1);
}

int input_held(unsigned int button) {
    return (g_curr.Buttons & button) != 0;
}

int input_pressed(unsigned int button) {
    /* True only if held now but NOT held last frame */
    return ((g_curr.Buttons & button) != 0) &&
           ((g_prev.Buttons & button) == 0);
}

float input_analog_x(void) {
    /* Raw: 0-255, center ~128 */
    int raw = (int)g_curr.Lx - 128;
    if (raw > -ANALOG_DEAD_ZONE && raw < ANALOG_DEAD_ZONE) return 0.0f;
    /* Normalize to [-1, 1] */
    return (float)raw / 127.0f;
}

float input_analog_y(void) {
    int raw = (int)g_curr.Ly - 128;
    if (raw > -ANALOG_DEAD_ZONE && raw < ANALOG_DEAD_ZONE) return 0.0f;
    return (float)raw / 127.0f;
}
