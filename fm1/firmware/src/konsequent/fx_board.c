/* SPDX-License-Identifier: GPL-3.0-only */
#include "fx_board.h"
#include <stdint.h>

#define FS 44100u
#define HALF_FRAMES 256u
#define KONSEQUENT_FX 1
#define REV_DIV 2u
#define OBV_HOST 1 /* shared parameter header excludes unrelated IRQ helpers */
#include "obv_dsp.h"
#include "obv_params.h"
#define AMBER_ECHO 1
#include "obv_fx.h"
void kf_select_echo(kf_echo_t cfg){echo_cfg=cfg;}

const uint8_t kf_max[KF_COUNT] = {127, 127, 127, NDDIV - 1, 127, 127, 127, 127, 127, 127, 127};

void kf_init(void)
{
    fx_init();
}

static unsigned bypass_clear;
void kf_begin_block(const uint8_t *values, unsigned mask, unsigned bpm)
{
    bypass_clear=0;
    patch_t p = {{0}};
    _Static_assert(P_REV_MIX - P_CHO_RATE + 1 == KF_COUNT, "SMKSYNTH effect layout changed");
    for (unsigned i = 0; i < KF_COUNT; i++) p.v[P_CHO_RATE + i] = values[i];
    if (!(mask & KF_CHORUS)) p.v[P_CHO_MIX] = 0;
    if (!(mask & KF_DELAY)) p.v[P_DLY_MIX] = 0;
    if (!(mask & KF_REVERB)) p.v[P_REV_MIX] = 0;
    fx_block(&p, FS * 60u / bpm);
}

/* Normal Q8 mix ramps reach zero within one DMA half. Delay and reverb
 * then decay with no send. Chorus stops advancing at zero mix, so retire
 * its old samples over four silent halves to avoid replaying a frozen tap. */
void kf_bypass_block(const uint8_t *values, unsigned bpm)
{
    unsigned cleared=bypass_clear;
    kf_begin_block(values,0,bpm);
    if(!smooth_c && cleared<CHO_N){
        for(unsigned i=0;i<HALF_FRAMES;i++)line_write(&cho,0);
        cleared+=HALF_FRAMES;
    }
    bypass_clear=cleared;
}
int kf_analog_windows(void) { return echo_mode!=0; }
/* F11. Reuse the existing executable SRAM copy region on the single-core
 * module. Code only. Keep the delay buffers and calibrated FX untouched. */
#if defined(BOARD_SMK37) && !BOARD_SMK37 && defined(KONSEQUENT_BOARD) && KONSEQUENT_BOARD && !defined(__APPLE__) && !defined(AMBER_CORE_PROBE)
__attribute__((section(".c1_text.fx11"),noinline,used))
#endif
void kf_mix(int32_t *out, const int32_t *dry, unsigned frames)
{
    fx_process(out, dry, dry, dry, frames);
}

/* R33: after an actual overrun, erase old delayed audio in small
 * slices. Never clear the entire pool in the audio interrupt. */
static unsigned flush_left;
void kf_flush_start(void) { flush_left=FX_MEM_N; }
int kf_flush_step(void) {
    unsigned n=flush_left>512u?512u:flush_left;
    flush_left-=n;
    __builtin_memset(fx_mem+flush_left,0,n*sizeof(*fx_mem));
    if (!flush_left) {
        rv_hold=rv_yl=rv_yr=rv_lp_in=rv_lpl=rv_lpr=0;
        dly_lpl=dly_lpr=0;
        rev_active=dly_active=0;
        echo_reset();
        return 1;
    }
    return 0;
}

/* F15: preset/favorite recall only, at zero output gain in the audio ISR.
 * The board checks its remaining time after each slice. Never reuse an
 * address before the last slice, even if the new program has no FX. */
int kf_recall_step(void)
{
    static unsigned pos;
    unsigned n=FX_MEM_N-pos;
    if(n>2048u)n=2048u;
    volatile int16_t *p=fx_mem+pos;
    pos+=n;
    while(n>=8u){
        p[0]=0;p[1]=0;p[2]=0;p[3]=0;
        p[4]=0;p[5]=0;p[6]=0;p[7]=0;
        p+=8;n-=8;
    }
    while(n--)*p++=0;
    if(pos!=FX_MEM_N)return 0;
    pos=flush_left=bypass_clear=0;
    smooth_c=smooth_d=smooth_r=0;
    cho_mix=dly_mix=rev_mix=0;
    cho_ph=rv_ph1=rv_ph2=fx_odd=0;
    rv_hold=rv_yl=rv_yr=rv_lp_in=rv_lpl=rv_lpr=0;
    rev_active=dly_active=0;
    echo_reset();
    echo_written=65536u; /* physically cleared, restore the original cold-start tap */
    echo_mode=echo_manual=echo_speed=0;
    echo_random=0xa12534b9u;
    echo_cfg=KF_ECHO_DEFAULT;
    fx_used=0;
    fx_init();
    return 1;
}
