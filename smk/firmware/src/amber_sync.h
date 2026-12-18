/* SPDX-License-Identifier: GPL-3.0-only
 * MIDI clock follower. Main loop owns the interval window. Audio IRQ owns
 * the phase accumulator. No per-sample polling or changes to stored tempo. */
#ifndef AM_RX_STAMP
#define AM_RX_STAMP fm1_ticks()
#endif
static unsigned sync_window[16], sync_count, sync_armed_at;
static volatile unsigned sync_pending;
static volatile unsigned sync_serial, sync_last, sync_epoch;
static volatile float sync_period;

static void sync_receive(unsigned stamp)
{
    unsigned i=sync_count;
    if (i && (stamp-sync_window[(i-1)&15])>2000000u) i=0;
    if (!i) {
        sync_window[0]=stamp;
        sync_count=1;
        ext_clock=0;
        return;
    }
    /* 24 MHz timer, 24 clocks per quarter. Unsigned differences survive
       wrap. Retain even a batched pulse, so jitter never costs a step. */
    unsigned span=i<12 ? i : 12;
    float p=(float)(stamp-sync_window[(i-span)&15])/(float)span;
    if (i>=4) {
        float fast=.25f*(float)(stamp-sync_window[(i-4)&15]);
        if (fast>p*1.075f || fast<p*.925f) p=fast;
    }
    sync_window[i&15]=stamp;
    sync_count=i+1;
    /* Stable integer BPM for the screen and synced delays. Average before
       clamping to avoid a bias at either end of the 40..240 range. */
    static float display;
    if (i<=2 || p<display*.92f || p>display*1.08f) display=p;
    else display+=.06f*(p-display);
    if (p<250000.f) p=250000.f;
    if (p>1500000.f) p=1500000.f;
    /* Smooth the period, never the reciprocal of individual intervals. */
    if (i>1 && p>sync_period*.92f && p<sync_period*1.08f)
        p=sync_period+.24f*(p-sync_period);
    float rate=display<=250000.f ? 240.f : display>=1500000.f ? 40.f : 60000000.f/display;
    unsigned shown=ext_bpm;
    if (i==1 || rate>shown+.72f || rate<shown-.72f) shown=(unsigned)(rate+.5f);
    unsigned irq=fm1__lock();
    if (i==1) ++sync_epoch;
    sync_last=stamp;
    sync_period=p;
    sync_serial=i;
    ext_bpm=shown;
    ext_stamp=fm1_ms;
    ext_clock=1;
    fm1__unlock(irq);
}

static float sync_audio(unsigned now,unsigned frames)
{
    static unsigned epoch, last;
    static float phase, speed;
    if (!ext_clock) return (float)bpm;
    unsigned serial=sync_serial;
    if (last!=serial || epoch!=sync_epoch) {
        float p=sync_period;
        float target=(float)(serial&63)+(float)(now-sync_last)/p;
        if (epoch!=sync_epoch) phase=target;
        float error=target-phase;
        if (error>32.f) error-=64.f;
        if (error< -32.f) error+=64.f;
        /* Soft phase correction without a PPQ seek, even while changing
           tempo. Preserve the offset of the first key from the DAW grid. */
        float trim=.13f*error;
        if(trim>.16f) trim=.16f;
        if(trim<-.16f) trim=-.16f;
        speed=(60000000.f/p)*(1.f+trim);
        epoch=sync_epoch; last=serial;
    }
    phase+=speed*((.4f/FS)*(float)frames);
    if (phase>=64.f) phase-=64.f;
    return speed;
}
