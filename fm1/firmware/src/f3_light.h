/* SPDX-License-Identifier: GPL-3.0-only
 * Use only populated rows. HAL chooses max(backlight, step glow, active).
 * Publish duration last. No change to the timer, scan order or ADC. */
static void fm_background(void){
    if(fm1_led_bg_ns)return;
    for(unsigned col=0;col<FM1_NCOL;col++){
        unsigned rows=0;
        for(unsigned row=1;row<=4;row++)
            if(FM1_KEYMAP[row][col]>=0)rows|=1u<<row;
        fm1_led_bg[col]=rows;
    }
    fm1_led_bg_ns=1800u;
}
