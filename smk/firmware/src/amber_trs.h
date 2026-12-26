/* SPDX-License-Identifier: GPL-3.0-only
 * The audio IRQ counts rendered frames. TIMER5 only delivers the
 * scheduled byte on the first free UART slot. Single aligned publication
 * to the higher priority ISR: TIMER4 deadline with low bits valid/run. */
#pragma once
#define AM_RUN (1u<<17)
#define AM_PERIOD (44100u * 640u) /* frames per F8 multiplied by Q8 BPM */
_Static_assert(280u * 256u * 256u < AM_PERIOD,"one F8 at most per DMA half");
static unsigned am_trs_cmd, am_left; /* audio IRQ */
static volatile unsigned am_wire;
static unsigned am_rt_run, am_sent; /* timer IRQ */

static inline void am_trs_block(unsigned cmd, unsigned start, unsigned frames)
{
    unsigned rate=cmd & (AM_RUN-1u), run=cmd>>17;
    unsigned ticket=am_wire & ~1u;
    /* Preserve the free-running ON phase across Stop. Start aligns
       the next downbeat, including a Start while clock is already ON. */
    if(!rate) {
        am_left=0;
        ticket=0;
    } else {
        if(run && !(am_trs_cmd & AM_RUN)) am_left=0;
        unsigned advance=rate*frames;
        if(am_left<advance){
            /* Half-open [0, frames). Interpolate only within this block.
               24 MHz / 44100 = 544.218 ticks per frame. Round to the
               nearest frame for the UART only. Never round the phase. */
            unsigned offset=(am_left+(rate>>1))/rate;
            ticket=((start+offset*544u)&~3u)|2u;
            am_left+=AM_PERIOD;
        }
        am_left-=advance;
    }
    am_trs_cmd=cmd;
    am_wire=ticket|run;
}

static unsigned am_realtime(unsigned ticks)
{
    unsigned msg=am_wire, ticket=msg & ~1u, run=msg&1u;
    if(!ticket) am_sent=0;
    if(run!=am_rt_run){
        am_rt_run=run;
        if(run)am_sent=0;
        return run ? 0xFAu : 0xFCu;
    }
    if(ticket && ticket!=am_sent){
        unsigned late=ticks-(ticket & ~3u); /* wraps with TIMER4 */
        if(late<0x80000000u){
            am_sent=ticket;
            if(late<144000u)return 0xF8u; /* skip stale, never burst */
        }
    }
    return 0;
}
