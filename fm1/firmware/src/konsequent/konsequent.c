/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (KONSEQUENT 37) */
/* Tribute 37 single engine (see konsequent.h). One voice, two pitches (DUO): the oscillators, the sub, the noise, the
 * mixer and its feedback, the ladder and MULTIDRIVE run oversampled; the envelopes, the LFOs, glide, the arpeggiator
 * and the sequencer run once a sample at the output rate. */
#include "konsequent.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* R75. Put the two coefficient kernels and the AA oscillator in
 * existing executable SRAM. The startup code copies .c1_text and
 * protects its end even in single-core mode. All work stays on CPU0.
 * The driver in .ram_text, timing limits and memory map are unchanged.
 * A direct call cannot span XIP and SRAM on PI32v2. Use the same
 * indirect-call convention as the board HAL, with a typed pointer.
 * Inline all small helpers so no local branch returns to XIP. */
#if defined(BOARD_SMK37) && !BOARD_SMK37 && defined(KONSEQUENT_BOARD) && KONSEQUENT_BOARD && !defined(__APPLE__) && !defined(OBV_HOST)
#define AM75_SRAM __attribute__((section(".c1_text.voice75"),noinline,used))
#define AM75_INLINE __attribute__((always_inline))
#define AM75_CALL(fn) __extension__ ({ __typeof__(&fn) volatile entry = &fn; entry; })
static inline AM75_INLINE float ks_exp2(float x);
#else
#define AM75_SRAM
#define AM75_INLINE
#define AM75_CALL(fn) fn
#endif
#include "math_port.h"

#define PI_F 3.14159265f
#define MAXOS 8
#define NHELD 16
#define SMOOTH_FRAMES 16u
/* The manual path precedes EG, glide and LFO. Two finite box filters at
 * ~1 kHz, with linear reconstruction at audio rate. Integer sums do not
 * drift, and one edit never cancels the tail of the preceding edit. */
enum { FLOW_A=80, FLOW_B=50 };
static const int flow_id[4]={P_CUTOFF,P_RES,P_O1_WAVE,P_O2_WAVE};
typedef struct {
    uint16_t first[FLOW_A];
    unsigned second[FLOW_B], sum1,sum2,a,b,remaining;
    float end,inc;
} flow_t;

