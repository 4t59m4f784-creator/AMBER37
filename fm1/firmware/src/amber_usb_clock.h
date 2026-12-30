/* SPDX-License-Identifier: GPL-3.0-only
 * F23: count rendered frames, not timer interrupts. The sequencer uses
 * nominal 44100 Hz, even if the physical codec and TIMER5 drift apart.
 * No writes to the synth or MIDI note queue. USB only consumes pulses. */
#pragma once
static volatile unsigned am_send_clock, am_usb_pending;
static volatile unsigned am_usb_run;
static unsigned am_usb_sent;
static unsigned am_usb_left, am_usb_inhibit, am_usb_rx;
#define AM_USB_PERIOD (44100u * 5u * 128u) /* samples per F8 times BPM Q8 */
_Static_assert(280u * 256u * 256u < AM_USB_PERIOD, "max one pulse per DMA half");

/* Called once per audio block. Half-open [start,end): an exact edge at
 * end belongs to the next block. Carry the fraction on tempo changes.
 * A zero rate discards the old phase, so the next attack starts at F8.
 * Only Host OUT may preempt audio. The Device path replaces
 * a stale, unconsumed ticket instead of flushing a backlog after a stall. */
static inline void am_clock_block(unsigned rate, unsigned frames, unsigned stamp, unsigned host){
    am_usb_run=rate && am_send_clock==2;
    if(!rate){
        am_usb_left=0;
        am_usb_pending=0;
        return;
    }
    unsigned step=rate*frames;
    unsigned due=step>am_usb_left;
    unsigned mark=(due && host) ? ((stamp+((am_usb_left+(rate>>1))/rate)*544u)&~3u)|2u : due;
    am_usb_left+=due ? AM_USB_PERIOD : 0u;
    am_usb_left-=step;
    if(!host || due)am_usb_pending=mark;
}
static void am_clock_input(unsigned ticks){
    am_usb_rx=ticks;
    am_usb_inhibit=1;
    am_usb_pending=0;
}
static inline unsigned am_clock_ticket(unsigned ticks){
    if(am_usb_inhibit){
        if(ticks-am_usb_rx<=12000000u){am_usb_pending=0;return 0;}
        am_usb_inhibit=0;
    }
    unsigned mark=am_usb_pending;
    if(mark>1u){
        unsigned age=ticks-(mark&~3u);
        if(age>=0x80000000u)return 0;
        if(age>=144000u){am_usb_pending=0;return 0;}
    }
    return mark;
}
/* Called on a free endpoint only. Never consume a pending Start until the
 * host accepts a packet. One realtime word per event, before note traffic. */
static unsigned am_usb_bytes(unsigned char *p,unsigned ticks){
    unsigned pulse=am_clock_ticket(ticks);
    unsigned play=am_usb_run && !am_usb_inhibit && am_send_clock==2;
    unsigned n=0;
    if(am_usb_sent!=play){
        am_usb_sent=play;
        p[0]=15;p[1]=play?0xfa:0xfc;p[2]=p[3]=0;n=4;
    }
    if(pulse && am_send_clock){
        am_usb_pending=0;
        p[n]=15;p[n+1]=0xf8;p[n+2]=p[n+3]=0;n+=4;
    }
    return n;
}
