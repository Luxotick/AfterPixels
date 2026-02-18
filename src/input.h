/*
 * input.h - PSP controller input wrapper
 * PSP Vampire Survivors (LuxotSurvivors)
 *
 * Wraps sceCtrl* functions for clean game-side usage.
 * sceCtrl is the PSP controller library (libpspctrl).
 */
#ifndef INPUT_H
#define INPUT_H

#include <pspctrl.h>  /* SceCtrlData, PSP_CTRL_* constants */

/* Call once per frame before reading input */
void input_update(void);

/*
 * Returns 1 if button is currently held down.
 * button: PSP_CTRL_UP, PSP_CTRL_DOWN, PSP_CTRL_LEFT, PSP_CTRL_RIGHT,
 *         PSP_CTRL_CROSS, PSP_CTRL_CIRCLE, PSP_CTRL_SQUARE, PSP_CTRL_TRIANGLE,
 *         PSP_CTRL_START, PSP_CTRL_SELECT, PSP_CTRL_LTRIGGER, PSP_CTRL_RTRIGGER
 */
int input_held(unsigned int button);

/* Returns 1 only on the frame the button was first pressed */
int input_pressed(unsigned int button);

/*
 * Analog stick X axis, normalized to [-1.0, 1.0].
 * PSP analog raw range: 0-255, center ~128.
 * Dead zone applied.
 */
float input_analog_x(void);

/* Analog stick Y axis, normalized to [-1.0, 1.0]. */
float input_analog_y(void);

#endif /* INPUT_H */
