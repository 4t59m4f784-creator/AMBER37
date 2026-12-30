/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
/* Called by the existing panel refresh. Start each change in the lit phase,
 * including recalls. The unsigned subtraction also covers the timer wrap. */
static void amber_octave_leds(int octave)
{
    static int previous;
    static uint32_t start;
    uint32_t now = fm1_ms;
    if (previous != octave) {
        previous = octave;
        start = now;
    }
    unsigned distance = (unsigned)(octave < 0 ? -octave : octave);
    uint32_t half_period = distance == 2u ? 512u : 256u;
    int lit = distance < 2u || !((now - start) & half_period);
    fm1_led_key(BTN_OCT_DOWN, octave < 0 && lit);
    fm1_led_key(BTN_OCT_UP, octave > 0 && lit);
}
