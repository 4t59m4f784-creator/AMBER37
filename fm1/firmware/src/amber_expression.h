/* SPDX-License-Identifier: GPL-3.0-only
 * FM-1: channel pressure, wheel and pitch from incoming MIDI. */
static unsigned xp_down,xp_bank;
static float xp_at,xp_mod,xp_pitch;
static int xp_live(void){return 0;}
static void xp_controls(unsigned mask){
    if(mask&1u)ks_pressure(engine,xp_at);
    if(mask&2u)ks_modwheel(engine,xp_mod);
    if(mask&12u)ks_bend(engine,xp_pitch);
}
static void xp_restore(void){xp_controls(15);}