/* ------------------------------------------------------------------ helpers --- */
static inline AM75_INLINE float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline float tanh_f(float x)      /* a cheap tanh (to +-1 by |x| = 3) */
{
    x = clampf(x, -3.0f, 3.0f);
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
static inline AM75_INLINE float blep(float t, float dt)   /* PolyBLEP: the step's correction at phase t */
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
static inline AM75_INLINE float blamp(float t, float dt)  /* PolyBLAMP: the kink's correction (the triangle's corners) */
{
    if (t < dt) { t = t / dt - 1.0f; return -t * t * t / 3.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt + 1.0f; return t * t * t / 3.0f; }
    return 0.0f;
}
static inline float oscillator_base(float phase,float step,float wave)
{
    const float sawpos=1.0f/3.0f, square=2.0f/3.0f;
    float ramp=2.0f*phase-1.0f-blep(phase,step);
    float saw=ramp+.10f*(ramp*ramp-0.33333333f);
    if(wave==sawpos)return saw;
    if(wave<sawpos){
        float t=wave*3.0f;
        float q=0.5f+0.5f*t;
        float u=phase+1.0f-q;
        if(u>=1.0f)u-=1.0f;
        float f=phase>q ? 2.0f*q-phase:phase;
        float y=2.0f*(f-0.5f+(1.0f-q)*(1.0f-q))-t*blep(phase,step)
                +2.0f*step*(blamp(phase,step)-blamp(u,step));
        return y/q+t*(saw-ramp);
    }
    float t=clampf((wave-sawpos)*3.0f,0,1);
    float width=wave<square ? 1.0f-0.453f*clampf((t-0.12f)/0.88f,0,1)
                           : 0.547f-0.498f*(wave-square)*3.0f;
    float u=phase+width;
    if(u>=1.0f)u-=1.0f;
    float pulse=(u<width ? 1.0f:-1.0f)+blep(u,step)-blep(phase,step)-(2.0f*width-1.0f);
    float a=(0.36f+0.49f*t)*clampf((t-0.12f)*12.0f,0,1);
    return ((1.0f-t)*saw+a*pulse)*(1.0f+0.096f*clampf((t-0.10f)*6.0f,0,1)-0.055f*clampf(3.0f*(wave-square),0,1));
}
#include "band32.h"
/* Interpolate in phase and harmonic count. Two adjacent rows share
 * the same phase. All partials in both rows lie below Nyquist. */
typedef struct {float ramp, integral;} osc_basis;
static inline AM75_INLINE osc_basis band_sample(float ph,int j,float blend)
{
    float v=ph*256.f;
    unsigned i=(unsigned)v;
    float t=v-(float)i;
    i &= 255u;
    const int16_t (*a)[2]=&band32[j][i], (*b)[2]=&band32[j+1][i];
    float r0=a[0][0]+t*(a[1][0]-a[0][0]);
    float r1=b[0][0]+t*(b[1][0]-b[0][0]);
    float z0=a[0][1]+t*(a[1][1]-a[0][1]);
    float z1=b[0][1]+t*(b[1][1]-b[0][1]);
    return (osc_basis){(r0+blend*(r1-r0))*(1.f/30000.f),
                       (z0+blend*(z1-z0))*(1.f/180000.f)};
}
/* R35: cache the waveform geometry, never the pitch or phase.
 * Read only the component required by the second tap. */
typedef struct {float wave,t,width,amount,scale;int valid;float aa_step,aa_blend;int aa_row;float cross_weight;} shape35;
static inline AM75_INLINE float band_component(float ph,int j,float blend,int c)
{
    float v=ph*256.f;
    unsigned i=(unsigned)v;
    float t=v-(float)i;
    i &= 255u;
    const int16_t (*a)[2]=&band32[j][i], (*b)[2]=&band32[j+1][i];
    float r0=a[0][c]+t*(a[1][c]-a[0][c]);
    float r1=b[0][c]+t*(b[1][c]-b[0][c]);
    return (r0+blend*(r1-r0))*(c ? 1.f/180000.f : 1.f/30000.f);
}
/* R60. Prepare exact integer values and forward differences once.
 * Rows 14..23 cover every two-row interpolation in the AA crossover.
 * No per-note rebuild or approximation. Outside this range use band32. */
typedef struct {float r,dr,z,dz;} aa_cell;
#if defined(__APPLE__)
static aa_cell aa_fast[10][256];
#else
static aa_cell aa_fast[10][256] __attribute__((section(".pool"),aligned(32)));
#endif
static void aa_init(void)
{
    static int ready;
    if(ready)return;
    for(int j=14;j<=23;j++)for(int i=0;i<256;i++){
        const int16_t (*a)[2]=&band32[j][i];
        aa_fast[j-14][i]=(aa_cell){a[0][0],a[1][0]-a[0][0],a[0][1],a[1][1]-a[0][1]};
    }
    ready=1;
}
static AM75_SRAM osc_basis aa_pair(float ph,int j,float blend)
{
    if(j<14)return band_sample(ph,j,blend);
    float v=ph*256.f;
    unsigned i=(unsigned)v;
    float t=v-(float)i;
    const aa_cell *a=&aa_fast[j-14][i&255u],*b=&aa_fast[j-13][i&255u];
    float r0=a->r+t*a->dr,r1=b->r+t*b->dr;
    float z0=a->z+t*a->dz,z1=b->z+t*b->dz;
    return (osc_basis){(r0+blend*(r1-r0))*(1.f/30000.f),(z0+blend*(z1-z0))*(1.f/180000.f)};
}
static inline AM75_INLINE float aa_tap(float ph,int j,float blend,int c)
{
    if(j<14)return band_component(ph,j,blend,c);
    float v=ph*256.f;
    unsigned i=(unsigned)v;
    float t=v-(float)i;
    const aa_cell *a=&aa_fast[j-14][i&255u],*b=&aa_fast[j-13][i&255u];
    float r0=c?a->z+t*a->dz:a->r+t*a->dr;
    float r1=c?b->z+t*b->dz:b->r+t*b->dr;
    return (r0+blend*(r1-r0))*(c ? 1.f/180000.f : 1.f/30000.f);
}
static AM75_SRAM float osc35(float ph,float step,float wave,shape35 *z)
{
    /* FM-1 F10. Pure triangle below the table crossover. With tri=0
     * both saw terms have exactly zero weight. Retain both BLAMPs,
     * the original phase rounding and the full AA crossover above. */
    if(wave==0.f && step<=.021f) {
        float u=ph+1.f-.5f; if(u>=1.f)u-=1.f;
        float f=ph>.5f ? 1.f-ph : ph;
        float y=2.f*(f-.5f+.25f)+2.f*step*(blamp(ph,step)-blamp(u,step));
        return y/.5f;
    }
    /* Both sides of the AA crossover use the same exact increment.
     * A cached increment only qualifies inside the prepared row range.
     * Pulse geometries are reused only on a full waveform-key match. */
    if(step>.021f && step<.029f && step==z->aa_step && z->aa_row>=14){
        int row=z->aa_row;
        float blend=z->aa_blend;
        if(wave<1.f/3.f){
            float tri=wave*3.f,q=.5f+.5f*tri;
            float u=ph+1.f-q; if(u>=1.f)u-=1.f;
            float edge=blep(ph,step);
            float ramp=2.f*ph-1.f-edge;
            float saw_value=ramp+.10f*(ramp*ramp-.33333333f);
            float f=ph>q?2.f*q-ph:ph;
            float y=2.f*(f-.5f+(1.f-q)*(1.f-q))-tri*edge
                   +2.f*step*(blamp(ph,step)-blamp(u,step));
            float base=y/q+tri*(saw_value-ramp);
            osc_basis p=aa_pair(ph,row,blend);
            float val=(tri*p.ramp-2.f*(p.integral-aa_tap(u,row,blend,1)))/q+.4f*tri*p.integral;
            return base+z->cross_weight*(val-base);
        }
        int saw=wave==1.f/3.f;
        if(saw || (z->valid && wave==z->wave && z->amount==0.f)){
            float r=2.f*ph-1.f-blep(ph,step);
            float base=r+.10f*(r*r-.33333333f);
            osc_basis p=aa_pair(ph,row,blend);
            float val=p.ramp+.4f*p.integral;
            if(!saw){
                base=((1.f-z->t)*base+z->amount*0.f)*z->scale;
                val=((1.f-z->t)*val+z->amount*0.f)*z->scale;
            }
            return base+z->cross_weight*(val-base);
        }
    }
    /* R52. The same geometry serves both sides of the AA crossover.
     * The INIT saw needs neither the pulse tap nor its geometry. */
    const int saw=wave==1.f/3.f;
    if(!saw && wave>=1.f/3.f){
        if(!z->valid || z->wave!=wave){
            z->wave=wave;z->valid=1;
            float t=z->t=clampf((wave-1.f/3.f)*3.f,0.f,1.f);
            z->width=wave<2.f/3.f ? 1.f-.453f*clampf((t-.12f)/.88f,0.f,1.f)
                              : .547f-.498f*(wave-2.f/3.f)*3.f;
            z->amount=(.36f+.49f*t)*clampf((t-.12f)*12.f,0.f,1.f);
            z->scale=1.f+.096f*clampf((t-.10f)*6.f,0.f,1.f)-.055f*clampf(3.f*(wave-2.f/3.f),0.f,1.f);
        }
    }
    /* R60. Triangle and pulse each use the same shifted phase on
     * both sides of the crossover. Keep the order of float operations. */
    float base=0.f,tri=0.f,q=0.f,u=0.f;
    if(wave<1.f/3.f){
        tri=wave*3.f;
        q=.5f+.5f*tri;
        u=ph+1.f-q; if(u>=1.f)u-=1.f;
    }else if(!saw && z->amount!=0.f){
        u=ph+z->width; if(u>=1.f)u-=1.f;
    }
    if(step<.029f){
        if(wave<1.f/3.f){
            float edge=blep(ph,step);
            float ramp=2.f*ph-1.f-edge;
            float saw_value=ramp+.10f*(ramp*ramp-.33333333f);
            float f=ph>q ? 2.f*q-ph : ph;
            float y=2.f*(f-.5f+(1.f-q)*(1.f-q))-tri*edge
                   +2.f*step*(blamp(ph,step)-blamp(u,step));
            base=y/q+tri*(saw_value-ramp);
        }
        else {
            float edge=blep(ph,step);
            float r=2.f*ph-1.f-edge;
            base=r+.10f*(r*r-0.33333333f);
            if(!saw){
                float pulse=0.f;
                if(z->amount!=0.f){
                    pulse=(u<z->width ? 1.f:-1.f)+blep(u,step)-edge-(2.f*z->width-1.f);
                }
                base=((1.f-z->t)*base+z->amount*pulse)*z->scale;
            }
        }
        if(step<=.021f)return base;
    }
    /* The table pair and weight depend only on exact phase increment. */
    if (z->aa_step!=step) {
        float h=clampf(.49f/step-2.f,0.f,22.f);
        z->aa_row=(int)h;
        z->aa_blend=h-z->aa_row;
        if(step<.029f){
            float t=(step-.021f)*125.f;
            z->cross_weight=t*t*(3.f-2.f*t);
        }
        z->aa_step=step;
    }
    int j=z->aa_row;
    float blend=z->aa_blend;
    osc_basis p=aa_pair(ph,j,blend);
    float val;
    if(saw)val=p.ramp+.4f*p.integral;
    else if(wave<1.f/3.f){
        val=(tri*p.ramp-2.f*(p.integral-aa_tap(u,j,blend,1)))/q+.4f*tri*p.integral;
    }else{
        float pulse=0.f;
        if(z->amount!=0.f){
            pulse=p.ramp-aa_tap(u,j,blend,0);
        }
        val=((1.f-z->t)*(p.ramp+.4f*p.integral)+z->amount*pulse)*z->scale;
    }
    if(step<.029f){
        val=base+z->cross_weight*(val-base);
    }
    return val;
}
static inline uint32_t rnd(uint32_t *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return *s; }
static inline float rndf(uint32_t *s) { return (float)(rnd(s) >> 8) * (2.0f / 16777216.0f) - 1.0f; }   /* -1..1 */

static inline float ktime(float v) { return 0.001f * ks_exp2(13.28771237954945f * v); }          /* 1 ms .. 10 s */
static inline float bip(float v) { return (v - 0.5f) * 2.0f; }                    /* -1..1 */
static inline float curve2(float e) { return e * __builtin_fabsf(e); }                       /* fine near the middle */

/* the clock divisions in quarter notes */
static const float DIVQ[NDV] = { 16, 8, 4, 3, 8.0f / 3.0f, 1.5f, 1, 2.0f / 3.0f, 0.75f, 0.5f, 1.0f / 3.0f,
                                 0.375f, 0.25f, 1.0f / 6.0f, 0.125f, 1.0f / 12.0f };

/* the half-band decimators (polyphase IIR, Laurent de Soras' design), 2 to 1: 2x, 4x and 8x to the stage below */
static const float HB_2[10] = { 0.035572986325f, 0.132792135946f, 0.268223042129f, 0.415490782908f, 0.554392021337f,
                                0.674172987728f, 0.772192382352f, 0.850958174092f, 0.915586680728f, 0.972370292771f };
static const float HB_4[5] = { 0.043751628948f, 0.165966743828f, 0.346406252508f, 0.569034401011f, 0.837719989175f };
static const float HB_8[5] = { 0.034100817257f, 0.133628508836f, 0.293150164894f, 0.512380466010f, 0.808321839639f };
static const float *const HB_C[3] = { HB_2, HB_4, HB_8 };
static const int HB_N[3] = { 10, 5, 5 };
typedef struct { float x[10], y[10]; } hb_t;
static inline float hb_down(hb_t *h, const float *c, int nc, float in0, float in1)
{
    float a = in1, b = in0;
    int i = 0;
    for (; i + 1 < nc; i += 2) {
        float t = (a - h->y[i]) * c[i] + h->x[i]; h->x[i] = a; h->y[i] = t; a = t;
        t = (b - h->y[i + 1]) * c[i + 1] + h->x[i + 1]; h->x[i + 1] = b; h->y[i + 1] = t; b = t;
    }
    if (i < nc) { float t = (a - h->y[i]) * c[i] + h->x[i]; h->x[i] = a; h->y[i] = t; a = t; }
    return 0.5f * (a + b);
}

/* ---------------------------------------------------------------- the parts --- */
enum { ST_IDLE, ST_DELAY, ST_ATTACK, ST_HOLD, ST_DECAY, ST_SUSTAIN, ST_RELEASE };
typedef struct { float input, result; } cached_coefficient_t;
typedef struct {
    int stage;
    float lvl, t, start;
    cached_coefficient_t time, curve, tracking;
    int rate_stage;
    float rate_scale, rate;
} env_t;

static inline AM75_INLINE float cached_exp2(cached_coefficient_t *c, float input)
{
    if (input != c->input || c->result == 0.0f) {
        c->input = input;
        c->result = ks_exp2(input);
    }
    return c->result;
}

static inline float cached_time(cached_coefficient_t *c, float input)
{
    return 0.001f * cached_exp2(c, 13.28771237954945f * input);
}

static inline float cached_power(cached_coefficient_t *c, float input, float exponent)
{
    if (input != c->input) {
        c->input = input;
        c->result = ks_pow(input, exponent);
    }
    return c->result;
}
/* R40. Direct sub gain before the existing 0.90 trim. Interpolate in
 * linear amplitude, including audio-rate modulation. No change to phase,
 * BLEP, other sources or the shared nonlinear mixer. */
static inline float sub_gain(float value)
{
    static const float gain[9] = {0.f,.11711292f,.25597607f,.41624047f,
        .57679094f,.76252347f,.94848425f,1.15740798f,1.34831686f};
    float cc=clampf(value,0.f,1.f)*127.f;
    int j=(int)(cc*.0625f);
    float t=(cc-16.f*j)*(j==7 ? 1.f/15.f : .0625f);
    return gain[j]+t*(gain[j+1]-gain[j]);
}

/* R21: OSC1 only. Unity and the upper half stay on the R20 curve.
 * Cache by original input, including under audio-rate modulation. */
static inline float osc1_gain(cached_coefficient_t *c, float input)
{
    if (input != c->input) {
        c->input = input;
        if (input < 1.f) {
            float d = 1.f - input;
            input *= 1.f + .55f*d*d;
        }
        c->result = ks_pow(input, 1.5f);
    }
    return c->result;
}
typedef struct {
    float ph, sh, val, base_hz;
    uint32_t reset_count;
    int wrapped;
} lfo_t;

struct ks {
    int economy;
    shape35 shape[2];
    /* Exact post-bend, post-drift pitches and both additive Hz offsets. */
    float pitch_note[2], pitch_step[2], osc2_ratio, beat_base, beat_mod;
    float sr, osr, dt, odt, edge, couple;
    int os, quality, offline;
    float p[KS_NPARAM], ps[KS_NPARAM];   /* the parameters, and the knobs smoothed */
    float smooth;
    flow_t flow[4];
    unsigned moving, next_tick, tick_size;
    float tick_inv;
    uint8_t smoothing[KS_NPARAM], smoothing_count, smooth_phase;
    /* the keys */
    int held[NHELD], nheld;              /* in the order played */
    float hvel[NHELD];
    int sus, sustained[128];
    uint8_t arp_vel[128];
    int latched[NHELD], nlatched;        /* the arpeggiator's notes */
    int latch_fresh;                     /* LATCH: the next key starts a new chord */
    /* the voice */
    int gate, n1, n2;                    /* the gate; the notes OSC 1 and OSC 2 play */
    float vel, vels, velk;               /* event target, smoothed velocity, coefficient */
    float t1, t2, c1, c2, r1, r2;        /* glide: targets, current pitches, LCT's rates */
    int legato;                          /* the note now came while another was held */
    float bendv, bend_target, bend_stage, bend_k, mw, at;
    float ph1, ph2, phs, sub_sign;       /* the oscillators */
    float pk[7];                         /* pink noise */
    float white;
    uint32_t seed;
    float y[4], ty[4], fbz;              /* the ladder */
    float mixfb, fblp, dcx, dcy, shade1, shade2;
    float hi[4], prev1, prev2, blend;
    int lp_slope;
    float track_rq, track_lift, track_drop;
    float taper_rq, taper_cut, taper_weight, taper_depth;
    float lp_oct, lp_res, lp_track, lp_key, lp_g, lp_kres, lp_lift, lp_shade, lp_delay;
    float limit_total, limit_mix_gain; int limit_mix_valid;
    float limit_mix, limit_oct, limit_res, limit_in, limit_out;
    float limit_a, limit_b, limit_loss;
    struct {
        float rq, pole, loop, input, stable, trim, roll, focus;
        float hot, low, high, onset, gain, correction;
        int valid;
    } resonance;
    float last_raw, last_rq;
    float hi_oct, hi_res, hi_pole, hi_loop, hi_input, hi_output;
    hb_t hb[3];
    env_t fe, ae;
    lfo_t lfo[2];
    cached_coefficient_t mix_gain[5];
    float previous_drive, drive_gain, drive_even, drive_high, drive_knee, drive_back;
    cached_coefficient_t lfo_rate[2], lfo_tracking[2], cutoff, filter_coeff, glide_time, glide_curve;
    float pgm_rand;
    /* the clock */
    float host_bpm;
    /* Free-running position = ppq + clock_pending * clock_inc.
       Only advance the double at an event or a tempo change. */
    double clock_inc;
    unsigned clock_pending, clock_quiet;
    float clock_speed;
    double host_ppq, ppq;                /* where the clock is, in quarter notes */
    int host_playing, midi_paused;
    double eg_last[2];
    int lfo_sync_last[2];
    /* the arpeggiator / sequencer */
    long arp_step;
    int arp_idx, arp_dir, arp_note, arp_note2, arp_gate_on;
    double arp_off_at, arp_window_start, arp_window_end;
    float arp_window_div, arp_window_swing;
    int arp_first;
    ks_step_t seq[KS_SEQ_MAX];
    int seq_len, seq_pos, seq_base, seq_origin;
    unsigned seq_armed, seq_attack, seq_velocity;
    uint8_t seq_muted[KS_SEQ_MAX];
    float out_gain;
    /* the analog parts */
    float drift[2][2];                   /* each oscillator's slow wander (two smoothing stages) */
    float o1lp, o2lp, mxhp;              /* the oscillators' edges, the mixer's coupling */
    /* R74. Q32.32 sample intervals. Phase is never rounded to a frame. */
    struct {
        uint64_t length[2], release[2], left;
        unsigned due, closing, age, dirty;
        float gate, div, swing, speed, rate;
        double samples;
    } fixed;
    float drift_scale;
};

/* ------------------------------------------------------------------ parameters --- */
static void set_os(ks_t *k)
{
    /* Board is locked to Q_ECO. The upper ladder still runs twice.
       Offline and alternate quality builds keep the general resampler. */
#if AMBER_FIXED_1X
    int os = 1;
#else
    int q = (int)k->p[P_QUALITY];
    int os = q == Q_ECO ? 1 : q == Q_HIGH ? 2 : q == Q_ULTRA ? 4 : q == Q_MAX ? 8 : (k->offline ? 8 : 4);
#endif
    if (os != k->os) {
        k->os = os;
        k->osr = k->sr * (float)os;
        k->odt = 1.0f / k->osr;
        k->pitch_step[0]=k->pitch_step[1]=0.f;
        k->lp_g=0.f;
        k->edge = 1.0f - ks_exp2(-1.4426950408889634f * (2.0f * PI_F * 15000.0f * k->odt));
        k->couple = 1.0f - ks_exp2(-1.4426950408889634f * (2.0f * PI_F * 9.0f * k->odt));
        memset(k->hb, 0, sizeof k->hb);
    }
}

static inline int flow_index(int p)
{
    return p==P_CUTOFF?0:p==P_RES?1:p==P_O1_WAVE?2:p==P_O2_WAVE?3:-1;
}
static inline unsigned flow_q(float v){return (unsigned)(v*65535.f+.5f);}
static void flow_start(ks_t*k,int j)
{
    flow_t*f=k->flow+j;
    if(!(k->moving & (1u<<j))) {
        unsigned q=flow_q(k->ps[flow_id[j]]);
        f->sum1=q*FLOW_A;f->sum2=f->sum1*FLOW_B;
        for(int i=0;i<FLOW_A;i++)f->first[i]=(uint16_t)q;
        for(int i=0;i<FLOW_B;i++)f->second[i]=f->sum1;
        f->a=f->b=0;f->end=k->ps[flow_id[j]];f->inc=0.f;
        if(!k->moving) k->next_tick=0;
        k->moving|=1u<<j;
    }
    f->remaining=FLOW_A+FLOW_B;
}
static void flow_tick(ks_t*k)
{
    for(int j=0;j<4;j++)if(k->moving & (1u<<j)){
        flow_t*f=k->flow+j;
        int p=flow_id[j];
        if(!f->remaining){
            k->ps[p]=k->p[p];k->moving &= ~(1u<<j);continue;
        }
        unsigned q=flow_q(k->p[p]);
        f->sum1=f->sum1-f->first[f->a]+q;
        f->first[f->a]=(uint16_t)q;
        if(++f->a==FLOW_A)f->a=0;
        f->sum2=f->sum2-f->second[f->b]+f->sum1;
        f->second[f->b]=f->sum1;
        if(++f->b==FLOW_B)f->b=0;
        float from=f->end;
        f->end=--f->remaining ? (float)f->sum2*(1.f/(65535.f*FLOW_A*FLOW_B)) : k->p[p];
        f->inc=(f->end-from)*k->tick_inv;
    }
    k->next_tick=k->tick_size;
}
static void arp_release(ks_t *k)
{
    k->nlatched=k->latch_fresh=k->arp_gate_on=k->arp_first=0;
    k->arp_note=k->arp_note2=k->seq_pos=-1;
    k->arp_step=-1; k->fixed.due=0;
    k->gate=0;
}
void ks_param(ks_t *k, int p, float v)
{
    if (p < 0 || p >= KS_NPARAM) return;
    v = clampf(v, 0.0f, ks_param_max(p));
    if (k->p[p] == v && p != EF(E_LATCH) && p != EA(E_LATCH)) return;
    if(p==P_AR_SYNC || p==P_AR_ON || p==P_AR_PATTERN) k->midi_paused=0;
    if(p==P_AR_GATE || p==P_AR_DIV || p==P_AR_SWING || p==P_AR_SYNC ||
       p==P_AR_PATTERN || p==P_AR_ON)k->clock_quiet=k->fixed.due=0;
    if (p==P_AR_PATTERN) k->seq_armed=(int)v==AP_REC;
    if (p==P_AR_ON || (p==P_AR_PATTERN && k->p[P_AR_ON]>.5f)) arp_release(k);
    if (p==P_AR_LATCH && v<.5f && k->p[P_AR_ON]>.5f) {
        if (!k->nheld) arp_release(k);
        else {
            k->nlatched=k->nheld;
            memcpy(k->latched,k->held,sizeof(int)*(size_t)k->nheld);
            k->seq_base=k->held[k->nheld-1];
            k->latch_fresh=0;
        }
    }
    k->p[p] = v;
    int jflow=flow_index(p);
    if (jflow>=0) {
        flow_start(k,jflow);
    } else if (KS_PARAMS[p].kind == PK_KNOB || KS_PARAMS[p].kind == PK_BIPOLAR) {
        unsigned i = 0;
        for (; i < k->smoothing_count; i++) if (k->smoothing[i] == p) break;
        if (i == k->smoothing_count) k->smoothing[k->smoothing_count++] = (uint8_t)p;
    }
    if (KS_PARAMS[p].kind == PK_CHOICE || KS_PARAMS[p].kind == PK_SWITCH) k->ps[p] = v;
    if (p == P_QUALITY) set_os(k);
    if (p == EF(E_LATCH) && v > 0.5f && k->fe.stage == ST_IDLE) { k->fe.stage = ST_ATTACK; k->fe.start = k->fe.lvl; k->fe.t = 0; }
    if (p == EA(E_LATCH) && v > 0.5f && k->ae.stage == ST_IDLE) { k->ae.stage = ST_ATTACK; k->ae.start = k->ae.lvl; k->ae.t = 0; }
}
/* The board has already faded to zero when it installs a full preset. */
void ks_load_preset(ks_t *k, const float *params)
{
    ks_all_off(k);
    for (int p = 0; p < P_RV_ON; p++)
        if (p != P_QUALITY) ks_param(k, p, params[p]);
    memcpy(k->ps, k->p, sizeof k->ps);
    k->smoothing_count = k->smooth_phase = 0;
    k->moving=k->next_tick=0;
}

float ks_get(const ks_t *k, int p) { return p >= 0 && p < KS_NPARAM ? k->p[p] : 0.0f; }

/* R83. Keep both random streams and phase histories running at zero.
 * Only the pitch contribution changes. 100 uses the original multiplier. */
void ks_drift(ks_t *k, unsigned percent)
{
    k->drift_scale=percent>=100u ? 0.02f : (float)percent*0.0002f;
}

void ks_defaults(ks_t *k)
{
    ks_drift(k,100);
    k->smoothing_count = k->smooth_phase = 0;
    k->moving=k->next_tick=0;
    for (int i = 0; i < KS_NPARAM; i++) { k->p[i] = KS_PARAMS[i].def; k->ps[i] = k->p[i]; }
    set_os(k);
}

/* One instrument instance. Called at boot and when recovering, never allocates. */
ks_t *ks_reset(float sr)
{
    static ks_t instance;
    aa_init();
    ks_t *k = &instance;
    memset(k, 0, sizeof *k);
    k->seed = 0x2545F491u;
    k->sub_sign = 1.0f;
    k->arp_note = k->arp_note2 = -1;
    k->seq_pos = -1;
    k->seq_origin = k->seq_base = 60;
    k->n1 = k->n2 = 48;
    k->c1 = k->c2 = k->t1 = k->t2 = 48.0f;
    k->ph2 = 0.37f;                      /* (the two oscillators free-running, not starting in step) */
    k->host_bpm = 0;
    k->vel = k->vels = 1.0f;
    ks_set_rate(k, sr);
    ks_defaults(k);
    return k;
}

void ks_set_rate(ks_t *k, float sr)
{
    k->sr = sr > 1000.0f ? sr : 44100.0f;
    k->dt = 1.0f / k->sr;
    k->clock_speed=0.f;
    k->clock_pending=k->clock_quiet=k->fixed.due=0;
    k->tick_size=(unsigned)(k->sr*.001f+.5f);
    k->tick_inv=1.f/(float)k->tick_size;
    k->os = 0;
    set_os(k);
    /* Upstream v0.6.3 velocity slew, using the port's exp2 at rate setup. */
    k->bend_k = 1.0f - ks_exp2(-1.4426950408889634f / (0.0033f * k->sr));
    k->velk = 1.0f - ks_exp2(-1.4426950408889634f / (0.003f * k->sr));
    k->smooth = 1.0f - ks_exp2(-1.4426950408889634f * ((float)SMOOTH_FRAMES / (0.004f * k->sr)));
    ks_all_off(k);
}

/* ---------------------------------------------------------------------- the keys --- */
static int arp_active(const ks_t *k) { return k->p[P_AR_ON] > 0.5f && (int)k->p[P_AR_PATTERN] != AP_REC; }

static void env_trigger(ks_t *k, env_t *e, int which)
{
    const float *E = &k->p[which ? P_AEG : P_FEG];
    int reset = E[E_RESET] > 0.5f;
    e->start = reset ? 0.0f : e->lvl;
    if (reset) e->lvl = 0.0f;
    e->t = 0;
    int delay = E[E_DELAY] > 0.001f && (!which || E[E_LOOP] > 0.5f);   /* (the amp EG's delay: only when it loops) */
    e->stage = delay ? ST_DELAY : ST_ATTACK;
}

/* the notes the oscillators play, from the keys held (or the arpeggiator's note) */
static void assign(ks_t *k, int retrig, float vel)
{
    int notes[NHELD], n = 0;
    if (arp_active(k)) { if (k->arp_note >= 0) notes[n++] = k->arp_note; if (k->arp_note >= 0 && k->arp_note2 >= 0) notes[n++] = k->arp_note2; }
    else for (int i = 0; i < k->nheld; i++) notes[n++] = k->held[i];
    if (n == 0) {                        /* no key: the gate closes, the pitches stay */
        if (k->gate) { k->gate = 0; }
        return;
    }
    int pri = (int)k->p[P_PRIORITY];
    int lo = notes[0], hi = notes[0], last = notes[n - 1];
    for (int i = 1; i < n; i++) { if (notes[i] < lo) lo = notes[i]; if (notes[i] > hi) hi = notes[i]; }
    int main = pri == PRI_LOW ? lo : pri == PRI_HIGH ? hi : last;
    int n1 = main, n2 = main;
    if (k->p[P_DUO] > 0.5f) {
        int kc = (int)k->p[P_KBCTRL];
        /* Bench: 01/05 keeps outer keys when a third key enters.
           Keep main for drone mode. ARP supplies at most two notes. */
        int a = lo, b = hi;
        if (kc == KC_HI) { n1 = a; n2 = b; }
        else if (kc == KC_LO) { n1 = b; n2 = a; }
        else { n1 = main; n2 = -1; }     /* OFF: OSC 2 drones */
    }
    /* Tribute 37 mono: the winning key owns its velocity, including on release. */
    if (!arp_active(k) && k->p[P_DUO] <= 0.5f) {
        for (int j = k->nheld - 1; j >= 0; --j)
            if (k->held[j] == main) { vel = k->hvel[j]; break; }
        if (!retrig) k->vel = vel;
    }
    int was = k->gate;
    k->legato = was;
    k->n1 = n1;
    if (n2 >= 0) k->n2 = n2;
    k->t1 = (float)n1;
    if (n2 >= 0) k->t2 = (float)n2;
    int glide = k->p[P_GL_ON] > 0.5f && !(k->p[P_GL_LEGATO] > 0.5f && !was);
    int go = (int)k->p[P_GL_OSC];
    if (!glide || go == GO_OSC2) k->c1 = k->t1;
    if (!glide || go == GO_OSC1) k->c2 = k->t2;
    {   /* LCT: the rate that gets there in the glide time */
        float t = ktime(k->p[P_GL_TIME]);
        k->r1 = __builtin_fabsf(k->t1 - k->c1) / t;
        k->r2 = __builtin_fabsf(k->t2 - k->c2) / t;
    }
    k->gate = 1;
    if (retrig) {
        k->vel = vel;
        k->pgm_rand = rndf(&k->seed);
        if (k->p[P_KBRESET] > 0.5f) { k->ph1 = k->ph2 = k->phs = 0; k->sub_sign = 1.0f; }
        for (int m = 0; m < 2; m++) {
            if (k->p[(m ? P_MOD2 : P_MOD1) + M_KBRESET] > 0.5f) {
                k->lfo[m].ph = 0;
                k->lfo[m].sh = rndf(&k->seed);
                k->lfo[m].reset_count++;
            }
        }
        if (!was || k->p[EF(E_MULTI)] > 0.5f) env_trigger(k, &k->fe, 0);
        if (!was || k->p[EA(E_MULTI)] > 0.5f) env_trigger(k, &k->ae, 1);
    }
}

static void held_remove(ks_t *k, int note)
{
    for (int i = 0; i < k->nheld; i++)
        if (k->held[i] == note) {
            memmove(&k->held[i], &k->held[i + 1], sizeof(int) * (size_t)(k->nheld - i - 1));
            memmove(&k->hvel[i], &k->hvel[i + 1], sizeof(float) * (size_t)(k->nheld - i - 1));
            k->nheld--;
            return;
        }
}

/* REC is non-destructive until the first note or REST. */
void ks_seq_arm(ks_t *k) { k->seq_armed = 1; }
unsigned ks_seq_attack(const ks_t *k) { return k->seq_attack; }
unsigned ks_seq_velocity(const ks_t *k) { return k->seq_velocity; }
int ks_seq_link(ks_t *k)
{
    k->clock_quiet=k->fixed.due=0;
    if (k->seq_armed || !k->seq_len) return -1;
    ks_step_t *s=&k->seq[k->seq_len-1];
    if (s->kind==ST_REST) return -1;
    s->link=!s->link;
    return s->link;
}
static int seq_root(const ks_t *k)
{
    for (int i=0;i<k->seq_len;i++)
        if (k->seq[i].kind==ST_NOTE && k->seq[i].note>=0) return k->seq[i].note;
    return 60;
}
static void seq_record(ks_t *k, int note, float vel)
{
    if (k->seq_armed) ks_seq_clear(k);
    ks_step_t *prev=k->seq_len ? &k->seq[k->seq_len-1] : NULL;
    int duo=k->p[P_DUO]>.5f;
    if (prev && prev->kind==ST_NOTE && k->nheld>1) {
        for (int j=0;j<k->nheld-1;j++) {
            if (k->held[j]!=prev->note || k->sustained[prev->note]) continue;
            /* The second DUO pitch also fits on step 64. First key owns velocity. */
            if (duo && prev->note2<0) { prev->note2=(int8_t)note; return; }
            if (!duo && k->seq_len<KS_SEQ_MAX) prev->link=1;
            break;
        }
    }
    if (k->seq_len>=KS_SEQ_MAX) return;
    uint8_t v=(uint8_t)clampf(vel*127.f+.5f,1.f,127.f);
    k->seq[k->seq_len]=(ks_step_t){(int8_t)note,-1,ST_NOTE,v,0};
    k->seq_muted[k->seq_len++]=0;
}

void ks_note_on(ks_t *k, int note, float vel)
{
    note += ((int)k->p[P_KB_OCT] - 2) * 12;
    if (note < 0 || note > 127) return;
    k->sustained[note] = 0;
    held_remove(k, note);
    if (k->nheld >= NHELD) { memmove(&k->held[0], &k->held[1], sizeof(int) * (NHELD - 1)); memmove(&k->hvel[0], &k->hvel[1], sizeof(float) * (NHELD - 1)); k->nheld--; }
    k->held[k->nheld] = note; k->hvel[k->nheld] = vel; k->nheld++;
    int pat = (int)k->p[P_AR_PATTERN];
    if (pat == AP_REC) seq_record(k, note, vel);
    if (arp_active(k)) {
        if (k->latch_fresh || (k->p[P_AR_LATCH] < 0.5f && k->nheld == 1)) { k->nlatched = 0; k->latch_fresh = 0; }
        int dup = 0;
        for (int i = 0; i < k->nlatched; i++) if (k->latched[i] == note) dup = 1;
        if (!dup && k->nlatched < NHELD) k->latched[k->nlatched++] = note;
        k->arp_vel[note]=(uint8_t)clampf(vel*127.f+.5f,1.f,127.f);
        if (!k->arp_first && k->arp_note < 0) {   /* the first key starts the pattern now */
            k->arp_first = 1;
            if (!(k->p[P_AR_SYNC] > 0.5f && k->host_playing)) { k->ppq = 0; k->arp_step = -1; k->clock_pending=k->clock_quiet=k->fixed.due=0; }
            k->arp_idx = -1; k->arp_dir = 1;
            if (pat == AP_SEQ) {
                k->seq_origin = seq_root(k);
                k->seq_pos = -1;
            }
        }
        if (pat == AP_SEQ) k->seq_base = note;
        return;
    }
    assign(k, 1, vel);
}

void ks_note_off(ks_t *k, int note)
{
    note += ((int)k->p[P_KB_OCT] - 2) * 12;
    if (note < 0 || note > 127) return;
    if (k->sus) { k->sustained[note] = 1; return; }
    held_remove(k, note);
    if (arp_active(k)) {
        if (k->nheld == 0) {
            if (k->p[P_AR_LATCH] > 0.5f) k->latch_fresh = 1;
            else arp_release(k);
        } else if (k->p[P_AR_LATCH] < 0.5f) {
            if ((int)k->p[P_AR_PATTERN]==AP_SEQ) k->seq_base=k->held[k->nheld-1];
            for (int i = 0; i < k->nlatched; i++)
                if (k->latched[i] == note) { memmove(&k->latched[i], &k->latched[i + 1], sizeof(int) * (size_t)(k->nlatched - i - 1)); k->nlatched--; break; }
        }
        return;
    }
    if (k->nheld > 0) {
        int keep = k->n1, keep2 = k->n2;
        assign(k, 0, k->vel);            /* back to the key still held, no new attack (as a monosynth) */
        if ((keep != k->n1 || keep2 != k->n2) && (k->p[EF(E_MULTI)] > 0.5f)) env_trigger(k, &k->fe, 0);
        if ((keep != k->n1 || keep2 != k->n2) && (k->p[EA(E_MULTI)] > 0.5f)) env_trigger(k, &k->ae, 1);
    } else k->gate = 0;
}

void ks_sustain(ks_t *k, int on)
{
    k->sus = on;
    if (!on)
        for (int n = 0; n < 128; n++)
            if (k->sustained[n]) { k->sustained[n] = 0; ks_note_off(k, n - ((int)k->p[P_KB_OCT] - 2) * 12); }
}
void ks_bend(ks_t *k, float v) { k->bend_target = clampf(v, -1, 1); }
void ks_modwheel(ks_t *k, float v) { k->mw = clampf(v, 0, 1); }
void ks_pressure(ks_t *k, float v) { k->at = clampf(v, 0, 1); }
void ks_transport(ks_t *k, float bpm, double ppq, int playing)
{
    k->host_bpm = bpm;
    k->host_ppq = ppq;
    k->host_playing = playing;
}
void ks_offline(ks_t *k, int on) { if (k->offline != on) { k->offline = on; set_os(k); } }

void ks_all_off(ks_t *k)
{
    k->midi_paused=0;
    k->latch_fresh=0; k->nheld = 0; k->nlatched = 0; k->gate = 0; k->arp_note = -1; k->arp_first = 0; k->arp_gate_on = 0;
    memset(k->sustained, 0, sizeof k->sustained);
    k->fe.stage = k->ae.stage = ST_IDLE; k->fe.lvl = k->ae.lvl = 0;
    memset(k->y, 0, sizeof k->y); memset(k->ty, 0, sizeof k->ty);
    for(int j=0;j<4;j++) k->hi[j]=0;
    k->prev1=k->prev2=k->blend=0;
    k->shade1 = k->shade2 = k->fbz = k->mixfb = k->fblp = k->dcx = k->dcy = 0;
    memset(k->hb, 0, sizeof k->hb);
    k->o1lp = k->o2lp = k->mxhp = 0;
    k->seq_pos = -1;
}

/* ---------------------------------------------------------------------- sequencer --- */
void ks_seq_rest(ks_t *k)
{
    k->clock_quiet=k->fixed.due=0;
    if (k->seq_armed) ks_seq_clear(k);
    if (k->seq_len >= KS_SEQ_MAX) return;
    k->seq[k->seq_len]=(ks_step_t){-1,-1,ST_REST,0,0};
    k->seq_muted[k->seq_len++] = 0;
}
void ks_seq_tie(ks_t *k)
{
    k->clock_quiet=k->fixed.due=0;
    if (k->seq_armed || k->seq_len >= KS_SEQ_MAX || k->seq_len == 0 || k->seq[k->seq_len-1].kind==ST_REST) return;
    k->seq[k->seq_len] = k->seq[k->seq_len - 1];
    k->seq[k->seq_len].kind = ST_TIE;
    k->seq[k->seq_len-1].link=0;
    k->seq_muted[k->seq_len++] = 0;
}
void ks_seq_clear(ks_t *k) { k->clock_quiet=k->fixed.due=0; k->seq_armed=0; k->seq_len = 0; k->seq_pos = -1; }
int ks_seq_length(const ks_t *k) { return k->seq_len; }
const ks_step_t *ks_seq_steps(const ks_t *k) { return k->seq; }
void ks_seq_set(ks_t *k, const ks_step_t *s, int n)
{
    k->clock_quiet=k->fixed.due=0;
    if (n < 0) n = 0;
    if (n > KS_SEQ_MAX) n = KS_SEQ_MAX;
    k->seq_armed=0;
    if (n) memmove(k->seq, s, sizeof(ks_step_t) * (size_t)n);
    memset(k->seq_muted, 0, sizeof k->seq_muted);
    k->seq_len = n;
    k->seq_pos = -1;
}
int ks_seq_pos(const ks_t *k) { return k->seq_pos; }

int ks_seq_enabled(const ks_t *k, unsigned step)
{
    return step < (unsigned)k->seq_len && k->seq[step].kind != ST_REST && !k->seq_muted[step];
}

void ks_seq_edit(ks_t *k, unsigned step, unsigned note, int toggle)
{
    k->clock_quiet=k->fixed.due=0;
    if (step >= KS_SEQ_MAX || note > 127u) return;
    if (toggle && step < (unsigned)k->seq_len && k->seq[step].kind != ST_REST) {
        k->seq_muted[step] ^= 1u;
        if (k->seq_muted[step] && (int)step == k->seq_pos) {
            k->arp_gate_on = 0;
            k->arp_note = k->arp_note2 = -1;
            k->gate = 0;
        }
        return;
    }

    unsigned v = step<(unsigned)k->seq_len ? k->seq[step].velocity : 0;
    ks_seq_write(k,step,note,v ? v : 100);
}
void ks_seq_write(ks_t *k, unsigned step, unsigned note, unsigned velocity)
{
    k->clock_quiet=k->fixed.due=0;
    if (step>=KS_SEQ_MAX || note>127 || velocity<1 || velocity>127 || k->seq_armed) return;
    int pitch = (int)note + ((int)k->p[P_KB_OCT] - 2) * 12;
    if (k->arp_first && (int)k->p[P_AR_PATTERN] == AP_SEQ)
        pitch -= k->seq_base - k->seq_origin;
    while ((unsigned)k->seq_len <= step) ks_seq_rest(k);
    k->seq[step] = (ks_step_t){ (int8_t)clampf((float)pitch, 0.0f, 127.0f), -1, ST_NOTE, (uint8_t)velocity, 0 };
    k->seq_muted[step] = 0;
}

/* the arpeggiator's next note */
static int arp_next(ks_t *k)
{
    int n = k->nlatched;
    if (n == 0) return -1;
    int notes[NHELD];
    memcpy(notes, k->latched, sizeof(int) * (size_t)n);
    int pat = (int)k->p[P_AR_PATTERN];
    if (pat == AP_UP || pat == AP_DOWN) {                 /* sorted */
        for (int i = 1; i < n; i++) for (int j = i; j > 0 && notes[j] < notes[j - 1]; j--) { int t = notes[j]; notes[j] = notes[j - 1]; notes[j - 1] = t; }
    }
    int range = (int)k->p[P_AR_RANGE] - 2, octs = (range < 0 ? -range : range) + 1, dirOct = range < 0 ? -1 : 1;
    int total = n * octs;
    if (pat == AP_RANDOM) {
        int i = (int)(rnd(&k->seed) % (uint32_t)total);
        k->seq_velocity=k->arp_vel[notes[i%n]];
        return (int)clampf((float)(notes[i % n] + 12 * dirOct * (i / n)), 0, 127);
    }
    int bf = k->p[P_AR_BF] > 0.5f;
    if (k->arp_idx < 0 || k->arp_idx>=total) { k->arp_idx = 0; k->arp_dir = 1; }
    else if (!bf) k->arp_idx = (k->arp_idx + 1) % total;
    else {
        if (total < 2) k->arp_idx = 0;
        else {
            int nx = k->arp_idx + k->arp_dir;
            if (nx >= total || nx < 0) { k->arp_dir = -k->arp_dir; nx = k->arp_idx + k->arp_dir; }
            k->arp_idx = nx;
        }
    }
    int i = k->arp_idx;
    if (pat == AP_DOWN) i = total - 1 - i;
    int note, oct;
    if (k->p[P_AR_INVERT] > 0.5f) { note = i / octs; oct = i % octs; }   /* each note through its octaves first */
    else { note = i % n; oct = i / n; }
    k->seq_velocity=k->arp_vel[notes[note]];
    return (int)clampf((float)(notes[note] + 12 * dirOct * oct), 0, 127);
}

/* -------------------------------------------------------------------------- clock --- */
static float clock_bpm(const ks_t *k)
{
    if (k->p[P_AR_SYNC] > 0.5f && k->host_bpm > 1.0f) return k->host_bpm;
    return 2.0f + 278.0f * k->p[P_AR_RATE];
}

/* F12. arp_release has finished. No internal clock edge until new input.
 * Sustain, latch, active gates and external transport keep normal polling. */
int ks_clock_released(const ks_t *k)
{
    return !k->nlatched && !k->nheld && !k->gate && !k->arp_gate_on &&
           k->arp_note<0 && k->arp_note2<0 && k->arp_step<0 && !k->arp_first &&
           !k->host_playing && !k->midi_paused && arp_active(k);
}

/* R51. Only a proven edge-free run may share render setup. An edit,
 * tempo change, external transport or release goes through normal polling. */
int ks_clock_clear(const ks_t *k, unsigned frames)
{
    return !k->host_playing && arp_active(k) && k->nlatched &&
           ((int)k->p[P_AR_PATTERN]!=AP_SEQ || k->seq_len) &&
           k->clock_quiet>=frames && k->clock_speed==clock_bpm(k);
}

/* The fixed and reference clocks share the musical actions. */
static void arp_enter(ks_t *k,int pat,long step,float gl)
{
    k->arp_step = step;
    int note = -1, tie = 0;
    if (pat == AP_SEQ) {
        int prev=k->seq_pos;
        k->seq_pos = (k->seq_pos + 1) % k->seq_len;
        ks_step_t *s = &k->seq[k->seq_pos];
        int tr = k->seq_base - k->seq_origin;
        if (ks_seq_enabled(k, (unsigned)k->seq_pos) && s->kind == ST_NOTE) note = (int)clampf((float)(s->note + tr), 0, 127);
        else if (ks_seq_enabled(k, (unsigned)k->seq_pos) && s->kind == ST_TIE && k->arp_gate_on) { tie = 1; note = k->arp_note; }
        k->arp_note2 = note >= 0 && s->kind == ST_NOTE && s->note2 >= 0 ?
            (int)clampf((float)(s->note2+tr),0,127) : (tie ? k->arp_note2 : -1);
        if (note>=0 && s->kind==ST_NOTE) {
            /* Tied pitches update both oscillators without resetting either EG. */
            tie=prev>=0 && k->arp_gate_on && k->seq[prev].link;
            k->seq_velocity=s->velocity && s->velocity<=127 ? s->velocity : 100;
            k->vel=(float)k->seq_velocity*(1.f/127.f);
            if (!tie) ++k->seq_attack;
        }
    } else {
        note=arp_next(k);k->arp_note2=-1;
        k->vel=(float)k->seq_velocity*(1.f/127.f);
        ++k->seq_attack;
    }
    if (note >= 0) {
        int was = k->arp_gate_on;
        k->arp_note = note;
        k->arp_gate_on = 1;
        if (tie && pat==AP_SEQ && k->seq[k->seq_pos].kind==ST_NOTE) {
            assign(k,0,k->vel);
        } else if (!tie) {
            if (was) k->gate = pat!=AP_SEQ && k->p[P_GL_LEGATO] > 0.5f && gl >= 0.999f;   /* (a new attack each step, unless legato) */
            assign(k, 1, k->vel);
        }
    } else { k->arp_gate_on = 0; k->arp_note = k->arp_note2 = -1; k->gate = 0; }
}

static void arp_close(ks_t *k,int pat)
{
    int nextTie = 0;
    if (pat == AP_SEQ && k->seq_len > 0) {
        unsigned next = (unsigned)(k->seq_pos + 1) % (unsigned)k->seq_len;
        nextTie = ks_seq_enabled(k, next) && (k->seq[next].kind==ST_TIE ||
                  (k->seq_pos>=0 && k->seq[k->seq_pos].link));
    }
    if (!nextTie) { k->arp_gate_on = 0; k->gate = 0; }
}

/* Only the internal clock advances without materializing PPQ windows.
 * Restore the exact R73 window before an edit, seek or reference poll.
 * The release ratio is the one latched on entry, even after a gate edit. */
static void clock_restore(ks_t *k)
{
    if(!k->fixed.dirty)return;
    k->fixed.dirty=0;
    if(k->arp_step<0)return;
    double span=2.0*k->arp_window_div;
    double start=(double)(k->arp_step/2)*span;
    double mid=start+span*k->arp_window_swing;
    k->arp_window_start=(k->arp_step&1)?mid:start;
    k->arp_window_end=(k->arp_step&1)?start+span:mid;
    k->arp_off_at=k->arp_window_start+(k->arp_window_end-k->arp_window_start)*k->fixed.gate;
}

/* Audio-thread only. Freeze the fractional step and the existing key
 * pool on Stop. A continued step does not repeat the last attack. */
void ks_midi_transport(ks_t *k, unsigned command)
{
    if (!arp_active(k) || k->p[P_AR_SYNC]<=.5f) return;
    if (command==0xFCu) {
        if (k->midi_paused) return;
        if (k->clock_pending) k->ppq+=(double)k->clock_pending*k->clock_inc;
        clock_restore(k);
        k->clock_pending=k->clock_quiet=k->fixed.due=0;
        k->gate=k->arp_gate_on=0;
        k->arp_note=k->arp_note2=-1;
        k->midi_paused=1;
        return;
    }
    if (!command && !k->midi_paused) return;
    k->midi_paused=0;
    if (command==0xFBu) return;
    k->ppq=0;
    k->arp_idx=k->seq_pos=k->arp_step=-1;
    k->arp_dir=1;
    k->clock_pending=k->clock_quiet=k->fixed.due=k->fixed.dirty=0;
    k->gate=k->arp_gate_on=0;
    k->arp_note=k->arp_note2=-1;
}

/* Resolve a possible clock edge, gate close, edit or transport seek. */
static void arp_tick(ks_t *k)
{
    clock_restore(k);
    int on = arp_active(k), pat = (int)k->p[P_AR_PATTERN];
    if (!on || k->nlatched == 0 || (pat == AP_SEQ && k->seq_len == 0)) {
        if (k->arp_note >= 0 || k->arp_gate_on) {
            k->arp_note = -1; k->arp_gate_on = 0;
            if (k->nheld == 0 || on) k->gate = 0;
            if (!on && k->nheld) assign(k, 1, k->vel);
        }
        if (!on || k->nlatched == 0) { k->arp_first = 0; k->seq_pos = -1; }
        return;
    }
    const float div = DIVQ[(int)k->p[P_AR_DIV]];
    const float swing = clampf(k->p[P_AR_SWING], 0.1f, 0.9f);
    const double pos = k->ppq;
    long step = k->arp_step;
    /* The containing step changes only at a boundary or after a transport jump.
       PI32 emulates double division and floor in software. */
    if (step < 0 || div != k->arp_window_div || swing != k->arp_window_swing ||
        pos < k->arp_window_start || pos >= k->arp_window_end) {
        const double span = 2.0 * div;
        const double pair = floor(pos / span);
        const double start = pair * span;
        const double swing_edge = span * swing;
        const int odd = pos - start >= swing_edge;
        step = (long)pair * 2 + odd;
        k->arp_window_div = div;
        k->arp_window_swing = swing;
        k->arp_window_start = start + (odd ? swing_edge : 0.0);
        k->arp_window_end = odd ? start + span : start + swing_edge;
    }
    if (step != k->arp_step) {
        double gl = clampf(k->p[P_AR_GATE], 0.02f, 1.0f);
        k->arp_off_at=k->arp_window_start+(k->arp_window_end-k->arp_window_start)*gl;
        arp_enter(k,pat,step,(float)gl);
    }
    if(k->arp_gate_on && pos>=k->arp_off_at && k->p[P_AR_GATE]<.999f)
        arp_close(k,pat);
}

static uint64_t clock_q32(double samples)
{
    /* PI32 has a 32 bit conversion. Split before scaling. */
    unsigned whole=(unsigned)samples;
    return ((uint64_t)whole<<32) | (unsigned)((samples-(double)whole)*4294967296.0);
}

/* Anchor at an ordinary release or a subsequent step, keeping setup
 * off the first key attack. Only uninterrupted internal runs qualify. */
static int clock_anchor(ks_t *k,int entered)
{
    if(k->arp_step<0 || !(k->ppq>=0 && k->ppq<32768.0 &&
       k->clock_inc>=0.0000005 && k->clock_inc<0.001))return 0;
    if(!entered && k->arp_gate_on && k->p[P_AR_GATE]<.999f && k->arp_off_at>k->ppq)return 0;
    float gl=clampf(k->p[P_AR_GATE],.02f,1.f);
    if(k->fixed.speed!=k->clock_speed || k->fixed.rate!=k->sr ||
       k->fixed.div!=k->arp_window_div || k->fixed.swing!=k->arp_window_swing ||
       k->fixed.gate!=gl){
        double samples=1.0/k->clock_inc;
        double pair=2.0*k->arp_window_div*samples;
        double even=pair*k->arp_window_swing,odd=pair-even;
        if(!(even>=64 && odd>=64 && pair<90000000))return 0;
        k->fixed.length[0]=clock_q32(even);
        k->fixed.length[1]=clock_q32(odd);
        k->fixed.release[0]=clock_q32(even*gl);
        k->fixed.release[1]=clock_q32(odd*gl);
        k->fixed.gate=gl;
        k->fixed.speed=k->clock_speed;
        k->fixed.rate=k->sr;
        k->fixed.div=k->arp_window_div;
        k->fixed.swing=k->arp_window_swing;
        k->fixed.samples=samples;
    }
    double left=(k->arp_window_end-k->ppq)*k->fixed.samples;
    if(!(left>1 && left<90000000))return 0;
    if(entered && (k->ppq-k->arp_window_start)*k->fixed.samples>1.01)return 0;
    k->fixed.left=clock_q32(left);
    k->fixed.age=0;
    return 1;
}

/* Carry overshoot through both swing halves. Round only the next
 * wakeup. Within 1/256 frame of an integer, defer to the R73 comparison.
 * Bound PPQ roundoff by limiting both anchor position and age. */
static int clock_plan(ks_t *k,int entered)
{
    uint64_t delta=k->fixed.left;
    unsigned close=entered && k->arp_gate_on && k->fixed.gate<.999f;
    if(close){
        unsigned odd=(unsigned)k->arp_step&1u;
        uint64_t tail=k->fixed.length[odd]-k->fixed.release[odd];
        /* A gate and the next attack on the same frame must be
         * resolved together, with the attack taking precedence. */
        if(delta<=tail || !(tail>>32))return 0;
        delta-=tail;
    }
    if(++k->fixed.age>128 || (unsigned)delta+0x01000000u<=0x02000000u)return 0;
    k->fixed.closing=close;
    k->fixed.due=(unsigned)(delta>>32)+1u;
    k->clock_quiet=k->fixed.due-1u;
    return 1;
}

static __attribute__((noinline)) void clock_dispatch(ks_t *k)
{
    unsigned elapsed=k->clock_pending+1u;
    /* Preserve the original transport position for arbitrary live edits. */
    k->ppq+=(double)elapsed*k->clock_inc;
    k->clock_pending=0;
    if(k->fixed.due==elapsed){
        int pat=(int)k->p[P_AR_PATTERN];
        uint64_t frames=(uint64_t)elapsed<<32;
        if(k->fixed.closing){
            arp_close(k,pat);
            k->fixed.left-=frames;
            if(clock_plan(k,0))return;
        }else{
            long step=k->arp_step+1;
            uint64_t late=frames-k->fixed.left;
            k->fixed.left=k->fixed.length[step&1]-late;
            k->fixed.dirty=1;
            arp_enter(k,pat,step,k->fixed.gate);
            if(clock_plan(k,1))return;
        }
        clock_restore(k);
    }else{
        long prev=k->arp_step;
        arp_tick(k);
        int entered=prev!=k->arp_step;
        if(prev>=0 && clock_anchor(k,entered) && clock_plan(k,entered))return;
    }
    /* Exact fallback for the first attack, ambiguous boundaries and edits. */
    k->fixed.due=0;
    double edge=k->arp_window_end;
    if(k->arp_gate_on && k->p[P_AR_GATE]<.999f &&
       k->arp_off_at>k->ppq && k->arp_off_at<edge)edge=k->arp_off_at;
    unsigned skip=0;
    if(edge>k->ppq && k->clock_inc>0.0){
        double count=(edge-k->ppq)/k->clock_inc;
        skip=count>100000000.0?100000000u:(unsigned)count;
        if(skip && k->ppq+(double)skip*k->clock_inc>=edge)--skip;
    }
    k->clock_quiet=skip;
}
static void clock_prepare(ks_t *k,float bpm)
{
    if(bpm==k->clock_speed)return;
    if(k->clock_pending)k->ppq+=(double)k->clock_pending*k->clock_inc;
    k->clock_pending=k->clock_quiet=k->fixed.due=0;
    k->clock_speed=bpm;
    k->clock_inc=(double)bpm/60.0*(double)k->dt;
}

/* ------------------------------------------------------------------------ envelopes --- */
/* R42. Measured VCA gain vs normalized AMP EG. Keep the envelope
 * itself linear for modulation, retrigger and the filter. */
static inline float amp_eg_gain(float e)
{
    static const float gain[17] = {
        0.f,.0088f,.0364f,.088f,.1485f,.2145f,.282f,.351f,
        .4215f,.493f,.564f,.636f,.709f,.7815f,.854f,.927f,1.f
    };
    if (e >= 1.f) return 1.f;
    if (!(e > 0.f)) return 0.f;
    float pos=e*16.f;
    unsigned j=(unsigned)pos;
    return gain[j]+(pos-j)*(gain[j+1]-gain[j]);
}

static __attribute__((noinline)) float env_transition(ks_t *k, env_t *e, int which, float dt, float timescale, int gate, int refresh)
{
    const float *E = &k->ps[which ? P_AEG : P_FEG];
    const float *Ei = &k->p[which ? P_AEG : P_FEG];
    int latch = Ei[E_LATCH] > 0.5f, loop = Ei[E_LOOP] > 0.5f;
    if (latch) gate = 1;
    if (!gate && e->stage != ST_IDLE && e->stage != ST_RELEASE) { e->stage = ST_RELEASE; }

    /* R58. Parameters, sample rate and tracked note are refreshed at
     * render entry, smoothing ticks and clock edges. Modulated EG time
     * and stage changes must still be checked on every sample. A stage
     * with no rate invalidates the previous key as well. */
    float ts = timescale;
    int recalc = refresh || e->rate_stage != e->stage || e->rate_scale != ts;
    if (recalc) { e->rate_stage=e->stage; e->rate_scale=ts; }
    switch (e->stage) {
    case ST_IDLE: break;
    case ST_DELAY:
        e->t += dt;
        if (e->t >= cached_time(&e->time, E[E_DELAY]) * ts) { e->stage = ST_ATTACK; e->t = 0; e->start = e->lvl; }
        break;
    case ST_ATTACK: {
        if (recalc) {
            float at = cached_time(&e->time, E[E_A]) * ts;
            e->rate = Ei[E_EXP] > .5f
                    ? 1.f - cached_exp2(&e->curve, -1.4426950408889634f * (dt / (at * .72f)))
                    : dt / at;
        }
        if (Ei[E_EXP] > 0.5f) {          /* exponential: an RC charging past the top */
            e->lvl += (1.35f - e->lvl) * e->rate;
        } else e->lvl += e->rate;
        if (e->lvl >= 1.0f) { e->lvl = 1.0f; e->t = 0; e->stage = E[E_HOLD] > 0.001f ? ST_HOLD : ST_DECAY; }
        break;
    }
    case ST_HOLD:
        e->t += dt;
        if (e->t >= cached_time(&e->time, E[E_HOLD]) * ts) e->stage = ST_DECAY;
        break;
    case ST_DECAY: {
        if (recalc) {
            float kb = E[E_KB] == 0.f ? 1.f : cached_exp2(&e->tracking, -((float)k->n1 - 60.f) / 12.f * E[E_KB]);
            float tau = cached_time(&e->time, E[E_D]) * ts * kb * (loop ? .25f : .33333333f);
            e->rate = cached_exp2(&e->curve, -1.4426950408889634f * (dt / tau));
        }
        float s = E[E_S];
        e->lvl = s + (e->lvl - s) * e->rate;
        if (__builtin_fabsf(e->lvl - s) < 0.002f) {
            e->lvl = s;
            if (loop && gate && !latch) e->stage = ST_RELEASE;
            else e->stage = ST_SUSTAIN;
        }
        break;
    }
    case ST_SUSTAIN:
        e->lvl = E[E_S];
        if (loop && gate) e->stage = ST_RELEASE;
        break;
    case ST_RELEASE: {
        if (recalc) {
            float kb = E[E_KB] == 0.f ? 1.f : cached_exp2(&e->tracking, -((float)k->n1 - 60.f) / 12.f * E[E_KB]);
            float tau = cached_time(&e->time, E[E_R]) * ts * kb * (loop ? .25f : .33333333f);
            e->rate = cached_exp2(&e->curve, -1.4426950408889634f * (dt / tau));
        }
        e->lvl *= e->rate;
        if (e->lvl < 0.0005f) {
            e->lvl = 0;
            if (loop && gate) { e->start = 0; e->t = 0; e->stage = E[E_DELAY] > 0.001f ? ST_DELAY : ST_ATTACK; }
            else e->stage = ST_IDLE;
        }
        break;
    }
    }
    return e->lvl;
}

/* R75. Keep only ongoing segments in the inner loop. A transition or
 * a change in time scaling uses the complete envelope state machine.
 * The speculative next level is never committed twice at an endpoint. */
static inline __attribute__((always_inline)) float env_tick(ks_t *k, env_t *e, int which, float dt, float timescale, int gate, int refresh)
{
    const float *E = &k->ps[which ? P_AEG : P_FEG];
    const float *Ei = &k->p[which ? P_AEG : P_FEG];
    int latch = Ei[E_LATCH] > 0.5f, loop = Ei[E_LOOP] > 0.5f;
    /* A held gate and a continuing decay/release are the common
     * cases. Do not skip the exact stage transition at the endpoint. */
    if(!refresh && e->rate_stage==e->stage && e->rate_scale==timescale){
        if(e->stage==ST_ATTACK && (gate || latch)){
            float next=Ei[E_EXP]>.5f ? e->lvl+(1.35f-e->lvl)*e->rate : e->lvl+e->rate;
            if(next<1.f)return e->lvl=next;
        }else if(e->stage==ST_RELEASE){
            float next=e->lvl*e->rate;
            if(next>=.0005f)return e->lvl=next;
        }else if(e->stage==ST_DECAY && (gate || latch)){
            float s=E[E_S],next=s+(e->lvl-s)*e->rate;
            if(__builtin_fabsf(next-s)>=.002f)return e->lvl=next;
        }else if(e->stage==ST_SUSTAIN && gate && !loop){
            return e->lvl=E[E_S];
        }
    }
    return env_transition(k,e,which,dt,timescale,gate,refresh);
}

/* ----------------------------------------------------------------------- the LFOs --- */
static inline void lfo_step(ks_t *k, int m, float hz, float dt)
{
    lfo_t *l = &k->lfo[m];
    l->ph += hz * dt;
    l->wrapped = 0;
    if (l->ph >= 1.0f) {
        l->ph -= l->ph < 2.0f ? 1.0f : floorf(l->ph);
        l->sh = rndf(&k->seed);
        l->wrapped = 1;
    }
}
static inline float lfo_value(ks_t *k, int m)
{
    lfo_t *l = &k->lfo[m];
    float p = l->ph;
    switch ((int)k->p[(m ? P_MOD2 : P_MOD1) + M_SOURCE]) {
    case SRC_TRI: l->val = 1.0f - 4.0f * __builtin_fabsf(p - 0.5f); break;
    case SRC_SQR: l->val = p < 0.5f ? 1.0f : -1.0f; break;
    case SRC_SAW: l->val = 1.0f - 2.0f * p; break;
    case SRC_RAMP: l->val = 2.0f * p - 1.0f; break;
    default: l->val = l->sh; break;
    }
    return l->val;
}

/* ------------------------------------------------------------------------- render --- */
typedef struct {
    float pitch1, pitch2, wave1, wave2, noise, vca, egtime;
    float cutoff, res, drive, o1, sub, o2, fb, egamt, glide, beat;
} modsum_t;

static float pgm_source(ks_t *k, int m)
{
    switch ((int)k->p[(m ? P_MOD2 : P_MOD1) + M_PGM_SRC]) {
    case PS_FEG: return k->fe.lvl;
    case PS_AEG: return k->ae.lvl;
    case PS_LFO: return k->lfo[1 - m].val;
    case PS_NOISE: return k->white;
    case PS_VEL: return k->vels;
    case PS_AT: return k->at;
    case PS_MW: return k->mw;
    case PS_KEY: return ((float)k->n1 - 60.0f) / 24.0f;
    default: return k->pgm_rand;
    }
}

static AM75_SRAM __attribute__((noinline)) void update_hi_coefficients(ks_t *k, float raw, float rq)
{
    /* F13. On this plateau w, low and edge are one, hot, high, onset
     * and stabilization are zero, and the match table's loop column is
     * zero (CC <= 83.82). Both correction ramps and the output trim are
     * saturated. The two gains can therefore stay untouched when the
     * previous call was on the same plateau with identical resonance.
     * Re-evaluate the pole and loop for every cutoff change. */
    if(raw<=9.007f && k->hi_oct<=9.007f && rq==k->hi_res &&
       rq>=.55f && rq<=.66f && k->hi_pole!=0.f) {
        k->hi_oct=raw;
        float pos=raw+.16f*(1.f-rq);
        if(pos<8.9f)pos=8.9f;
        float pole=.561f+.20f*(pos-10.08f);
        if(pole<.342f)pole=.342f;
        pole+=k->resonance.pole;
        float d=pole-.5f;
        k->hi_pole=pole;
        k->hi_loop=(4.87f-11.8f*d*d)*(rq*1.357f+.014f)*.5f;
        return;
    }
    k->hi_oct=raw; k->hi_res=rq;
    float pos=clampf(raw+.16f*(1.f-rq),8.9f,10.6f);
    float h=clampf(pos-10.08f,0,1);
    float pole=clampf(.561f+.20f*(pos-10.08f)+.13f*h,.342f,.699f);
    /* R20: match the two ladder paths at the existing crossover.
     * Rows are indexed by resonance CC 75..127 plus a guard row.
     * Columns: pole offset, loop gain delta and input gain delta.
     * The controls remain continuous and coefficients are cached. */
    static const float match[54][3]={
        {0.0320000f, 0.0000000f, 0.0163000f},
        {0.0320000f, 0.0000000f, 0.0163000f},
        {0.0317833f, 0.0000000f, 0.0162333f},
        {0.0315667f, 0.0000000f, 0.0161667f},
        {0.0313500f, 0.0000000f, 0.0161000f},
        {0.0311333f, 0.0000000f, 0.0160333f},
        {0.0309167f, 0.0000000f, 0.0159667f},
        {0.0307000f, 0.0000000f, 0.0159000f},
        {0.0305000f, 0.0000000f, -0.0160333f},
        {0.0303000f, 0.0000000f, -0.0479667f},
        {0.0301000f, 0.0000000f, -0.0799000f},
        {0.0298500f, 0.0265450f, -0.0910500f},
        {0.0296000f, 0.0530900f, -0.1022000f},
        {0.0294000f, 0.0511750f, -0.1306000f},
        {0.0292000f, 0.0492600f, -0.1590000f},
        {0.0290000f, 0.0487100f, -0.1834000f},
        {0.0286000f, 0.0448800f, -0.2374000f},
        {0.0282000f, 0.0377700f, -0.2799000f},
        {0.0278000f, 0.0284800f, -0.3123000f},
        {0.0273000f, 0.0208200f, -0.3401000f},
        {0.0269000f, 0.0131600f, -0.3666000f},
        {0.0265000f, 0.0115200f, -0.3721000f},
        {0.0261000f, 0.0098800f, -0.3632000f},
        {0.0256000f, 0.0071500f, -0.3522000f},
        {0.0252000f, 0.0049600f, -0.3395000f},
        {0.0248000f, 0.0005900f, -0.3264000f},
        {0.0243500f, -0.0013250f, -0.3106000f},
        {0.0239000f, -0.0032400f, -0.2948000f},
        {0.0234500f, -0.0043350f, -0.2771000f},
        {0.0230000f, -0.0054300f, -0.2594000f},
        {0.0228750f, -0.0042000f, -0.2369500f},
        {0.0227500f, -0.0029700f, -0.2145000f},
        {0.0226250f, -0.0017400f, -0.1920500f},
        {0.0225000f, -0.0005100f, -0.1696000f},
        {0.0223750f, 0.0004475f, -0.1555750f},
        {0.0222500f, 0.0014050f, -0.1415500f},
        {0.0221250f, 0.0023625f, -0.1275250f},
        {0.0220000f, 0.0033200f, -0.1135000f},
        {0.0215000f, 0.0022275f, -0.1057500f},
        {0.0210000f, 0.0011350f, -0.0980000f},
        {0.0205000f, 0.0000425f, -0.0902500f},
        {0.0200000f, -0.0010500f, -0.0825000f},
        {0.0195000f, -0.0011875f, -0.0734000f},
        {0.0190000f, -0.0013250f, -0.0643000f},
        {0.0185000f, -0.0014625f, -0.0552000f},
        {0.0180000f, -0.0016000f, -0.0461000f},
        {0.0174250f, 0.0001775f, -0.0346500f},
        {0.0168500f, 0.0019550f, -0.0232000f},
        {0.0162750f, 0.0037325f, -0.0117500f},
        {0.0157000f, 0.0055100f, -0.0003000f},
        {0.0151333f, 0.0089733f, 0.0133667f},
        {0.0145667f, 0.0124367f, 0.0270333f},
        {0.0140000f, 0.0159000f, 0.0407000f},
        {0.0140000f, 0.0159000f, 0.0407000f}
    };
    /* The last resonance knot has zero stabilization, roll and onset.
     * Leave the general cache and its key together, untouched. */
    if(rq==1.f && raw<=9.60f){
        float w=clampf((9.60f-raw)*1.8181818f,0.f,1.f);
        pole+=w*match[52][0];
        float d=pole-.5f;
        float hot=clampf((pos-9.1f)*1.6f,0,1);
        float edge=clampf((9.48f-pos)*2.5f,0,1);
        float heat=.21f*hot;
        float loop=1.357f-heat;
        k->hi_pole=pole;
        k->hi_loop=(4.87f-11.8f*d*d)*loop*.5f*(1.f+w*match[52][1]);
        k->hi_input=.36f*(.76f+.022f-.19f*hot+.12f*edge)*(1.f+w*match[52][2]);
        k->hi_output=(1.f+(.244f+.067f)*hot)*(.125f*(1.45f+.43f*clampf(10.08f-pos,0,.97f)));
        return;
    }
    /* Keep raw cutoff, envelope and feedback at audio rate. Only the
     * resonance-only side of the calibration can span several samples. */
    if(!k->resonance.valid || k->resonance.rq!=rq){
        k->resonance.valid=1; k->resonance.rq=rq;
        k->resonance.trim=clampf((rq*127.f-89.f)/7.f,0.f,1.f);
        k->resonance.roll=clampf((1.f-rq)*5.f,0.f,1.f);
        k->resonance.focus=clampf((rq-.76f)*5.f,0.f,1.f);
        k->resonance.hot=clampf((rq-.75f)*4.f,0,1)*clampf((rq-.78f)*4.55f,0,1);
        k->resonance.high=clampf((1.f-rq)*6.f,0,1);
        k->resonance.low=clampf(1.f-20.f*(rq-.73f),0,1);
        k->resonance.onset=clampf(1.f-10.f*(rq-.76f),0,1)*clampf((rq-.71f)*25.f,0,1);
        k->resonance.gain=.76f+.109f*clampf((.65f-rq)*23.f,0,1);
        k->resonance.correction=clampf((.72f-rq)*11.f,0,1);
    }
    float loop_adj=1.f, input_adj=1.f, out_adj=1.f;
    if(raw<9.60f){
        /* The crossover table has no path to any coefficient above
         * this boundary. A change in rq cleared its valid bit above. */
        if (!(k->resonance.valid & 2)) {
            k->resonance.valid |= 2;
            float cc=clampf(rq*127.f-75.f,0.f,52.f);
            int i=(int)cc;
            float frac=cc-(float)i;
            const float *u=match[i], *v=match[i+1];
            k->resonance.pole=u[0]+frac*(v[0]-u[0]);
            k->resonance.loop=u[1]+frac*(v[1]-u[1]);
            k->resonance.input=u[2]+frac*(v[2]-u[2]);
            k->resonance.stable=clampf(1.f-__builtin_fabsf(cc-21.f)*.24f,0.f,1.f);
        }
        float w=clampf((9.60f-raw)*1.8181818f,0.f,1.f);
        float stabilize=k->resonance.stable*w;
        loop_adj+=.015f*stabilize;
        out_adj-=.170f*stabilize;
        input_adj+=.145f*stabilize;
        pole+=w*k->resonance.pole;
        loop_adj+=w*k->resonance.loop;
        input_adj+=w*k->resonance.input;
    }
    if(raw>9.15f){
        float trim=k->resonance.trim*clampf((raw-9.15f)*2.f,0.f,1.f);
        loop_adj*=1.f-0.007000f*trim*k->resonance.roll;
        if(raw>9.64f) pole+=0.016000f*trim*k->resonance.focus*
        (clampf(1.f-__builtin_fabsf(raw-9.93f)*3.5f,0.f,1.f)-.75f*clampf(1.f-__builtin_fabsf(raw-10.43f)*6.f,0.f,1.f));
    }
    float d=pole-.5f;
    /* Outside that plateau keep both gain corrections live. With
     * resonance <= .66 and raw <= 9.60, low=1, hot=onset=high=0. */
    if(raw<=9.60f && rq<=.66f) {
        float edge=clampf((9.48f-pos)*2.5f,0,1);
        k->hi_pole=pole;
        k->hi_loop=(4.87f-11.8f*d*d)*(rq*1.357f+.014f)*.5f*loop_adj;
        k->hi_input=.36f*(k->resonance.gain+.022f+.12f*edge);
        float correction=.09f*clampf((9.96f-raw)*2.f,0,1)
                        +.235f*clampf((9.53f-raw)*2.f,0,1);
        k->hi_input*=1.f-correction*k->resonance.correction;
        k->hi_input*=input_adj;
        k->hi_output=out_adj*(.125f*(1.45f+.43f*clampf(10.08f-pos,0,.97f)));
        return;
    }
    /* During the 1x/2x crossover, both filters run. In this range
     * low=1, high=0 and the resonance-dependent gain corrections vanish.
     * All feedback states still advance for every sample. */
    /* Above 9.60 octaves the crossover adjustments are unity.
     * For rq >= .90 the onset, low-gain and correction factors are zero.
     * Keep the upper trim, roll and feedback terms in their original order. */
    if(raw>9.60f && rq>=.90f){
        float low=clampf((10.2f-pos)*8.f,0,1);
        float high=clampf((pos-10.32f)*3.f,0,1);
        float hot=k->resonance.hot*clampf((pos-9.1f)*1.6f,0,1);
        float loop=rq*1.357f-.21f*hot-.021f*high*k->resonance.high;
        k->hi_pole=pole;
        k->hi_loop=(4.87f-11.8f*d*d)*loop*.5f*loop_adj;
        k->hi_input=.36f*(.76f+.022f*low-.19f*hot);
        k->hi_output=(1.f+(.244f+.067f*clampf((10.25f-pos)*2.f,0,1))*hot)*(.125f*(1.45f+.43f*clampf(10.08f-pos,0,.97f)));
        return;
    }
    if(raw<=9.60f && rq>=.79f){
        float hot=k->resonance.hot*clampf((pos-9.1f)*1.6f,0,1);
        float edge=clampf((9.48f-pos)*2.5f,0,1);
        float loop=rq*1.357f-.21f*hot;
        k->hi_pole=pole;
        k->hi_loop=(4.87f-11.8f*d*d)*loop*.5f*loop_adj;
        k->hi_input=.36f*(.76f+.022f-.19f*hot+.12f*edge)*input_adj;
        k->hi_output=out_adj*(1.f+.24f*edge*k->resonance.onset+(.244f+.067f*clampf((10.25f-pos)*2.f,0,1))*hot)*(.125f*(1.45f+.43f*clampf(10.08f-pos,0,.97f)));
        return;
    }
    float low=clampf((10.2f-pos)*8.f,0,1);
    float high=clampf((pos-10.32f)*3.f,0,1);
    float hot=k->resonance.hot;
    /* Fade the loop correction before reaching the lower
     * crossover. Hold the original level at that boundary. */
    float top=clampf((pos-9.1f)*1.6f,0,1);
    hot*=top;
    /* Delay self-oscillation at the top and limit overdrive
     * inside the loop before restoring the output level. */
    float loop=rq*1.357f-.21f*hot
        -.021f*high*k->resonance.high
        +.014f*low*k->resonance.low;
    k->hi_pole=pole;
    k->hi_loop=(4.87f-11.8f*d*d)*loop*.5f*loop_adj;
    float edge=clampf((9.48f-pos)*2.5f,0,1);
    float onset=k->resonance.onset;
    k->hi_input=.36f*(k->resonance.gain+.022f*low-.19f*hot+.12f*edge);
    /* Match the gain below self-oscillation at both boundaries,
     * including low notes near the cutoff crossover. */
    float correction=.09f*clampf((9.96f-raw)*2.f,0,1)
                     +.235f*clampf((9.53f-raw)*2.f,0,1);
    k->hi_input*=1.f-correction*k->resonance.correction;
    k->hi_input*=input_adj;
    k->hi_output=out_adj*(1.f+.24f*edge*onset+(.244f+.067f*clampf((10.25f-pos)*2.f,0,1))*hot)*(.125f*(1.45f+.43f*clampf(10.08f-pos,0,.97f)));
}

/* Explicit word stores keep the board compiler from calling the byte loop
 * in libc. One clear per render span if both modulation routes are silent. */
static inline void clear_buses(volatile modsum_t *m)
{
    m->pitch1=m->pitch2=m->wave1=m->wave2=m->noise=m->vca=m->egtime=0.f;
    m->cutoff=m->res=m->drive=m->o1=m->sub=m->o2=m->fb=0.f;
    m->egamt=m->glide=m->beat=0.f;
}

/* R51. Resolve destinations and control curves at control changes.
 * Never cache a source sample, the velocity slew, or a bus sum.
 * Destination pointers are local to this ks_render invocation. */
typedef struct {
    float mw,vel,at,p1,p2,cut,amt,scale;
    float *target;
    int pgm,both;
} mod_route_t;

static __attribute__((noinline)) void prepare_route(ks_t *k, int m, modsum_t *mout, mod_route_t *z)
{
    const float *M=&k->ps[m ? P_MOD2 : P_MOD1];
    const float *Mi=&k->p[m ? P_MOD2 : P_MOD1];
    z->pgm=(int)Mi[M_SOURCE]==SRC_EGPGM;
    z->mw=M[M_MW]>0.f ? 1.f-M[M_MW]+M[M_MW]*k->mw : 1.f;
    z->vel=M[M_VEL];
    z->at=M[M_AT]>0.f ? 1.f-M[M_AT]+M[M_AT]*k->at : 1.f;
    float pa=curve2(bip(M[M_PITCH]))*24.f;
    z->p1=(int)Mi[M_PITCH_OSC]==PO_OSC2 ? 0.f : pa;
    z->p2=(int)Mi[M_PITCH_OSC]==PO_OSC1 ? 0.f : pa;
    z->cut=curve2(bip(M[M_FILTER]))*6.f;
    z->amt=bip(M[M_AMT]);
    z->target=0;
    z->scale=1.f;
    z->both=0;
    switch ((int)Mi[M_DEST]) {
    case MD_VCA: z->target=&mout->vca; break;
    case MD_W1: z->target=&mout->wave1; z->scale=0.5f; break;
    case MD_W2: z->target=&mout->wave2; z->scale=0.5f; break;
    case MD_WBOTH: z->target=&mout->wave1; z->scale=0.5f; z->both=1; break;
    case MD_NOISE: z->target=&mout->noise; break;
    case MD_EGPGM:
        switch ((int)Mi[M_PGM_DEST]) {
        case PD_EGTIME: z->target=&mout->egtime; break;
        case PD_CUTOFF: z->target=&mout->cutoff; z->scale=5.0f; break;
        case PD_RES: z->target=&mout->res; z->scale=0.5f; break;
        case PD_DRIVE: z->target=&mout->drive; z->scale=0.5f; break;
        case PD_O1: z->target=&mout->o1; z->scale=0.5f; break;
        case PD_SUB: z->target=&mout->sub; z->scale=0.5f; break;
        case PD_O2: z->target=&mout->o2; z->scale=0.5f; break;
        case PD_NOISE: z->target=&mout->noise; break;
        case PD_FB: z->target=&mout->fb; z->scale=0.5f; break;
        case PD_O1PITCH: z->target=&mout->pitch1; z->scale=24.0f; break;
        case PD_O2PITCH: z->target=&mout->pitch2; z->scale=24.0f; break;
        case PD_EGAMT: z->target=&mout->egamt; z->scale=0.5f; break;
        case PD_GLIDE: z->target=&mout->glide; z->scale=0.5f; break;
        default: z->target=&mout->beat; z->scale=3.5f; break;
        }
        break;
    default: break;
    }
}

static __attribute__((noinline)) void add_routes(ks_t *k, unsigned routes,
    const float *lfoval, modsum_t *out, const mod_route_t *plan, unsigned cross, const float *src)
{
    /* Clear all destinations before adding either source, even if shared. */
    out->pitch1=out->pitch2=out->cutoff=0.f;
    for (int m=0;m<2;m++) if (routes & (1u<<m)) {
        if(plan[m].target) *plan[m].target=0.f;
        if(plan[m].both) out->wave2=0.f;
    }
    for (int m=0;m<2;m++) if (routes & (1u<<m)) {
        const mod_route_t *z=plan+m;
        float s=z->pgm ? ((cross & (1u<<m)) ? src[m] : pgm_source(k,m)) : lfoval[m];
        float f=z->mw;
        if(z->vel>0.f) f*=1.f-z->vel+z->vel*k->vels;
        f*=z->at;
        s*=f;
        out->pitch1+=z->p1*s;
        out->pitch2+=z->p2*s;
        out->cutoff+=z->cut*s;
        if(z->target) {
            float d=z->amt*s*z->scale;
            *z->target+=d;
            if(z->both) out->wave2+=d;
        }
    }
}

/* Keep coefficient calculation and its temporaries outside the hot loop.
 * The cache lookup is still per sample. Include slope in the cache key. */
static AM75_SRAM __attribute__((noinline)) void update_lp_coefficients(ks_t *k,float raw,float rq)
{
    const float *P=k->ps;
    const float odt=k->odt;
    const int slope=(int)k->p[P_SLOPE];
#if AMBER_FIXED_1X
    const int os=1;
#else
    const int os=k->os;
#endif
    float oct=raw,res=rq,g=0,kres=0,lift=1,shade=0,delay_mix=.5f;
    float scale = 1.52f;

    if (os == 1 && (int)k->p[P_SLOPE] == 3) {
        /* INIT tracking calibration. Continuous between measured CC pairs.
           Fade back to unmodified response at both cutoff extremes. */
        if (res > 64.f/127.f && res < 1.f && oct > 3.5f && oct < 9.5f && P[P_KBTRACK] > 0.f) {
            float amt = clampf(P[P_KBTRACK]*(1.f/0.24f),0,1);
            /* Both cutoff factors are exactly one on the closed interval. */
            if(oct<4.75f || oct>8.25f)
                amt=amt*clampf((oct-3.5f)*0.8f,0,1)*clampf((9.5f-oct)*0.8f,0,1);
            float cc=res*127.f;
            float lift_cc, drop_cc;
            /* R22: continuous 24 dB compensation measured at low OSC1 level. */
            /* R59. Cache only the R22 resonance knots. Corrections depending
             * on the note, tracking or cutoff stay at audio rate below. The
             * zero-initialized key cannot match this range (rq > 64/127). */
            if (k->track_rq!=rq) {
                /* On the last segment the dropped cutoff is exactly zero. */
                if(cc>=112.f) { lift_cc=(127.f-cc)*(11.f/15.f); drop_cc=0.f; }
                else if (cc<74.f) { lift_cc=(cc-64.f)*(2.f/14.f); drop_cc=(cc-64.f)*(3.f/14.f); }
                else if(cc<80.f) { lift_cc=1.428571429f+(cc-74.f)*(0.261904762f); drop_cc=2.142857143f+(cc-74.f)*(0.837301587f); }
                else if(cc<83.f) { lift_cc=3.000000000f+(cc-80.f)*(0.333333333f); drop_cc=7.166666667f; }
                else if(cc<90.f) { lift_cc=4.000000000f+(cc-83.f)*(0.178571429f); drop_cc=7.166666667f+(cc-83.f)*(-0.052380952f); }
                else if(cc<92.f) { lift_cc=5.250000000f+(cc-90.f)*(0.625000000f); drop_cc=6.800000000f+(cc-90.f)*(-0.490000000f); }
                else if(cc<96.f) { lift_cc=6.500000000f+(cc-92.f)*(1.257352941f); drop_cc=5.820000000f+(cc-92.f)*(-0.484411765f); }
                else if(cc<104.f) { lift_cc=11.f+(cc-87.f)*(1.f/17.f); drop_cc=6.f-(cc-87.f)*(4.f/17.f); }
                else { lift_cc=12.f-(cc-104.f)*0.125f; drop_cc=(112.f-cc)*0.25f; }
                k->track_lift=lift_cc;
                k->track_drop=drop_cc;
                k->track_rq=rq;
            }
            lift_cc=k->track_lift;
            drop_cc=k->track_drop;
            /* R24: continuous trim in panel coordinates. Reduce
             * feedback near onset, without changing full resonance. */
            if (cc>83.f && cc<95.f) {
                float base_oct = raw - (k->c1 - 48.f) / 12.f * P[P_KBTRACK] * 2.f;
                float pos = base_oct*(127.f/10.08f);
                float zone = clampf((6.f-__builtin_fabsf(pos-83.f))*.33333333f,0.f,1.f);
                float old_zone = clampf((5.f-__builtin_fabsf(pos-84.f))*.25f,0.f,1.f);
                float trim = cc<86.f ? (cc-83.f)*.125f*zone :
                             cc<89.f ? .375f*zone+(cc-86.f)*(.5f*old_zone-.375f*zone)/3.f :
                             cc<91.f ? .25f*(91.f-cc)*old_zone : 0.f;
                float edge = clampf(1.f-__builtin_fabsf(pos-89.f)*.33333333f,0.f,1.f);
                trim += edge * (cc<90.f ? .03125f*clampf(cc-86.f,0.f,4.f) :
                                        .125f*clampf(91.f-cc,0.f,1.f));
                drop_cc -= trim - .075f*edge*clampf(2.f-__builtin_fabsf(cc-92.f),0.f,1.f);
                if (cc>89.f) {
                    float depth = cc<91.f ? (cc-89.f)*.5f :
                                  cc<92.f ? 1.f : (95.f-cc)/3.f;
                    /* R25: centered 14-bit reference. Taper both corrections
                     * to zero outside the existing resonance window. */
                    lift_cc -= depth*zone*.25f;
                    drop_cc -= depth*old_zone*.16f;
                }
            }
            res += amt*lift_cc*(1.f/127.f);
            oct -= amt*drop_cc*(10.08f/127.f);
        }
        /* F13. Bound the post-tracking domain, then check the actual
         * compensated cutoff before specializing the shade/delay trims.
         * Preserve R22 arithmetic order and both exponential caches. */
        if(res>=.60f && res<=.70f && oct>=8.32f && oct<=9.015f && k->osr==44100.f) {
            float strong=(res-.51f)*4.2f;
            float top=(oct-7.5f)*.4f;
            float high=clampf((res-.52f)*8.f,0.f,1.f);
            float mix=high*(1.f-top);
            float offset=.54f-.16f+strong*(.02f+.16f);
            float base=(res-.60f)*6.6666667f;
            float tuned=oct-(offset+mix*(base*(.11f-.01f)-offset));
            if(tuned>=8.32f && tuned<=9.015f) {
                float target=1.52f+strong*(-.22f+.30f+.075f);
                float ref=1.52f+base*(1.39f+(.04f+.14f)-1.52f);
                scale=target+mix*(ref-target)-top*top*(.44f+.09f*strong);
                lift+=(1.f-mix)*strong*.10f-top*top*(.28f*res+.12f*strong)-.08f*mix;
                float hz=20.f*cached_exp2(&k->cutoff,tuned);
                float wc=PI_F*hz*odt;
                g=1.f-cached_exp2(&k->filter_coeff,-1.4426950408889634f*(2.f*wc));
                float upper=clampf((tuned-8.32f)*1.53f,0.f,1.f);
                float weight=clampf((res-.50f)*5.f,0.f,1.f);
                delay_mix+=weight*(.085f-.045f*upper);
                scale+=weight*((-.065f+.055f*upper)+.01f*upper);
                kres=scale*res;
                shade=.30f+weight*(-.24f+.11f*upper);
                goto store_lp;
            }
        }
        /* All six R22 ramps below have reached exactly 1 in this region.
         * Retain evaluation order, including the resonance overshoot trim. */
        /* At full resonance there is no tracking offset, mix is zero,
         * and all six ramps are at unity. Keep the original float order. */
        if(res==1.f && oct>=5.74f){
            float top=clampf((oct-7.5f)*.4f,0.f,1.f);
            oct-=.54f-.16f+(.02f+.16f);
            scale=1.52f+(-.22f+.30f+.075f)-top*top*(.44f+.09f);
            float attenuation=top*top*(.28f+.12f);
            lift+=(.10f+.19f)-attenuation;
        }else if(oct>=7.26f && res>=.76f){
            const float strong = 1.f;
            float top = clampf((oct-7.5f)*0.4f,0,1);
            const float mid = 1.f;
            const float knee = 1.f;
            float maxres = clampf((res-0.75f)*4.0f,0,1);
            const float high = 1.f;
            float mix = high*(1.0f-maxres)*1.f*(1.0f-top);
            float offset = 0.54f - 0.16f*mid + strong*(0.02f+0.16f*mid);
            const float t = 1.f;
            const float base = 1.f;
            oct -= offset + mix*(base*(0.11f*t-0.01f)-offset);
            float target = 1.52f + strong*(-0.22f+0.30f*knee+0.075f*mid+0.30f*maxres*(1.0f-knee));
            float ref = 1.52f + base*(1.39f+t*(0.04f+0.14f*t)-1.52f);
            scale = target + mix*(ref-target) - top*top*(0.44f+0.09f*strong);
            lift += (1.0f-mix)*strong*(0.10f+0.19f*maxres) - top*top*(0.28f*res+0.12f*strong) - 0.08f*mix;
        }else if(oct>=7.26f && res<=.75f){
            /* F10. mid, knee, t and the lower mix ramp are all exactly
             * one here, independently of resonance. Keep all variable
             * factors in their original order for the glide + tracking path. */
            float strong = clampf((res-.51f)*4.2f,0.f,1.f);
            float top = clampf((oct-7.5f)*0.4f,0,1);
            const float mid = 1.f;
            const float knee = 1.f;
            const float maxres = 0.f;
            float high = clampf((res-.52f)*8.f,0.f,1.f);
            float mix = high*(1.0f-maxres)*1.f*(1.0f-top);
            float offset = 0.54f - 0.16f*mid + strong*(0.02f+0.16f*mid);
            const float t = 1.f;
            float base = clampf((res-.60f)*6.6666667f,0.f,1.f);
            oct -= offset + mix*(base*(0.11f*t-0.01f)-offset);
            float target = 1.52f + strong*(-0.22f+0.30f*knee+0.075f*mid+0.30f*maxres*(1.0f-knee));
            float ref = 1.52f + base*(1.39f+t*(0.04f+0.14f*t)-1.52f);
            scale = target + mix*(ref-target) - top*top*(0.44f+0.09f*strong);
            lift += (1.0f-mix)*strong*(0.10f+0.19f*maxres) - top*top*(0.28f*res+0.12f*strong) - 0.08f*mix;
        }else if(oct>=5.74f && oct<7.26f && res>=.76f){
            /* R60. These ramps are saturated here. Keep the t curve
             * and every term of the actual calibration in its old order. */
            const float strong = 1.f;
            const float top = 0.f;
            const float mid = 1.f;
            const float knee = 1.f;
            float maxres = clampf((res-0.75f)*4.0f,0,1);
            const float high = 1.f;
            float mix = high*(1.0f-maxres)*1.f*(1.0f-top);
            float offset = 0.54f - 0.16f*mid + strong*(0.02f+0.16f*mid);
            float t = clampf((oct-4.032f)*0.31001984f,0,1);
            const float base = 1.f;
            oct -= offset + mix*(base*(0.11f*t-0.01f)-offset);
            float target = 1.52f + strong*(-0.22f+0.30f*knee+0.075f*mid+0.30f*maxres*(1.0f-knee));
            float ref = 1.52f + base*(1.39f+t*(0.04f+0.14f*t)-1.52f);
            scale = target + mix*(ref-target) - top*top*(0.44f+0.09f*strong);
            lift += (1.0f-mix)*strong*(0.10f+0.19f*maxres) - top*top*(0.28f*res+0.12f*strong) - 0.08f*mix;
        }else{
            float strong = clampf((res - 0.51f)*4.2f,0,1);
            float top = clampf((oct-7.5f)*0.4f,0,1);
            float mid = clampf((oct-3.1f)*0.38f,0,1);
            float knee = clampf((oct-2.82f)*2.25f,0,1);
            float maxres = clampf((res-0.75f)*4.0f,0,1);
            float high = clampf((res-0.52f)*8.0f,0,1);
            float mix = high*(1.0f-maxres)*clampf((oct-3.4f)*0.65f,0,1)*(1.0f-top);
            float offset = 0.54f - 0.16f*mid + strong*(0.02f+0.16f*mid);
            float t = clampf((oct-4.032f)*0.31001984f,0,1);
            float base = clampf((res-0.60f)*6.6666667f,0,1);
            oct -= offset + mix*(base*(0.11f*t-0.01f)-offset);
            float target = 1.52f + strong*(-0.22f+0.30f*knee+0.075f*mid+0.30f*maxres*(1.0f-knee));
            float ref = 1.52f + base*(1.39f+t*(0.04f+0.14f*t)-1.52f);
            scale = target + mix*(ref-target) - top*top*(0.44f+0.09f*strong);
            lift += (1.0f-mix)*strong*(0.10f+0.19f*maxres) - top*top*(0.28f*res+0.12f*strong) - 0.08f*mix;
        }
    }
    float hz = 20.0f * cached_exp2(&k->cutoff, clampf(oct, -1.0f, 10.2f));
    hz = clampf(hz, 8.0f, 0.42f * k->osr);
    float wc = PI_F * hz * odt;
    g = 1.0f - cached_exp2(&k->filter_coeff, -1.4426950408889634f * (2.0f * wc));
    kres = scale * res;

    /* Amber R16: two real poles outside the loop, before drive.
     * Calibrated at 44.1 kHz. Keep envelope and LFO in the sample path. */
    static const float shade_by_slope[4] = {.22f,.28f,.34f,.30f};
    shade = shade_by_slope[slope & 3];

    /* end and the last shade term are zero through 9.015. */
    if(os==1 && slope==SL_24 && res==1.f && oct>7.5f && oct<=9.015f){
        float midrise=clampf((oct-7.5f)*1.23f,0.f,1.f);
        float upper=clampf((oct-8.32f)*1.53f,0.f,1.f);
        delay_mix+=.085f*midrise-.045f*upper;
        float base_trim=-.065f*midrise;
        scale+=base_trim+.055f*upper;
        kres=scale;
        shade+=-.24f*midrise+.11f*upper;
    }else if(os==1 && slope==SL_24 && res>.50f && res<=.75f && oct>7.5f && oct<=9.015f) {
        /* F10. Upper multiplier is one, end and final shade term
         * are zero. Weight is still modulated per sample. */
        float midrise=clampf((oct-7.5f)*1.23f,0.f,1.f);
        float upper=clampf((oct-8.32f)*1.53f,0.f,1.f);
        float weight=clampf((res-.50f)*5.f,0.f,1.f);
        delay_mix+=weight*(.085f*midrise-.045f*upper);
        scale+=weight*((-.065f*midrise+.055f*upper)+.01f*upper);
        kres=scale*res;
        shade+=weight*(-.24f*midrise+.11f*upper);
    }else if (os == 1 && slope == SL_24 && res > .50f && oct > 7.5f) {
        float midrise = clampf((oct-7.5f)*1.23f,0.f,1.f);
        float upper = clampf((oct-8.32f)*1.53f,0.f,1.f);
        float end = clampf((oct-9.015f)*1.98f,0.f,1.f);
        float weight = clampf((res-.50f)*5.f,0.f,1.f);
        /* Fractional delay compensates the high-frequency phase error. */
        delay_mix += weight*(.085f*midrise-.045f*upper-.12f*end);
        scale += weight*(.08f*end + (.16f-.52f*clampf((res-.82f)*7.f,0.f,1.f))*end*(1.f-end)-.065f*midrise+.055f*upper + (.01f+.02f*end)*upper*clampf((1.f-res)*4.f,0.f,1.f));
        kres = scale*res;
        shade += weight*(-.24f*midrise+.11f*upper+.075f*clampf((oct-9.52f)*2.f,0.f,1.f));
    }

store_lp:
    k->lp_key=k->c1; k->lp_oct=raw; k->lp_res=rq; k->lp_slope=slope;
    k->lp_track=P[P_KBTRACK]; k->lp_g=g; k->lp_kres=kres;
    k->lp_lift=lift; k->lp_shade=shade; k->lp_delay=delay_mix;
}

/* R33: preserve phase and all control state under load. */
/* Snapshot the end of the rendered interval, before the safety latch.
 * Keep parameter targets separate from the smoothed and modulated values. */
void ks_deadline_state(const ks_t *k, volatile unsigned *v)
{
    v[0]=(unsigned)(k->n1+1); v[1]=(unsigned)(k->n2+1);
    v[2]=flow_q(k->p[P_CUTOFF]); v[3]=flow_q(k->ps[P_CUTOFF]);
    v[4]=flow_q(k->p[P_RES]); v[5]=flow_q(k->ps[P_RES]);
    v[6]=flow_q(k->last_rq);
    v[7]=(unsigned)((clampf(k->last_raw,-32.f,32.f)+32.f)*65536.f+.5f);
    v[8]=flow_q(k->blend); v[9]=k->moving;
    v[10]=(unsigned)(clock_bpm(k)*100.f+.5f);
    v[11]=(unsigned)k->p[P_AR_PATTERN]; v[12]=(unsigned)k->p[P_AR_DIV];
    v[13]=(unsigned)k->p[P_AR_RANGE];
    v[14]=flow_q(k->ps[P_MX_O2]);
    v[15]=flow_q(clampf(k->fe.lvl,0.f,1.f));
    v[16]=(k->gate!=0) | ((k->p[P_AR_ON]>.5f)<<1) | ((unsigned)k->p[P_SLOPE]<<2);
}
void ks_peak_state(const ks_t *k, volatile unsigned *v)
{
    v[0]=(unsigned)(k->n1+1); v[1]=(unsigned)(k->n2+1);
    v[2]=flow_q(k->p[P_MX_O2]); v[3]=flow_q(k->ps[P_MX_O2]);
    v[4]=flow_q(k->ps[P_O1_WAVE]); v[5]=flow_q(k->ps[P_O2_WAVE]);
    v[6]=flow_q(k->blend); v[7]=k->smoothing_count;
    v[8]=k->moving; v[9]=(unsigned)k->p[P_AR_PATTERN];
    v[10]=(unsigned)k->p[P_AR_DIV]; v[11]=(unsigned)k->p[P_AR_RANGE];
    v[12]=(unsigned)(clock_bpm(k)*100.f+.5f);
    v[13]=(k->p[P_ON_O2]>.5f) | ((k->p[P_AR_ON]>.5f)<<1);
    v[14]=k->economy;
}
void ks_economy(ks_t *k,int enabled) { k->economy=enabled; }
void ks_render(ks_t *k, float *L, float *R, int n)
{
    const float dt = k->dt;
#if AMBER_FIXED_1X
    const int os = 1;
#else
    const int os = k->os;
#endif
    const float odt = k->odt;
    const float bpm = clock_bpm(k);
    const int run_clock = !k->midi_paused && arp_active(k) && k->nlatched != 0 &&
                          ((int)k->p[P_AR_PATTERN] != AP_SEQ || k->seq_len != 0);
    const int follow_host=run_clock && k->p[P_AR_SYNC]>.5f && k->host_playing;
    if(!run_clock){
        k->clock_quiet=k->fixed.due=0;
        if(!k->midi_paused) arp_tick(k);
    }else if(follow_host)k->clock_pending=k->clock_quiet=k->fixed.due=0;
    else clock_prepare(k,bpm);
    /* The internal scheduler has already bounded the number of samples
     * before its next edge. Consume a complete quiet span in one operation.
     * Host seeks and spans containing even one event retain the old loop. */
    int quiet_span=run_clock && !follow_host && n>0 && k->clock_quiet>=(unsigned)n;
    if(quiet_span){
        k->clock_quiet-=(unsigned)n;
        k->clock_pending+=(unsigned)n;
    }
    const float edge = k->edge;
    const float couple = k->couple;
    unsigned routes = 0;
    float g1=0, gs=0, g2=0, gn=0, gf=0, boost=1, delayed=0, scale=1, invscale=1;
    int prev_mod = 0;
    float total=0.f;
    float note1=0.f,note2=0.f,beat2=0.f,eg_scale=0.f,eg_vel=0.f,kb_offset=0.f;
    float raw=0.f,rq=0.f;
    /* While no route or smoothing can alter pitch, the glide assignment
     * has to run only at render entry and clock events. */
    const int no_glide=k->p[P_GL_ON]<.5f;
    float glide_input=0.f, glide_coeff=0.f;
    int glide_ready=0;
    const int pitch_live=follow_host || k->p[P_GL_ON]>.5f;
    /* Keep a clean bus until a route adds to it. Never skip LFO clocks,
       random draws, or cross-rate modulation based on the previous sample. */
    modsum_t ms;
    mod_route_t plan[2];
    /* Distinguish a live route from a pitch, EG amount or mixer route.
     * Destination changes always rebuild the plan before using these bits. */
    int next_smooth=k->smoothing_count ? ((SMOOTH_FRAMES-k->smooth_phase)&(SMOOTH_FRAMES-1u)) : n;
    if(n>0)k->smooth_phase=(k->smooth_phase+(unsigned)n)&(SMOOTH_FRAMES-1u);
    /* Even an unrouted LFO must preserve every increment, wrap and
     * random draw. Only defer the waveform lookup while nobody can read
     * it. Smoothing may activate a route on the next sample. */
    const int may_route=k->smoothing_count!=0;
    unsigned cross=0;
    const mod_route_t *solo=0;
    int solo_m=0;
    int mix_live=0, amount_live=0;
    float base_note1=0.f,base_note2=0.f,osc2_tune=0.f,osc2_range=0.f;
    int pitch_route=0;
    for (int i = 0; i < n; i++) {
        /* Refresh at entry, smoothing ticks and internal note events.
           The four audio-rate flow controls never set LFO rates or mixer gains. */
        int refresh = !i || i==next_smooth;
        /* One exact one-pole step per 16 frames keeps control work bounded
           while several knobs move. Oscillators and envelopes stay sample-rate. */
        if (i==next_smooth) {
            for (unsigned j = 0; j < k->smoothing_count;) {
                unsigned p = k->smoothing[j];
                float v = k->ps[p] + (k->p[p] - k->ps[p]) * k->smooth;
                k->ps[p] = v;
                if (__builtin_fabsf(k->p[p] - v) <= 0.0000054f) {
                    k->ps[p] = k->p[p];
                    k->smoothing[j] = k->smoothing[--k->smoothing_count];
                } else j++;
            }
            next_smooth=k->smoothing_count && n-i>SMOOTH_FRAMES ? i+SMOOTH_FRAMES : n;
        }
        if(k->moving) {
            if(!k->next_tick)flow_tick(k);
            float nleft=(float)(--k->next_tick);
            /* Constant addresses, unchanged end-minus-distance arithmetic.
             * flow_tick may have finished one or more controls just now. */
            unsigned moving=k->moving;
            if(moving&1u)k->ps[P_CUTOFF]=k->flow[0].end-nleft*k->flow[0].inc;
            if(moving&2u)k->ps[P_RES]=k->flow[1].end-nleft*k->flow[1].inc;
            if(moving&4u)k->ps[P_O1_WAVE]=k->flow[2].end-nleft*k->flow[2].inc;
            if(moving&8u)k->ps[P_O2_WAVE]=k->flow[3].end-nleft*k->flow[3].inc;
        }
        const float *P = k->ps;
        /* the clock */
        if (run_clock && !quiet_span) {
            if(follow_host){
                /* Retain the exact external host position including jumps. */
                k->ppq = k->host_ppq + (double)i * (double)k->host_bpm / 60.0 * (double)dt;
                int old_note=k->n1;
                arp_tick(k);
                refresh |= old_note!=k->n1;
            }else if(k->clock_quiet){
                --k->clock_quiet;
                ++k->clock_pending;
            }else{
                clock_dispatch(k);
                refresh=1;
            }
        }

        /* One step per output sample, after any arp/seq events and before DSP readers. */
        k->vels += (k->vel - k->vels) * k->velk;

        /* the mod busses */
        if (refresh) { clear_buses(&ms); pitch_route=0; mix_live=amount_live=0; }
        float rates[2]={1.f,1.f};
        float lfoval[2];
        if (refresh) for (int m = 0; m < 2; m++) {
            const float *M = &P[m ? P_MOD2 : P_MOD1];
            const float *Mi = &k->p[m ? P_MOD2 : P_MOD1];
            if ((M[M_PITCH]!=.5f || M[M_FILTER]!=.5f || M[M_AMT]!=.5f) &&
                !(M[M_MW]==1.f && k->mw==0.f)) routes |= 1u<<m;
            else routes &= ~(1u<<m);
            if(routes & (1u<<m)) {
                prepare_route(k,m,&ms,plan+m);
                float *dst=plan[m].target;
                if(M[M_PITCH]!=.5f || dst==&ms.pitch1 || dst==&ms.pitch2)
                    pitch_route=1;
                if(dst==&ms.egamt) amount_live=1;
                if(dst==&ms.o1 || dst==&ms.o2 || dst==&ms.sub || dst==&ms.noise || dst==&ms.fb)
                    mix_live=1;
            }
            if ((routes & (1u<<m)) && (int)Mi[M_DEST]==MD_LFO && M[M_AMT]!=.5f) cross |= 1u<<m;
            else cross &= ~(1u<<m);
            float hz;
            if (Mi[M_SYNC] > 0.5f) {     /* SYNC: the rate knob picks a clock division (left: slow) */
                int d = (int)(M[M_RATE] * (float)(NDV - 1) + 0.5f);
                hz = bpm / 60.0f / DIVQ[d];
            } else hz = 0.1f * cached_exp2(&k->lfo_rate[m], 9.965784284662087f * M[M_RATE]) * (Mi[M_HI] > 0.5f ? 10.0f : 1.0f);
            if (M[M_KBTRK] != 0.0f)
                hz *= cached_exp2(&k->lfo_tracking[m], ((float)k->n1 - 60.0f) / 12.0f * M[M_KBTRK] * 2.0f);
            k->lfo[m].base_hz = hz;
        }
        /* R75. With one independent LFO and no smoothed control
         * change, overwrite just its destinations. On every clock edge
         * clear_buses has already cleared unused and shared slots.
         * A PGM source can read the other LFO and stays on the full path. */
        if(refresh){
            solo=0;
            if(!may_route && !cross && (routes==1u || routes==2u)){
                solo_m=(routes==2u);
                if(!plan[solo_m].pgm)solo=plan+solo_m;
            }
        }
        /* MOD 1 -> LFO 2 RATE and MOD 2 -> LFO 1 RATE: from the values of the sample before */
        float src[2]={0.f,0.f};
        if (cross) for(int m=0;m<2;m++) if(cross & (1u<<m)){
            const mod_route_t *z=plan+m;
            src[m]=z->pgm ? pgm_source(k,m) : k->lfo[m].val;
            float f=z->mw*z->at;
            if(z->vel>0.f) f*=1.f-z->vel+z->vel*k->vels;
            rates[1-m]=ks_exp2(src[m]*f*z->amt*5.f);
        }
        for (int m = 0; m < 2; m++)
            lfo_step(k, m, k->lfo[m].base_hz * rates[m], dt);
        if(solo){
            float v=lfo_value(k,solo_m);
            if(i==n-1)lfo_value(k,1-solo_m);
            float f=solo->mw;
            if(solo->vel>0.f)f*=1.f-solo->vel+solo->vel*k->vels;
            f*=solo->at;
            v*=f;
            ms.pitch1=0.f+solo->p1*v;
            ms.pitch2=0.f+solo->p2*v;
            ms.cutoff=0.f+solo->cut*v;
            if(solo->target){
                float d=solo->amt*v*solo->scale;
                /* PD_CUTOFF and PD_O1/O2PITCH add to primary buses. */
                if(solo->target!=&ms.pitch1 && solo->target!=&ms.pitch2 &&
                   solo->target!=&ms.cutoff)*solo->target=0.f;
                *solo->target+=d;
                if(solo->both)ms.wave2=0.f+d;
            }
        }else if(routes || may_route || i==n-1){
            lfoval[0]=lfo_value(k,0);
            lfoval[1]=lfo_value(k,1);
            if(routes)add_routes(k, routes, lfoval, &ms, plan, cross, src);
        }

        float timescale = ms.egtime == 0.0f ? 1.0f : ks_exp2(ms.egtime * 3.0f);
        float fenv = env_tick(k, &k->fe, 0, dt, timescale, k->gate, refresh);
        float aenv = env_tick(k, &k->ae, 1, dt, timescale, k->gate, refresh);

        /* glide */
        if(no_glide){
            if(refresh){k->c1=k->t1;k->c2=k->t2;}
        }else if (k->p[P_GL_ON] > 0.5f && !(k->p[P_GL_GATED] > 0.5f && !k->gate)) {
            /* Both oscillators use the same LCR/EXP coefficient. LCT
             * keeps each voice's rate assigned at the note edge. The
             * cache lives only for this render, with fixed dt and type. */
            int type = (int)k->p[P_GL_TYPE];
            float control=clampf(P[P_GL_TIME] + ms.glide, 0, 1);
            if (type!=GT_LCT && (!glide_ready || control!=glide_input)) {
                float t=cached_time(&k->glide_time,control)-.0009f;
                glide_coeff = type==GT_EXP
                    ? 1.f-cached_exp2(&k->glide_curve,-1.4426950408889634f*(dt/(t*.3f+1e-5f)))
                    : (12.f/(t+1e-5f))*dt;
                glide_input=control;
                glide_ready=1;
            }
            float *c[2] = { &k->c1, &k->c2 }, tg[2] = { k->t1, k->t2 }, rr[2] = { k->r1, k->r2 };
            for (int o = 0; o < 2; o++) {
                float d = tg[o] - *c[o];
                if (d == 0.0f) continue;
                if (type == GT_EXP) *c[o] += d * glide_coeff;
                else {
                    float st = type == GT_LCR ? glide_coeff : rr[o] * dt;
                    *c[o] = __builtin_fabsf(d) <= st ? tg[o] : *c[o] + (d > 0 ? st : -st);
                }
            }
        }

        /* the pitches */
        /* R27. Reconstruct continuous pitch between DMA/MIDI updates.
         * Keep both poles live through reversals. Snap only below MIDI resolution. */
        if (k->bendv != k->bend_target || k->bend_stage != k->bend_target) {
            k->bend_stage += k->bend_k * (k->bend_target - k->bend_stage);
            k->bendv += k->bend_k * (k->bend_stage - k->bendv);
            if (__builtin_fabsf(k->bend_stage-k->bend_target)<.000012f &&
                __builtin_fabsf(k->bendv-k->bend_target)<.000012f)
                k->bendv = k->bend_stage = k->bend_target;
        }
        static const float BENDS[9] = { 0, 1, 2, 3, 4, 5, 7, 12, 24 };
        float bend = 0.f;
        if(k->bendv!=0.f) bend=k->bendv * BENDS[(int)k->p[k->bendv>=0.f ? P_BEND_UP : P_BEND_DN]];
        int bd = (int)k->p[P_BEND_DEST];
        /* each oscillator's slow analog wander: white noise smoothed twice (about 2 cents) */
        {
            const float a = 2.0f * PI_F * 0.6f * dt;
            for (int o = 0; o < 2; o++) {
                k->drift[o][0] += (rndf(&k->seed) * 7.0f - k->drift[o][0]) * a;
                k->drift[o][1] += (k->drift[o][0] - k->drift[o][1]) * a;
            }
        }
        /* A control refresh includes every internal ARP/SEQ edge.
         * Leave drift, bend and the oscillators' phases free-running. */
        /* R75. A saved bipolar centre is not necessarily exactly .5.
         * Preserve even that small pitch route. A live LFO changes only
         * the additions, never the octave, key tracking or tuning scale.
         * Glide/host and every edge still recompute the base notes. */
        if(refresh || pitch_live){
            float fine = bip(P[P_FINE]);
            float drone = k->p[P_DUO] > 0.5f && (int)k->p[P_KBCTRL] == KC_OFF;
            base_note1=k->c1+((float)(int)k->p[P_O1_OCT]-1.f)*12.f+fine;
            float base2=k->p[P_DUO]>.5f ? (drone ? 48.f : k->c2) : k->c1;
            base_note2=base2+((float)(int)k->p[P_O2_OCT]-1.f)*12.f+fine;
            osc2_tune=bip(P[P_O2_FREQ]);
            osc2_range=drone ? 36.f : 7.f;
            kb_offset=(k->c1-48.f)/12.f*P[P_KBTRACK]*2.f;
        }
        if(refresh || pitch_live || pitch_route){
            note1=base_note1+ms.pitch1;
            note2=base_note2+ms.pitch2+osc2_tune*osc2_range;
        }
        if (refresh) {
            beat2=bip(P[P_O2_BEAT])*3.5f;
            float fv=P[EF(E_VEL)];
            eg_vel=fv*fv*fv;
        }
        if (refresh || amount_live) {
            float ea=clampf(bip(P[P_EGAMT])+ms.egamt*2.f,-1,1);
            eg_scale=curve2(ea)*3.28f+ea*6.68f;
        }
        float n1=note1+k->drift[0][1]*k->drift_scale*12.f+(bd==BD_OSC1 || bd==BD_BOTH ? bend : 0);
        float n2=note2+k->drift[1][1]*k->drift_scale*12.f+(bd==BD_OSC2 || bd==BD_BOTH ? bend : 0);
        /* Only the final frequency conversion is cached. The continuous
         * pitch, glide, wander, modulation and phases never stop advancing. */
        float dt1=k->pitch_step[0], dt2=k->pitch_step[1];
        if (n1!=k->pitch_note[0] || dt1==0.f) {
            k->pitch_note[0]=n1;
            dt1=k->pitch_step[0]=clampf(440.f * ks_exp2((n1-69.f)/12.f), 1.f, .45f*k->osr) * odt;
        }
        if (n2!=k->pitch_note[1] || beat2!=k->beat_base || ms.beat!=k->beat_mod || dt2==0.f) {
            /* Beat frequency has its own modulation. Changing only additive
             * Hz must not cause a new exponential conversion. */
            if (n2!=k->pitch_note[1] || dt2==0.f) {
                k->pitch_note[1]=n2;
                k->osc2_ratio=ks_exp2((n2-69.f)/12.f);
            }
            k->beat_base=beat2; k->beat_mod=ms.beat;
            dt2=k->pitch_step[1]=clampf(440.f * k->osc2_ratio + beat2 + ms.beat, .5f, .45f*k->osr) * odt;
        }
        float w1 = clampf(P[P_O1_WAVE] + ms.wave1, 0, 1), w2 = clampf(P[P_O2_WAVE] + ms.wave2, 0, 1);

        /* the mixer's gains: 5 is unity, past it the filter's input is driven */
        #define LVL(i, v) (cached_power(&k->mix_gain[i], clampf(v, 0, 1) * 2.0f, 1.5f))
        int gain_mod = mix_live && (ms.o1 || ms.sub || ms.o2 || ms.noise || ms.fb);
        if (refresh || gain_mod || prev_mod) {
            g1 = k->p[P_ON_O1] > 0.5f ? osc1_gain(&k->mix_gain[0], clampf(P[P_MX_O1] + ms.o1,0,1)*2.f) : 0;
            gs = k->p[P_ON_SUB] > 0.5f ? sub_gain(P[P_MX_SUB] + ms.sub) : 0;
            g2 = k->p[P_ON_O2] > 0.5f ? LVL(2, P[P_MX_O2] + ms.o2) : 0;
            gn = k->p[P_ON_NOISE] > 0.5f ? LVL(3, P[P_MX_NOISE] + ms.noise) : 0;
            /* R41. Fit the gain of the closed mixer loop, independent of
             * ladder resonance. Knots 0:16:96, 104, 112, 120, 127.
             * The instantaneous linear part is solved algebraically.
             * The remaining 10% sees one sample of saturated mixer output.
             * g<1, so delayed*boost<1 even at maximum modulation. */
            float send=k->p[P_ON_FB]>.5f ? clampf(P[P_MX_FB]+ms.fb,0.f,1.f) : 0.f;
            gf=0.f;
            if (send>0.f) {
                static const float curve[11]={
                    0.00000000f, 0.08166740f, 0.18903894f, 0.30257100f, 0.42917892f,
                    0.56548978f, 0.71489817f, 0.79346198f, 0.87410746f, 0.93690427f, 0.96837722f};
                float cc=send*127.f;
                int j=cc<96.f?(int)(cc/16.f):6+(int)((cc-96.f)/8.f);
                float t=j<6?(cc-16.f*j)/16.f:(cc-96.f-8.f*(j-6))*(j==9?1.f/7.f:.125f);
                gf=curve[j]+t*(curve[j+1]-curve[j]);
                delayed=gf*.1f;
                boost=1.f/(1.f-(gf-delayed));
                scale=1.f+3.f*gf;
                invscale=1.f/scale;
            }
            total=g1+g2+gs+gn+gf;
        }
        prev_mod = gain_mod;

        /* the filter's cutoff in octaves above 20 Hz */
        /* R42. Measured at INIT with velocities 16..127. Preserve
         * zero and full velocity tracking. INIT sits at 0.5. */
        float vel_f=1.f-eg_vel*(1.f-k->vels);
        float oct=P[P_CUTOFF]*10.08f+eg_scale*fenv*vel_f+kb_offset+ms.cutoff;
        /* Tribute 37: bounded correction at high resonance for ECO, 4-pole. */
        float res = clampf(P[P_RES] + ms.res, 0, 1);
        /* R17. Only double the ladder rate in the upper 24 dB resonance
         * range. Crossfade during changes, skip inactive coefficients. */
        int slope=(int)k->p[P_SLOPE];
        raw=oct; rq=res;
        float g=0, kres=0, lift=1, shade=0, delay_mix=.5f;
        int upperMode=os==1 && slope==SL_24 && k->sr==44100.f;
        float want=upperMode && oct>(k->blend>0?8.97f:9.01f) && res>(k->blend>0?.59f:.60f) ? 1.f : 0.f;
        if (!upperMode) k->blend=0;
        if (want!=k->blend) {
            if (k->blend==0) {
                for(int j=0;j<4;j++) k->hi[j]=k->ty[j];
                k->prev1=k->hi[3]; k->prev2=k->fbz;
            } else if (k->blend==1) {
                for(int j=0;j<4;j++) { k->y[j]=k->hi[j]; k->ty[j]=tanh_f(k->y[j]); }
                k->fbz=k->prev2;
            }
            k->blend += want>0 ? .0078125f : -.0078125f;
        }
        /* Reuse only exact coefficients for 44.1 kHz ECO 24 dB.
         * raw includes key tracking, EG and all sample-rate modulation.
         * lp_g is zero on reset. The ladder states still advance every sample. */
        if (k->blend<1.f) {
            if (slope!=k->lp_slope || raw!=k->lp_oct || rq!=k->lp_res || k->c1!=k->lp_key ||
                P[P_KBTRACK]!=k->lp_track || k->lp_g==0.f)
                AM75_CALL(update_lp_coefficients)(k,raw,rq);
            g=k->lp_g; kres=k->lp_kres; lift=k->lp_lift;
            shade=k->lp_shade; delay_mix=k->lp_delay;
        }
        float drive = clampf(P[P_DRIVE] + ms.drive, 0, 1);

        /* R30: continuous gain and asymmetric transfer after the ladder.
         * Curvature depends only on instantaneous signal and drive.
         * The VCA retains unity small-signal slope. */
        if (drive != k->previous_drive) {
            static const float gains[9] = {1.f,1.172f,1.378f,1.635f,1.972f,2.396f,3.005f,3.862f,5.012f};
            float pos=drive*127.f;
            int j=(int)(pos*.0625f);
            float t=(pos-16.f*j)*(j==7 ? 1.f/15.f : .0625f);
            k->previous_drive=drive;
            k->drive_gain=gains[j]+t*(gains[j+1]-gains[j]);
            float high=clampf(2.f*drive-1.f,0.f,1.f);
            k->drive_even=.04f*drive;
            k->drive_high=.075f*high*high;
            k->drive_knee=1.f-.22f*clampf(4.f*drive,0.f,1.f)+.05f*high*high;
            k->drive_back=1.f/k->drive_knee;
        }
        float acc[MAXOS];
        for (int s = 0; s < os; s++) {
            /* OSC 1 and its wave: triangle -> saw -> square -> narrow pulse */
            float o1 = k->economy==2 ? oscillator_base(k->ph1, dt1, w1) :
                (k->economy && g1==0.f ? 0.f : AM75_CALL(osc35)(k->ph1, dt1, w1, &k->shape[0]));
            k->o1lp += (o1 - k->o1lp) * (edge * (1.0f + 0.12f * (-1.0f))); o1 = k->o1lp;
            /* the sub: a square an octave under OSC 1 (it flips each time OSC 1 wraps) */
            float subv = 0.0f;
            if (gs != 0.0f) {
                float ps = k->phs, ds = dt1 * 0.5f;
                float q = ps + 0.5f; if (q >= 1.0f) q -= 1.0f;
                subv = (ps < 0.5f ? 1.0f : -1.0f) + blep(ps, ds) - blep(q, ds);
            }
            k->ph1 += dt1;
            k->phs += dt1 * 0.5f; if (k->phs >= 1.0f) k->phs -= 1.0f;
            int wrap = 0; float frac = 0;
            if (k->ph1 >= 1.0f) { k->ph1 -= 1.0f; wrap = 1; frac = k->ph1 / dt1; }
            /* OSC 2 (HARD SYNC: it starts over when OSC 1 does) */
            float o2 = k->economy==2 ? oscillator_base(k->ph2, dt2, w2) :
                (k->economy && g2==0.f ? 0.f : AM75_CALL(osc35)(k->ph2, dt2, w2, &k->shape[1]));
            k->o2lp += (o2 - k->o2lp) * (edge * (1.0f + 0.12f * (-1.0f))); o2 = k->o2lp;
            k->ph2 += dt2;
            if (k->p[P_SYNC] > 0.5f && wrap) k->ph2 = frac * dt2;
            if (k->ph2 >= 1.0f) k->ph2 -= 1.0f;
            /* pink noise (Paul Kellet's filter on white) */
            float w = rndf(&k->seed);
            k->white = w;
            /* Keep the shared random source and modulation clock running.
             * Pause only the pink filter when its gain is exactly zero. */
            float pink=0.f;
            if(!k->economy || gn!=0.f){
                float *b = k->pk;
                b[0] = 0.99886f * b[0] + w * 0.0555179f; b[1] = 0.99332f * b[1] + w * 0.0750759f;
                b[2] = 0.96900f * b[2] + w * 0.1538520f; b[3] = 0.86650f * b[3] + w * 0.3104856f;
                b[4] = 0.55000f * b[4] + w * 0.5329522f; b[5] = -0.7616f * b[5] - w * 0.0168980f;
                pink = (b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362f) * 0.2f;
                b[6] = w * 0.115926f;
            }
            /* AC couple the sources outside the positive feedback loop. */
            float mx = o1 * g1 + subv * gs * .90f + o2 * g2 + pink * gn * 1.6f;
            k->mxhp += (mx - k->mxhp) * couple; mx -= k->mxhp;
            /* the mixer's output stage: generous headroom, then a soft, slightly asymmetric limit (a little even
               harmonic warmth, and the analog compression that makes a driven bass sit) */
            if (gf>0.f) {
                mx=(mx+delayed*k->fblp)*boost;
                mx=(tanh_f(mx*(.5f*invscale)+.07f)-.0698860f)*(2.f*scale);
            } else {
                mx=(tanh_f(mx*.5f+.07f)-.0698860f)*2.f;
            }
            k->fblp=mx;
            /* the ladder: four stages, the feedback from the fourth, the output from the stage the slope picks */
            /* R19: taper excitation independently of the resonating loop.
             * Preserve the approved fully open setting and lower resonances.
             * Both paths receive the same input during rate transitions. */
            float level=1.f;
            if(upperMode && rq>.76f && P[P_CUTOFF]<1.f) {
                /* R59. The R19 depth depends on the actual resonance and
                 * smoothed knob position, never the instantaneous EG cutoff. */
                /* Below .84 the close factor is exactly 1. Canonicalize
                 * only the cache key, never the smoothed cutoff itself. */
                float tap_key=P[P_CUTOFF]<=.84f ? .84f : P[P_CUTOFF];
                if(k->taper_rq!=rq || k->taper_cut!=tap_key){
                    float close=tap_key==.84f ? 1.f : clampf((1.f-P[P_CUTOFF])*6.4f,0.f,1.f);
                    if(k->taper_rq!=rq){
                        float depth=clampf((rq-.76f)*4.166667f,0.f,1.f);
                        k->taper_depth=depth*(1.f+.72f*(1.f-depth));
                    }
                    k->taper_weight=k->taper_depth*close;
                    k->taper_cut=tap_key; k->taper_rq=rq;
                }
                float weight=k->taper_weight;
                if(raw>=9.19f){
                    mx*=1.f-weight*.325f;
                }else if(raw>=6.45f){
                    /* body=1 and low=0 exactly. Maintain the multiply order. */
                    float band=clampf(1.f-.82f*__builtin_fabsf(raw-7.96f),0.f,1.f);
                    mx*=1.f-weight*(.325f+.084f*band);
                    level+=weight*(.155f*band);
                }else{
                    float body=clampf((raw-3.55f)*.38f,0.f,1.f);
                float band=clampf(1.f-.82f*__builtin_fabsf(raw-7.96f),0.f,1.f);
                float low=clampf((6.45f-raw)*.55f,0.f,1.f);
                mx*=1.f-weight*body*(.325f+.084f*band);
                level+=weight*(.155f*band-.093f*low);
                }
            }
            /* R21 loop headroom at low OSC1 levels. Scale the ladder excitation
             * and cancel that gain at its output. Both paths share the scale.
             * Fade to unity for silence, additional sources and INIT. */

            if (upperMode && total < 1.f && g1 < 1.f && rq > .60f) {
                float depth = clampf((1.f-total)*3.1f,0,1)
                            * clampf(g1*6.f,0,1) * clampf((rq-.60f)*6.6f,0,1);
                if (depth > 0.f) {
                    float boost = 1.f + .92f*depth;
                    mx *= boost;
                    level *= depth == 1.f ? (1.f/1.92f) : (1.f/boost);
                }
            }
            /* R31: reduce the saturation ceiling of the resonant loop
             * by scaling excitation and undoing the scale after the ladder.
             * Both rates share this scale, including the crossfade. */
            if (upperMode && rq > 89.f/127.f && raw > 5.f) {
                /* Both cutoff weights are saturated above 9.62 octaves. */
                float limit_key=raw>9.62f ? 9.62f :
                    (raw>=6.54f && raw<=8.9f ? 8.f : raw);
                if (total!=k->limit_mix || rq != k->limit_res || limit_key != k->limit_oct) {
                    /* Only the rq-dependent terms can be shared across
                     * filter envelope and cutoff updates. Valid rq > 89/127. */
                    if(rq!=k->limit_res){
                        k->limit_a=clampf((rq*127.f-89.f)*.1f,0.f,1.f);
                        k->limit_b=clampf((rq*127.f-99.f)/28.f,0.f,1.f);
                        k->limit_loss=clampf((rq*127.f-106.f)/21.f,0.f,1.f);
                    }
                    float a=k->limit_a,b=k->limit_b;
                    /* Only one ramp can be in motion at a time. Use
                     * the calibrated cache plateaux for both ramps. */
                    float ramp=1.f,high=0.f;
                    if(limit_key<6.54f)ramp=clampf((raw-5.f)*.65f,0.f,1.f);
                    else if(limit_key>8.9f)high=clampf((raw-8.9f)*1.4f,0.f,1.f);
                    if (total!=k->limit_total || !k->limit_mix_valid) {
                        float mix=clampf((total-.38f)*1.65f,0.f,1.f);
                        float trim=clampf((total-1.05f)*.85f,0.f,1.f);
                        k->limit_total=total;
                        k->limit_mix_gain=mix*(1.f-.8f*trim);
                        k->limit_mix_valid=1;
                    }
                    float w=ramp*k->limit_mix_gain;
                    float end=0.940000f+.26f*(1.f-high);
                    float start=0.860000f+.33f*(1.f-high);
                    k->limit_in=1.f+w*(start*a+(end-start)*b);
                    /* Match the last dB of fundamental loss at the top. */
                    float loss=k->limit_loss;
                    float pad=ramp*
                        ((.074f+.045f*high)*loss+.046f*(1.f-high)*a*(1.f-loss));
                    k->limit_out=(1.f-pad)/k->limit_in;
                    k->limit_mix=total; k->limit_oct=limit_key; k->limit_res=rq;
                }
                mx*=k->limit_in;
                level*=k->limit_out;
            }
            float fo=0;
            if (k->blend<1.f) {
                float fb = k->y[3] + delay_mix * (k->fbz - k->y[3]);
                k->fbz = k->y[3];
                float xin = mx * .36f;     /* (the ladder's input: warm when the mixer is pushed, not squashed) */
                /* (part of the input back in the feedback: the low end the ladder loses to resonance, partly restored) */
                float u = tanh_f(xin * (1.0f + 0.0f * kres) - 4.0f * kres * (fb - 0.0f * xin));
                k->y[0] += g * (u - k->ty[0]); k->ty[0] = tanh_f(k->y[0]);
                k->y[1] += g * (k->ty[0] - k->ty[1]); k->ty[1] = tanh_f(k->y[1]);
                k->y[2] += g * (k->ty[1] - k->ty[2]); k->ty[2] = tanh_f(k->y[2]);
                k->y[3] += g * (k->ty[2] - k->ty[3]); k->ty[3] = tanh_f(k->y[3]);
                fo = lift * k->y[slope] * (1.0f + .275f * kres) * (slope == SL_6 ? 0.85f : 1.0f);
                if (os == 1) {
                    k->shade1 = fo + shade*(k->shade1-fo);
                    k->shade2 = k->shade1 + shade*(k->shade2-k->shade1);
                    fo = k->shade2;
                }
            }
            if (k->blend>0.f) {
                /* Linear stages with a bounded nonlinear feedback input.
                 * Interpolate g and critical loop gain from the phase and
                 * magnitude of four poles with 1.5 samples of loop delay. */
                /* R18. Keep the original per-sample modulation. Reuse only
                 * identical controls, including on either side of a fade. */
                /* pos is capped at 10.6 and the last trim ends below it. */
                /* At the other end the whole bank is constant below 8.72:
                 * even the maximum .16 octave offset leaves pos below 8.9. */
                float hi_key=clampf(raw,8.72f,10.6f);
                if(hi_key!=k->hi_oct || rq!=k->hi_res || k->hi_pole==0.f) {
                    AM75_CALL(update_hi_coefficients)(k,hi_key,rq);
                }
                float ga=k->hi_pole, xin2=mx*k->hi_input;
                float sum=0;
                for(int j=0;j<2;j++){
                    float u=tanh_f(xin2-k->hi_loop*(k->hi[3]+k->prev2));
                    k->hi[0]+=ga*(u-k->hi[0]);
                    k->hi[1]+=ga*(k->hi[0]-k->hi[1]);
                    k->hi[2]+=ga*(k->hi[1]-k->hi[2]);
                    k->hi[3]+=ga*(k->hi[2]-k->hi[3]);
                    /* Binomial lowpass followed by 2:1 decimation. */
                    sum+=k->hi[3]+2.f*k->prev1+k->prev2;
                    k->prev2=k->prev1; k->prev1=k->hi[3];
                }
                float out2=sum*k->hi_output;
                fo+=k->blend*(out2-fo);
                if(k->blend==1.f) k->shade1=k->shade2=fo;
            }
            float x = fo*level;
            if (drive > 0.f) {
                x *= k->drive_gain;
                float q=x*x;
                x += q*(k->drive_even+k->drive_high*q)/(1.f+.064f*q*q);
            }
            acc[s] = x;
        }
        /* down to the output rate */
        float o;
        if (os == 1) o = acc[0];
        else {
            int m = os;
            float buf[MAXOS];
            memcpy(buf, acc, sizeof(float) * (size_t)os);
            int st = os == 8 ? 2 : os == 4 ? 1 : 0;
            while (m > 1) {
                for (int j = 0; j < m / 2; j++) buf[j] = hb_down(&k->hb[st], HB_C[st], HB_N[st], buf[2 * j], buf[2 * j + 1]);
                m /= 2; st--;
            }
            o = buf[0];
        }
        /* the DC the asymmetry leaves */
        float dc = o - k->dcx + 0.9995f * k->dcy;
        k->dcx = o; k->dcy = dc;
        /* the VCA */
        float vel_a = 1.0f - P[EA(E_VEL)] * (1.0f - k->vels);
        float amp = amp_eg_gain(aenv) * vel_a * clampf(1.0f + ms.vca, 0.0f, 2.0f);
        float vol = P[P_VOLUME];
        float vca = dc * amp * 1.15f;
        vca = (drive>0.f ? tanh_f(vca*k->drive_knee)*k->drive_back : tanh_f(vca)) / 1.15f;            /* (the VCA's own gentle ceiling) */
        float out = vca * vol * vol * 1.6f;
        L[i] = out;
        if (R) R[i] = out;
    }
    /* the host's position moves on by the block (the arp reads it per sample above) */
    if(n>0){k->last_raw=raw;k->last_rq=rq;}
    if (k->host_playing) k->host_ppq += (double)n * (double)k->host_bpm / 60.0 * (double)dt;
}

/* ----------------------------------------------------------------------- the panel --- */
int ks_notes(const ks_t *k, int *n1, int *n2)
{
    *n1 = k->n1; *n2 = k->n2;
    return k->ae.stage != ST_IDLE;
}
float ks_env(const ks_t *k, int which) { return which ? k->ae.lvl : k->fe.lvl; }
float ks_lfo(const ks_t *k, int which) { return k->lfo[which & 1].val; }

float ks_lfo_panel_rate(const ks_t *k, unsigned which, uint32_t *reset_count)
{
    const lfo_t *lfo = &k->lfo[which & 1u];
    *reset_count = lfo->reset_count;
    return lfo->base_hz;
}

/* Export the rendered arp gate without exposing mutable engine state. */
int ks_arp_notes(const ks_t *k, int *second)
{
    *second = k->arp_gate_on ? k->arp_note2 : -1;
    return k->arp_gate_on ? k->arp_note : -1;
}

float ks_lfo_panel_phase(const ks_t *k, unsigned which)
{
    return k->lfo[which & 1u].ph;
}

/* F22: read only. Same eligibility and rate as ks_render, Q8 BPM for USB. */
unsigned ks_usb_clock_rate(const ks_t *k)
{
    if (k->midi_paused || !arp_active(k) || !k->nlatched ||
        ((int)k->p[P_AR_PATTERN]==AP_SEQ && !k->seq_len)) return 0;
    return (unsigned)(clock_bpm(k)*256.f+.5f);
}
