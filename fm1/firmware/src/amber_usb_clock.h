/* SPDX-License-Identifier: GPL-3.0-only
 * F23: count rendered frames, not timer interrupts. The sequencer uses
 * nominal 44100 Hz, even if the physical codec and TIMER5 drift apart.
 * No writes to the synth or MIDI note queue. USB only consumes pulses. */
#pragma once
static volatile unsigned am_send_clock, am_usb_pending;
static unsigned am_usb_left, am_usb_inhibit, am_usb_rx;
#define AM_USB_PERIOD (44100u * 5u * 128u) /* samples per F8 times BPM Q8 */
_Static_assert(280u * 256u * 256u < AM_USB_PERIOD, "max one pulse per DMA half");

/* Called once per audio block. Half-open [start,end): an exact edge at
 * end belongs to the next block. Carry the fraction on tempo changes.
 * A zero rate discards the old phase, so the next attack starts at F8.
 * USB MIDI is not polled during the FM-1 render. The next half replaces
 * a stale, unconsumed ticket instead of flushing a backlog after a stall. */
static inline void am_clock_block(unsigned rate, unsigned frames){
    if(!rate){
        am_usb_left=0;
        am_usb_pending=0;
        return;
    }
    unsigned step=rate*frames;
    unsigned due=step>am_usb_left;
    am_usb_left+=due ? AM_USB_PERIOD : 0u;
    am_usb_left-=step;
    am_usb_pending=due;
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
    return am_usb_pending;
}
