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
/* One sample-derived timestamp, two consumers. A busy USB host cannot
 * consume the TRS ticket or hold up the UART ISR. */
typedef struct { unsigned run, sent; } am_reader;
static am_reader am_uart, am_usb;
static volatile unsigned am_dest; /* 0 TRS, 1 USB, 2 BOTH */
#define am_rt_run am_uart.run
#define am_sent am_uart.sent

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

static __attribute__((noinline)) unsigned am_read_rt(am_reader *r,unsigned ticks,unsigned msg)
{
    unsigned ticket=msg & ~1u, run=msg&1u;
    if(!ticket) r->sent=0;
    if(run!=r->run){
        r->run=run;
        if(run)r->sent=0;
        return run ? 0xFAu : 0xFCu;
    }
    if(ticket && ticket!=r->sent){
        unsigned late=ticks-(ticket & ~3u); /* wraps with TIMER4 */
        if(late<0x80000000u){
            r->sent=ticket;
            if(late<144000u)return 0xF8u; /* skip stale, never burst */
        }
    }
    return 0;
}
static unsigned am_realtime(unsigned ticks){
    return am_read_rt(&am_uart,ticks,am_dest==1?0:am_wire);
}
static unsigned am_usb_rx_time,am_usb_hold;
static unsigned am_usb_bytes(unsigned char *packet,unsigned now){
    unsigned msg=am_dest?am_wire:0;
    if(am_usb_hold){
        if(now-am_usb_rx_time<=12000000u)msg=0;
        else am_usb_hold=0;
    }
    unsigned n=0;
    /* Start precedes the first pulse in the same transfer. */
    for(;;){
        unsigned b=am_read_rt(&am_usb,now,msg);
        if(!b)return n;
        packet[n]=15;packet[n+1]=b;packet[n+2]=packet[n+3]=0;n+=4;
        if(b!=0xfa)return n;
    }
}
