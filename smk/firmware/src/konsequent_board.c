/* SPDX-License-Identifier: GPL-3.0-only */
#define KONSEQUENT_BOARD 1
/* R71 single core. No dual-core boot mode. */
#define APP_NAME "AMBER 37"
static void app_idle(void);
#define LCD_IDLE() app_idle()
static int lab_route(void);
#ifdef AMBER_CONTROLLER
static volatile unsigned smk_controller_active;
#define SMK_CONTROLLER_ACTIVE smk_controller_active
#endif
#define AMBER_USB_INPUT 1
#include "platform.c"
#include "konsequent/konsequent.h"
#include "konsequent/presets.h"
#include "konsequent/fx_board.h"
#include "smk_wheel.h"

#ifndef KS_MAX_QUALITY
#define KS_MAX_QUALITY Q_ECO
#endif
#define C_PANEL KC_BG
#define C_RED KC_ALERT
#define C_CREAM KC_INK
#define C_DIMT KC_DIM


#include "amber_program.h"
enum { PG_PLAY, PG_OSC, PG_MIX, PG_FILTER, PG_ENV, PG_MOD1, PG_MOD2, PG_VOICE, PG_PRESET,
       PG_CHORUS, PG_DELAY, PG_REVERB, PG_ARP, PG_GLOBAL, PG_DIAG, PG_SAVE, PG_CAL, PG_COUNT };
static unsigned bronze,host_page,ui_valid;
enum { CL_BG=KC_BG, CL_INK=KC_INK, CL_DIM=KC_DIM, CL_LINE=KC_LINE, CL_ACCENT=KC_ACCENT, CL_ALERT=KC_ALERT };
#undef KC_BG
#define KC_BG (bronze?0x10a2u:CL_BG)
#undef KC_INK
#define KC_INK (bronze?0xff9bu:CL_INK)
#undef KC_DIM
#define KC_DIM (bronze?0xd613u:CL_DIM)
#undef KC_LINE
#define KC_LINE (bronze?0x62aau:CL_LINE)
#undef KC_ACCENT
#define KC_ACCENT (bronze?0xfdc5u:CL_ACCENT)
#undef KC_ALERT
#define KC_ALERT (bronze?0xfc48u:CL_ALERT)
#if !defined(R88_SIM)
#include "smk_battery.h"
#endif
static const char *const page_name[PG_COUNT] = {
    "PERFORMANCE", "OSCILLATORS", "MIXER", "FILTER", "ENVELOPES", "MODULATION 1", "MODULATION 2", "MONO / DUO",
    "PRESETS", "CHORUS", "DELAY", "REVERB", "ARP / SEQUENCE", "GLOBAL", "DIAGNOSTICS", "SAVE FAVORITE", "CALIBRATION"
};
static const uint8_t nav[] = {PG_OSC, PG_MIX, PG_FILTER, PG_ENV, PG_MOD1, PG_MOD2, PG_VOICE, PG_PRESET};
static const uint8_t fast[] = {P_CUTOFF, P_RES, P_DRIVE, P_EGAMT, P_GL_TIME, M1(M_RATE), M1(M_AMT)};
/* There are four physical sliders, so each requested four-control group gets a bank. */
static const uint8_t faders[4][4] = {
    {P_MX_O1, P_MX_O2, P_MX_SUB, P_MX_NOISE}, {EA(E_A), EA(E_D), EA(E_S), EA(E_R)},
    {P_O1_WAVE, P_O2_WAVE, P_O2_FREQ, P_MX_FB}, {EF(E_A), EF(E_D), EF(E_S), EF(E_R)}
};
static const char *const bank_name[] = {"A MIXER", "B AMP ADSR", "C WAVE / FEEDBK", "D FILTER ADSR"};
static const char *const fx_names[KF_COUNT] = {"RATE","DEPTH","MIX","TIME","FEEDBACK","TONE","MIX","SIZE","DAMP","PRE-DELAY","MIX"};
static const char *const delay_names[] = {"1/16","1/8T","1/8","1/8D","1/4","1/4D","1/2"};
static const char name_chars[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+/";

typedef struct {
    float p[KS_NPARAM];

    uint8_t fx[KF_COUNT], mask;
    char name[17];
    kf_echo_t echo;
    uint8_t drift_cut; /* reduction in percent, zero preserves R82 and ROM pilots */
} sound_t;

typedef struct {
    uint16_t p[KS_NPARAM];
    uint8_t fx[KF_COUNT], mask;
    char name[17];
    uint8_t arc_byte; /* R11 trailing padding, ignored by sound packing. */
} saved_sound_t;
_Static_assert(sizeof(saved_sound_t)==2*KS_NPARAM+KF_COUNT+19,"R11 sound layout");
#define ARC_DEFAULT 82u

typedef struct {
    uint32_t magic, serial;
    uint8_t used, have_boot, volume, bpm, midi, pad_level;
    saved_sound_t favorites[8], boot;
    uint8_t clock_opts, clock_check; /* R86 trailing padding, same CRC window */
} storage_t;
_Static_assert(__builtin_offsetof(storage_t,clock_opts)==2426,"R86 settings");
#include "amber_trs.h"
unsigned ks_trs_snapshot(const ks_t *k);
static volatile unsigned send_clock,send_st;

static volatile unsigned trs_external,trs_stamp;

typedef struct { uint8_t status, a, b, velocity; } event_t;

#define KEQ 128u
#define KQH 32u
#define SAVE_TAG 0x314B534Bu
#define OUTPUT_LIMIT 29500
#define RENDER_BUDGET_TICKS ((HALF_FRAMES * 24000000ull / FS) * 85u / 100u)
_Static_assert(RENDER_BUDGET_TICKS >= 118000u && RENDER_BUDGET_TICKS <= 119000u, "KONSEQUENT 44.1 kHz deadline");
_Static_assert(sizeof(storage_t) <= SETTINGS_MAX, "KONSEQUENT settings exceed one sector");

static sound_t panel, published, audio;
/* Carry the pilot wheel through the ordinary reload fade, without MIDI out. */
static float mp_wheel=-1.f,mp_audio_wheel=-1.f;
static volatile unsigned mp_pickup;
static unsigned mp_arm;
/* Coalesced CC1 notification. Audio never waits on the MIDI transport. */
static volatile unsigned mw_notice;
static volatile int mp_last_mod=-1;
/* Re-arm on every recall, even a second tap of the same patch. Only
 * the local CC1 source is guarded. Pad 10 and incoming CC1 stay live. */
static struct {
    unsigned frame, count, since;
    int start[5], side, hits;
} mw_guard;
static unsigned travel=ARC_DEFAULT, learning,arc_edit;
static int travel_count;
static void turn_param(unsigned id,int step);
#ifdef AMBER_CONTROLLER
static inline int32_t clampi(int32_t v,int32_t lo,int32_t hi){return v<lo?lo:v>hi?hi:v;}
#include "smk_midi_mode.h"
#else
static smk_pw_t smk_pitch_calibration;
#endif
static storage_t storage;
static ks_t *engine;
static event_t events[KEQ], arp_out[KQH];
static volatile unsigned ev_r, ev_w, arp_r, arp_w, arp_lost;
static volatile unsigned initialized, sound_epoch, reload_epoch, recover_epoch, save_mute;
static volatile unsigned quality, volume = 36, bpm = 120, midi_ch, pad_level = 65;
enum { MUTE_NONE, MUTE_DEADLINE, MUTE_INVALID };
static volatile unsigned render_us, peak_us, late_blocks, invalid_samples, fault_muted, gain_flat;
/* Snapshot from one peak block, including interrupt time. */
static volatile unsigned peak_voice,peak_fx,peak_other,peak_mask;
static volatile unsigned peak_state[15];
/* R59. One window per applied reload, independent of lifetime peak and last late. */
static volatile unsigned patch_peak, patch_voice, patch_fx, patch_other, patch_blocks;
static volatile unsigned patch_late_base,patch_bad_base,patch_guard,patch_mask;
#ifndef AMBER_CORE_PROBE
static unsigned probe_result[10],shadow_stats[10],dual_request,dual_live,dual_locked,dual_stats[12]; /* host panel/USB fixture */
#endif
static volatile unsigned last_late[26];
static unsigned diag_detail;
static volatile int16_t wave[64];
static unsigned sound_seen, reload_seen, recover_seen;
static volatile unsigned actual_quality;
static unsigned consecutive_late;
/* R33. Latch lighter synthesis for the current sound. A missed
 * deadline additionally suspends wet processing until reload. */
static volatile unsigned load_guard;
/* Panel override only. Preset masks remain available for SAVE and recall.
 * The IRQ reads this once per block. The safety latch always wins. */
static volatile unsigned fx_dry;
static unsigned flushing, recover_dry;
static void guard_pressure(unsigned elapsed, unsigned threshold)
{
    if (!load_guard && elapsed >= threshold*FM1_TICKS_PER_US) {
        load_guard=1;
        ks_economy(engine,1);
    }
}
static void guard_reset(void)
{
    load_guard=0;
    ks_economy(engine,0);
}
static void guard_overrun(void)
{
    ks_economy(engine,2);
    if (load_guard!=2u) {
        load_guard=2;
        if(!dual_locked){kf_flush_start();flushing=1;}
    }
}
static int gain_q12, arp_midi[2] = {-1,-1};
/* LED service telemetry: min/max gap in ms, counts over 22 and under 10 ms. */
static unsigned led_stats, led_stamp, led_started;
static unsigned glide_armed,glide_stamp,glide_epoch;
static unsigned page, row, bank, enc_bank, save_slot, name_pos;
static unsigned ui_dirty = 1, input_paused, save_side;
static unsigned factory = 0, favorite = 8;
static int local_octave;
static uint8_t local_key[FM1_NKEY], local_sent[FM1_NKEY], pickup[4], fader_prev[4] = {255,255,255,255};
static char draft_name[17],replace_name[17];
static const char *message;
static unsigned notice_start;
static int incoming_pedal, physical_pedal;
enum { SEQ_PADS = 16, SEQ_TOGGLE_STEP = 0xFA, SEQ_WRITE_NOTE = 0xF9 };
static unsigned seq_playing, seq_record, ext_stamp, seq_page, seq_view, last_arp;
#include "seq_store.h"
static unsigned pr_current, replace_armed;
static unsigned seq_held_pad = SEQ_PADS, last_local_note = 60;
static uint8_t seq_pad_step[SEQ_PADS];
static uint16_t seq_pad_written;
static volatile int seq_cursor = -1;
static volatile unsigned seq_hint; /* 1 armed, 2 tie on, 3 unavailable, 4 full */
enum { SEQ_ARM = 0xF7, SEQ_LINK = 0xF6 };
static volatile unsigned ext_clock, ext_bpm = 120, recording_steps;
#include "amber_sync.h"

static unsigned limitu(int n, unsigned max)
{
    return n < 0 ? 0u : (unsigned)n > max ? max : (unsigned)n;
}

static float safe_param(unsigned id, float v)
{
    float max = ks_param_max((int)id);
    if (!(v >= 0.0f)) return KS_PARAMS[id].def;
    if (v > max) return max;
    return KS_PARAMS[id].kind == PK_CHOICE || KS_PARAMS[id].kind == PK_SWITCH ? (float)(int)(v + 0.5f) : v;
}

static unsigned perf_slot,perf_id,perf_mark,perf_active;
static void perf_show(unsigned slot,unsigned id){
    if(page!=PG_PLAY)return;
    perf_slot=slot;perf_id=id;perf_mark=fm1_ms;perf_active=1;ui_dirty=1;
}
static int perf_visible(void){
    return page==PG_PLAY && perf_active && fm1_ms-perf_mark<1700u && !fault_muted &&
           load_guard!=2u && !(message && fm1_ms-notice_start<2000u && (int32_t)(notice_start-perf_mark)>0);
}

static unsigned p8mode,p8at,sel_pending,sel_at,card_at,card_on,seq_edited;
static sound_t clean_panel;
static int clean_oct;
static unsigned fav_hold,fav_at,fav_flash,flash_at,clean_bpm,clean_arp;
/* XP in the patch is independent from the live lower row selected with HOME. */
static unsigned xp_bank,clean_xp,xp_view;
static void fav_label(char *s,unsigned i){
    memcpy(s,"FAV 01",7);s[5]+=(char)i;
}
static void clean_edit(void){
    clean_panel=panel;clean_oct=local_octave;seq_edited=0;
    clean_bpm=bpm;clean_arp=last_arp;clean_xp=xp_bank;
}
static int edited(void){
    if(local_octave!=clean_oct || bpm!=clean_bpm || last_arp!=clean_arp || xp_bank!=clean_xp)return 1;
    if(seq_edited){
        static seq_image_t check;
        song_pack(&check,engine);
        const seq_image_t *orig=recall_song<9?&songs.slot[recall_song]:&program_song;
        for(unsigned i=0;i<sizeof check;i++)
            if(check.bytes[i]!=(recall_song==9?0:orig->bytes[i]))return 1;
    }
    const unsigned char *a=(const unsigned char *)&panel,*b=(const unsigned char *)&clean_panel;
    for(unsigned i=0;i<sizeof(panel);i++)if(a[i]!=b[i])return 1;
    return 0;
}
static void publish(unsigned reload)
{
    unsigned irq = fm1__lock();
    published = panel;
    if (reload) {
        perf_active=0;
        mp_pickup=mp_arm;
        mw_notice=0;
        if(mp_pickup){
            mw_guard.frame=fm1_in.frames;
            mw_guard.count=mw_guard.hits=0;
            mw_guard.side=0;
        }
        mp_audio_wheel=mp_wheel;
        mp_wheel=-1.f;
        active_recall=recall_song;
        if(active_recall==10)program_song=staged_song;
        reload_epoch++; ev_r=ev_w;
    }
    sound_epoch++;
    fm1__unlock(irq);
    if(reload){clean_edit();fav_hold=fav_flash=card_on=0;}
    ui_dirty = 1;
}

static void say(const char *text)
{
    message = text;
    notice_start = fm1_ms;
    ui_dirty = 1;
}

static unsigned lab_owned;
static void goto_page(unsigned pg)
{
    if (pg!=PG_ARP) seq_view=0;
    lab_owned=0;
    learning=0;
    replace_armed=0;
    perf_active=0;
    glide_armed=0;
    if(pg==PG_CAL)arc_edit=travel;
    fav_hold=fav_flash=p8mode=sel_pending=card_on=0;
    page = pg;
    row = 0;
    ui_dirty = 1;
}

static void arp_emit(unsigned status, unsigned note, unsigned velocity)
{
    if (arp_w - arp_r >= KQH) {
        arp_lost = 1;
        return;
    }
    arp_out[arp_w % KQH] = (event_t){(uint8_t)status,(uint8_t)note,(uint8_t)velocity};
    RING_PUBLISH();
    arp_w++;
}

static void arp_export(void)
{
    static unsigned last_attack;
    int next[2];
    next[0]=ks_arp_notes(engine,&next[1]);
    int seq=audio.p[P_AR_PATTERN]==AP_SEQ;
    unsigned attack=ks_seq_attack(engine);
    int struck=last_attack!=attack;
    last_attack=attack;
    if (next[0]==next[1]) next[1]=-1;
    if (!struck && next[0]==arp_midi[0] && next[1]==arp_midi[1]) return;
    unsigned vel=ks_seq_velocity(engine);
    /* Legato: send the new pitch before releasing the old one. Ordinary
       strikes need off/on even when a short gate gap fell between polls. */
    for (int phase=0;phase<2;phase++) {
        int send_on=(seq && !struck) ? !phase : phase;
        int *from=send_on ? next : arp_midi;
        int *other=send_on ? arp_midi : next;
        for (int i=0;i<2;i++) {
            int n=from[i];
            if (n<0 || n>127 || (!struck && (n==other[0] || n==other[1]))) continue;
            arp_emit(send_on ? 0x90u : 0x80u,(unsigned)n,send_on ? vel : 0);
        }
    }
    arp_midi[0]=next[0];arp_midi[1]=next[1];
}

static void queue_detail(unsigned status, unsigned a, unsigned b, unsigned velocity)

{
    /* Wheel and key traffic must not fill the queue and restart a muted voice. */
    if (fault_muted != MUTE_NONE) return;
    if (ev_w - ev_r >= KEQ) {
        recover_epoch++;
        return;
    }
    if(status==SEQ_WRITE_NOTE || status==SEQ_TOGGLE_STEP || status==0xFEu || status==SEQ_ARM || status==SEQ_LINK)seq_edited=1;
    events[ev_w % KEQ] = (event_t){(uint8_t)status,(uint8_t)a,(uint8_t)b,(uint8_t)velocity};
    RING_PUBLISH();
    ev_w++;
}

static void queue_event(unsigned status, unsigned a, unsigned b)
{
    queue_detail(status,a,b,0);
}

static int seq_grid_active(void)
{
    return page==PG_ARP && seq_view && !fault_muted;
}
#include "amber_expression.h"
static unsigned seq_last_page(void) { return KS_SEQ_MAX/SEQ_PADS-1; }

static void seq_reset_pads(void)
{
    memset(seq_pad_step, 0, sizeof seq_pad_step);
    seq_pad_written = 0;
    seq_held_pad = SEQ_PADS;
}

static void show_steps(void)
{
    seq_view=1;
    goto_page(PG_ARP);
    message=0;
}
static int seq_on(void)
{
    return panel.p[P_AR_ON]>.5f && panel.p[P_AR_PATTERN]==AP_SEQ;
}
/* PLAY is the local SEQ enable switch. Only a note-on can start a phrase. */
static void playback_button(void)
{
    if(seq_record) { queue_event(0xFDu,0,0); return; }
    if(panel.p[P_AR_PATTERN]<AP_REC)last_arp=(unsigned)panel.p[P_AR_PATTERN];
    seq_playing=!seq_on();
    panel.p[P_AR_PATTERN]=AP_SEQ;
    panel.p[P_AR_ON]=seq_playing;
    publish(0);
    show_steps();
}
static void arp_button(void)
{
    /* Navigation only, even during a held sequence or recording. */
    unsigned next=page==PG_ARP && !seq_view ? (row+4u)%12u : 0u;
    seq_view=0;
    goto_page(PG_ARP);
    row=next;enc_bank=0;message=0;
}

static void process_event(event_t e)
{
    /* Raw FA/FC collide with the panel step/tie events. */
    if (e.status==0xF5u) { ks_midi_transport(engine,e.a); return; }
    switch (e.status & 0xF0u) {
    case 0x80: ks_note_off(engine, e.a); break;
    case 0x90:
        if (e.b) {
            if (audio.p[P_AR_PATTERN]==AP_REC) seq_hint=0;
            if (!ext_clock && !sync_pending) ks_midi_transport(engine,0);
            ks_note_on(engine, e.a, e.b / 127.0f);
            recording_steps = (unsigned)ks_seq_length(engine);
        } else ks_note_off(engine, e.a);
        break;
    case 0xB0: if (e.a == 1) {mw_stage=mw_base=xp_mod=e.velocity ? ((e.b<<7)+e.velocity-1u)/16383.f : e.b/127.f;xp_controls(2);} else if (e.a == 64) ks_sustain(engine, e.b != 0); break;
    case 0xD0: xp_at=e.a/127.f;xp_controls(1); break;
    case 0xE0: xp_pitch=((int)(e.a | ((unsigned)e.b << 7))-8192)/8192.f;xp_controls(12); break;
    case 0xF0:
        if (e.status == SEQ_TOGGLE_STEP || e.status == SEQ_WRITE_NOTE) {
            if (e.status == SEQ_WRITE_NOTE) ks_seq_write(engine,e.a,e.b,e.velocity);
            else ks_seq_edit(engine,e.a,e.b,1);
            recording_steps = (unsigned)ks_seq_length(engine);
        }
        if (e.status == 0xFFu) { xp_down=0; xp_at=0; ks_pressure(engine,0); ks_sustain(engine, 0); ks_all_off(engine); }
        if (e.status==SEQ_ARM && audio.p[P_AR_PATTERN]==AP_REC) {
            ks_seq_arm(engine); seq_hint=1;
        }
        if (e.status==SEQ_LINK) {
            int v=ks_seq_link(engine);
            seq_hint=v<0 ? (seq_hint==1 ? 1u : 3u) : (v ? 2u : 0u);
        }
        if (e.status == 0xFEu) { ks_all_off(engine);ks_seq_clear(engine); recording_steps = seq_hint = 0; }
        if (e.status == 0xFDu) {
            seq_hint=0; ks_seq_rest(engine);
            recording_steps = (unsigned)ks_seq_length(engine);
        }
        if (e.status == 0xFCu) {
            if (seq_hint!=1) seq_hint=0; ks_seq_tie(engine);
            recording_steps = (unsigned)ks_seq_length(engine);
        }
        break;
    }
}

static void set_engine_sound(void)
{
    if (reload_seen != reload_epoch) {
        ks_drift(engine,100u-published.drift_cut);
        ks_load_preset(engine, published.p);
        if(mp_audio_wheel>=0.f)xp_mod=mp_audio_wheel;
        xp_restore();
        song_recall(engine,active_recall);
        recording_steps=(unsigned)ks_seq_length(engine);
        seq_cursor=-1; seq_hint=0;
        if (recover_dry) {
            /* Recovery must not immediately restart the workload that
             * caused the mute. Only a new preset reenables the full path. */
            guard_overrun();
            recover_dry=0;
        } else guard_reset();
        reload_seen = reload_epoch;
        audio = published;
        sound_seen = sound_epoch;
    } else if (sound_seen != sound_epoch) {
        if(audio.drift_cut!=published.drift_cut)ks_drift(engine,100u-published.drift_cut);
        for (int i = 0; i < P_RV_ON; i++)
            if (i != P_QUALITY && audio.p[i] != published.p[i]) {
                ks_param(engine,i,published.p[i]);
            }
        audio = published;
        sound_seen = sound_epoch;
    }
}

static unsigned record_render_cost(unsigned started,unsigned voice,unsigned effects,unsigned mask,unsigned frames)
{
    unsigned ticks = fm1_ticks() - started;
    render_us = ticks / FM1_TICKS_PER_US;
    if(frames){
        patch_blocks++;
        if(ticks>patch_peak){
            patch_peak=ticks; patch_voice=voice; patch_fx=effects;
            patch_other=ticks-voice-effects; patch_guard=load_guard; patch_mask=mask;
        }
    }
    if (render_us > peak_us) {
        peak_voice=voice/FM1_TICKS_PER_US;
        peak_fx=effects/FM1_TICKS_PER_US;
        peak_other=(ticks-voice-effects)/FM1_TICKS_PER_US;
        peak_mask=mask;
        ks_peak_state(engine,peak_state);
        peak_us=render_us;
    }
    if(frames && ticks>RENDER_BUDGET_TICKS){
        /* Record every late block, even if an earlier peak was higher.
         * This branch is only taken after the deadline is already missed. */
        last_late[0]=late_blocks+1u;last_late[1]=fm1_ms;
        last_late[2]=ticks;last_late[3]=voice;last_late[4]=effects;
        last_late[5]=ticks-voice-effects;last_late[6]=mask;
        last_late[7]=load_guard;last_late[8]=frames;
        ks_deadline_state(engine,last_late+9);
    }
    return ticks;
}

#ifdef AMBER_CORE_PROBE
#include "amber_dual.h"
#endif
static void discard_late_block(int32_t *out, uint32_t n)
{
    late_blocks++;
#ifdef AMBER_CORE_PROBE
    if(dual_live && dual_stats[DC_PENDING])dual_stop(DC_ABORT);
    if(shadow_stats[0]==1)shadow_finish(6u);
#endif
    guard_overrun();
    /* R4X: preserve watchdog, mute and deadline checks. Revert to ECO
       at zero gain before the next render if HIGH missed a deadline. */
    if (actual_quality == Q_HIGH) quality = Q_ECO;
    gain_q12 = 0;
    gain_flat = 1;
    if (++consecutive_late >= 2u) fault_muted = MUTE_DEADLINE;
    memset(out, 0, n * 2u * sizeof *out);
}

/* R28: only the audio interrupt owns the pitch calibration. The timer
 * refreshes wheel[0] independently of LCD work. Publish only to MIDI out. */
static volatile unsigned local_bend = 8192u;
static void sample_local_bend(void)
{
    if (fm1_in.frames < 300u) return;
    int bend = (int)limitu(smk_pw_bend(&smk_pitch_calibration,fm1_in.wheel[0],fm1_ms) * 2 / SMK_PW_ST + 8192,16383);
    if ((unsigned)bend != local_bend) {
        xp_pitch=(bend-8192)*(1.f/8192.f);xp_controls(12);
        local_bend = (unsigned)bend;
    }
}

static void sample_local_mod(void);
static void app_audio(int32_t *out, uint32_t n)
{
    /* CPU0 audio callback is the sole owner. Keep scratch off the IRQ stack. */
    static int32_t dry[64];
    static float mono[64];
    unsigned started = fm1_ticks();
#ifdef AMBER_CONTROLLER
    if (smk_controller_active || mm_wait_release) { am_trs_block(0,started,n); memset(out,0,n*2u*sizeof(*out));return; }
#endif
    if (!initialized) return;
    if (recover_seen != recover_epoch) {
        recover_seen = recover_epoch;
        recover_dry = fault_muted!=MUTE_NONE || load_guard==2u;
        fault_muted = MUTE_NONE;
        consecutive_late = 0;
        actual_quality = Q_ECO;
        engine = ks_reset((float)FS);
        xp_down=0;xp_at=xp_mod=xp_pitch=0;
        local_bend = 8192u;
        recording_steps = 0;
        seq_cursor = -1;
        ks_param(engine, P_QUALITY, Q_ECO);
        sound_seen = sound_epoch-1u;
        reload_seen = reload_epoch-1u;
        ev_r = ev_w;
        gain_q12 = 0;
        arp_export();
    }
    if (fault_muted) {am_trs_block(0,started,n);return;}
    if (save_mute && gain_flat) {am_trs_block(0,started,n);return;}
    if (reload_seen != reload_epoch && gain_q12 == 0) {
        /* The DMA half is already zeroed. Give the preset its own silent half
           rather than charging the preset copy and the new voice to one deadline. */
        am_trs_block(send_clock==2 && !trs_external && !ext_clock && !sync_pending ? am_trs_cmd & (AM_RUN-1u) : 0, started,n);
        set_engine_sound();
        patch_peak=patch_voice=patch_fx=patch_other=patch_blocks=patch_guard=patch_mask=0;
        patch_late_base=late_blocks; patch_bad_base=invalid_samples;
        if (!flushing && !dual_locked) kf_recall(audio.mask);
        gain_flat = 1;
        return;
    }
    if (reload_seen == reload_epoch) set_engine_sound();
    if (actual_quality != quality) {
        /* Changing decimation state under a ringing note clicks. Fade to silence first. */
        if (gain_q12 == 0) {
            actual_quality = quality;
            ks_param(engine, P_QUALITY, (float)actual_quality);
        }
    }
    while (ev_r != ev_w) process_event(events[ev_r++ % KEQ]);
    sample_local_bend();
    if(reload_seen==reload_epoch)sample_local_mod();
    xp_block();
    unsigned tempo = ext_clock ? ext_bpm : bpm;
    ks_transport(engine, sync_audio(started,n), 0.0, 0);
    unsigned mode=send_clock, transport=send_st;
    if((mode || transport) && !trs_external && !ext_clock && !sync_pending){
        unsigned state=ks_trs_snapshot(engine);
        unsigned rate=(mode==2 || (mode && (state&AM_RUN))) ? state&(AM_RUN-1u) : 0;
        am_trs_block(rate | (transport ? state&AM_RUN : 0),started,n);
    }else am_trs_block(0,started,n);
    int target = save_mute || reload_seen != reload_epoch || actual_quality != quality ? 0 : (int)(volume * volume * 34u / 100u);
    gain_flat = 0;
    int wet=load_guard!=2u && !flushing && !dual_locked;
    unsigned bypass=fx_dry;
    if (wet) {
        kf_select_echo(audio.echo);
        if (bypass) kf_bypass_block(audio.fx,tempo);
        else kf_begin_block(audio.fx, audio.mask, tempo);
    }
    else if (flushing && !dual_locked && kf_flush_step()) flushing=0;
    /* R51. Share setup across quiet clock spans. Poll on the original
     * 16-frame grid around edges and near the deadline. */
    unsigned tick=fm1_ticks(),voice=0,effects=0;
    unsigned mask=wet && !bypass ? audio.mask : 0;
    const int timed=audio.p[P_AR_ON]>.5f || arp_midi[0]>=0 || arp_midi[1]>=0;
    unsigned quantum=64u;
#ifdef AMBER_CORE_PROBE
    const unsigned parallel=dual_live && n==256u && mask;
    if(shadow_stats[0]==1 && (load_guard==2u || (!dual_request && fm1_ms-shadow_started>=120000u)))
        shadow_finish(load_guard==2u?6u:5u);
#endif
    for (unsigned base=0; base<n;) {
        /* Keep the original 16-frame FX windows and MIDI export edges.
         * A proven clock gap may share setup even at the end of a block.
         * Near the deadline preserve 16-frame checkpoints. */
        unsigned count=base>=192u && (!timed || !mask) ? 16u : quantum;
        if(timed && count>16u && ((base&63u) || !ks_clock_clear(engine,count)))count=16u;
        if(count>n-base) count=n-base;
        if(xp_interp)xp_render(mono,count,base,n);
        else ks_render(engine, mono, 0, (int)count);
        for (unsigned i = 0; i < count; i++) {
            float x = mono[i];
            if (!(x >= -8.0f && x <= 8.0f)) {

#ifdef AMBER_CORE_PROBE
                if(dual_live && dual_stats[DC_PENDING])dual_stop(DC_ABORT);
                if(shadow_stats[0]==1)shadow_finish(6u);
#endif
                invalid_samples++;
                quality = Q_ECO;
                record_render_cost(started,voice+fm1_ticks()-tick,effects,mask,0);
                fault_muted = MUTE_INVALID;
                memset(out, 0, n * 2u * sizeof *out);
                return;
            }
            x *= 16000.0f;
            dry[i] = x < -25000.0f ? -25000 : x > 25000.0f ? 25000 : (int32_t)x;
            out[2u*(base+i)] = out[2u*(base+i)+1u] = dry[i];
        }
        unsigned split=fm1_ticks();
        voice+=split-tick;
#ifdef AMBER_CORE_PROBE
        if(parallel){
            unsigned end=base+count;
            if(!(end&63u)){
                unsigned err=dual_tile(out+2u*(end-64u),end,timed?16u:count);
                if(err){
                    dual_stop(err);
                    unsigned now=fm1_ticks();
                    unsigned cost=record_render_cost(started,voice,effects+now-split,mask,end);
                    if(cost>RENDER_BUDGET_TICKS)discard_late_block(out,n);
                    else {memset(out,0,n*2u*sizeof *out);gain_flat=1;gain_q12=0;}
                    return;
                }
            }
        }else
#endif
        if (wet) {
            /* Preserve the original echo interpolation windows. */
            if(timed && count>16u && !(count&15u)) {
                for(unsigned j=0;j<count;j+=16u) kf_mix(out+2u*(base+j),dry+j,16u);
            } else kf_mix(out + 2u * base, dry, count);
        }
        if (audio.p[P_AR_ON] > 0.5f || arp_midi[0] >= 0 || arp_midi[1] >= 0) arp_export();
        tick=fm1_ticks();
        effects+=tick-split;
        base+=count;
        unsigned elapsed=tick-started;
        if(elapsed>3150u*FM1_TICKS_PER_US)quantum=16u;
#ifdef AMBER_CORE_PROBE
        if(shadow_stats[0]==1){
            if(n==256u && base==64u && count>=16u && (dual_request || (timed && wet && mask)) && elapsed<=1075u*FM1_TICKS_PER_US)
                shadow_send(dry+count-16u);
            if(base==128u && shadow_pending)shadow_check();
        }
#endif
        if (timed && mask && base==64u) guard_pressure(elapsed,1040u);
        if (base==128u) guard_pressure(elapsed,2250u);
        if (base==192u) guard_pressure(elapsed,3375u);
        if (elapsed > RENDER_BUDGET_TICKS) {
            record_render_cost(started,voice,effects,mask,base);
            discard_late_block(out, n);
            return;
        }
    }
    /* Capture the post-FX waveform before the master volume and output limiter. */
    for (unsigned i = 0; i < 64; i++) wave[i] = (int16_t)out[2u*(n*i/64u)];
    if (audio.p[P_AR_PATTERN] == AP_SEQ) seq_cursor = ks_seq_pos(engine);
    else seq_cursor = -1;
    for (unsigned i = 0; i < n; i++) {
        int delta = target - gain_q12;
        gain_q12 += delta > 8 ? 8 : delta < -8 ? -8 : delta;
        for (unsigned c = 0; c < 2; c++) {
            int32_t x = (out[2u*i+c] * gain_q12) >> 12;
            out[2u*i+c] = x < -OUTPUT_LIMIT ? -OUTPUT_LIMIT : x > OUTPUT_LIMIT ? OUTPUT_LIMIT : x;
        }
    }
    gain_flat = gain_q12 == 0;
    unsigned total_ticks=record_render_cost(started,voice,effects,mask,n);
    guard_pressure(total_ticks,4500u);
    if (total_ticks > RENDER_BUDGET_TICKS) discard_late_block(out, n);
    else consecutive_late = 0;
}

static void set_param(unsigned id, float v)
{
    float value = safe_param(id, v);
    if (id == P_KB_OCT && value != panel.p[id]) queue_event(0xFFu, 0, 0);

    if (id==P_AR_PATTERN && panel.p[id]!=value) {
        seq_record=(int)value==AP_REC;
        if(seq_record)panel.p[P_AR_ON]=0;
        if(value<AP_REC)last_arp=(unsigned)value;
        if(page==PG_ARP)seq_view=value>=AP_REC;
    }
    if(id==P_AR_ON && seq_record)return;
    panel.p[id]=value;
    seq_playing=seq_on();
    publish(0);
    if(id==P_AR_PATTERN && seq_record)queue_event(SEQ_ARM,0,0);
}

static void copy_name(char *to, const char *from)
{
    unsigned i = 0;
    while (i < 16 && from[i]) { to[i] = from[i]; i++; }
    while (i < 17) to[i++] = 0;
}

static void mp_cancel(void){
    if(mp_pickup)mp_wheel=mp_last_mod<0?0.f:mp_last_mod/127.f;
    mp_arm=0;
}
/* Only called on a sound load. Slots 0..7 are favorites, 8 is boot. */
static __attribute__((noinline)) void finish_recall(unsigned fallback)
{
    xp_view=recall_song>=8u && xp_bank;
    xp_notice=0;
    memset(pickup, 0, sizeof pickup);
    seq_record=seq_view=seq_page=0;
    if(panel.p[P_AR_PATTERN]==AP_REC) { panel.p[P_AR_PATTERN]=AP_SEQ;panel.p[P_AR_ON]=0; }
    last_arp=panel.p[P_AR_PATTERN]<AP_REC?(unsigned)panel.p[P_AR_PATTERN]:fallback;
    seq_playing=seq_on();
    seq_reset_pads();
    publish(1);
}

static void factory_load(unsigned slot)
{
    static const uint8_t defaults[KF_COUNT] = {48,38,64,3,51,70,57,65,64,18,55};
    pr_current=PR_NONE;
    recall_song=9;
    local_octave=0;
    factory = slot % (unsigned)KS_NPRESETS;
    favorite = 8;
    mp_cancel();
    xp_bank=xp_down=0;
    ks_preset_values((int)factory, panel.p);
    panel.drift_cut=0;
    panel.echo=KF_ECHO_DEFAULT;
    memcpy(panel.fx, defaults, sizeof defaults);
    panel.mask = panel.p[P_RV_ON] > 0.5f ? KF_REVERB : 0;
    panel.fx[KF_REV_SIZE] = (uint8_t)(panel.p[P_RV_DECAY]*127.0f + 0.5f);
    panel.fx[KF_REV_DAMP] = (uint8_t)((1.0f-panel.p[P_RV_TONE])*127.0f + 0.5f);
    panel.fx[KF_REV_MIX] = (uint8_t)(panel.p[P_RV_MIX]*127.0f + 0.5f);
    copy_name(panel.name, KS_PRESETS[factory].name);
    finish_recall(AP_UP);
}

static void pack_sound(saved_sound_t *dest)
{
    for (unsigned i = 0; i < KS_NPARAM; i++)
        dest->p[i] = (uint16_t)(panel.p[i] / ks_param_max((int)i) * 65535.0f + 0.5f);
    memcpy(dest->fx, panel.fx, KF_COUNT);
    dest->mask = panel.mask;
    /* In a switch the high byte alone determines 0/1. R66 writes 00/FF
     * in the low byte. Leave all old offsets and the ARC byte untouched. */
    /* The high byte preserves keyboard reset. Old switches use 00 or FF
     * in the low byte. Only reductions 1..100 need a new encoding. */
    if(panel.drift_cut)dest->p[P_KBRESET]=(dest->p[P_KBRESET]&0xff00u)|panel.drift_cut;
    if(xp_bank)dest->p[P_DUO]=(dest->p[P_DUO]&0xff00u)|0x67u;
    /* R55. The feedback switch rounds from its high byte (00/FF).
     * Its spare byte stores 101ppooo, pp = last ARP, ooo = OCT + 3.
     * Old patches contain 00 or FF. Keep the echo and ARC bytes intact. */
    dest->p[P_ON_FB]=(dest->p[P_ON_FB]&0xff00u)|0xa0u|
        ((last_arp&3u)<<3)|(unsigned)(local_octave+3);
    /* R47: legacy switch words round to 0 or 1 from the high byte alone.
       Store four bytes of alternate delay settings in the redundant low
       bytes. The original sound size, CRC and sequence offsets stay fixed. */
    if(panel.echo.analog || panel.echo.free_time){
        /* 0x40 alone = free ping-pong. R53 reads this as synced ping-pong. */
        dest->mask|=(panel.echo.analog?0x80u:0u)|(panel.echo.free_time?0x40u:0u);
        dest->p[P_ON_O1]=(dest->p[P_ON_O1]&0xff00u)|panel.echo.rate;
        dest->p[P_ON_O2]=(dest->p[P_ON_O2]&0xff00u)|panel.echo.depth;
        dest->p[P_ON_SUB]=(dest->p[P_ON_SUB]&0xff00u)|panel.echo.time;
        dest->p[P_ON_NOISE]=(dest->p[P_ON_NOISE]&0xff00u)|panel.echo.shape;
    }
    if (panel.p[P_AR_PATTERN]==AP_REC) {
        dest->p[P_AR_PATTERN]=(uint16_t)(AP_SEQ/ks_param_max(P_AR_PATTERN)*65535.f+.5f);
        dest->p[P_AR_ON]=0;
    }
    /* Keep effective mod wheel (not the transient pad offset) at 7-bit
       MIDI resolution. Legacy 00/FF = no stored wheel. */
    unsigned mw=limitu((int)(xp_mod*127.f+.5f),127u);
    dest->p[P_SYNC]=(dest->p[P_SYNC]&0xff00u)|(mw+1u);
    /* Unused legacy reverb controls. R75 board FX use the dedicated fx array. */
    dest->p[P_RV_MOD]=0x7642u;dest->p[P_RV_TONE]=(uint16_t)bpm;
    copy_name(dest->name, panel.name);
}

static void unpack_sound(const saved_sound_t *src)
{
    pr_current=PR_NONE;
    mp_cancel();
    unsigned cut=src->p[P_KBRESET]&255u;
    panel.drift_cut=cut<=100u?cut:0u;
    unsigned mw=src->p[P_SYNC]&255u;
    if(mw>=1u && mw<=128u){mp_wheel=(mw-1u)/127.f;mp_arm=1;}
    xp_down=0;xp_bank=(src->p[P_DUO]&255u)==0x67u;
    recall_song=src==&storage.boot ? 8u : 10u;
    for(unsigned i=0;i<8;i++)if(src==&storage.favorites[i])recall_song=i;
    for (unsigned i = 0; i < KS_NPARAM; i++)
        panel.p[i] = safe_param(i, src->p[i] * (ks_param_max((int)i) / 65535.0f));
    for (unsigned i = 0; i < KF_COUNT; i++)
        panel.fx[i] = (uint8_t)limitu(src->fx[i],kf_max[i]);
    unsigned tag=src->p[P_ON_FB]&255u;
    int tagged=(tag&0xe0u)==0xa0u && (tag&7u)<7u;
    local_octave=tagged?(int)(tag&7u)-3:0;
    panel.mask = src->mask & 7u;
    panel.echo=KF_ECHO_DEFAULT;
    if((src->mask&0xb8u)==0x80u || (src->mask&0xf8u)==0x40u){
        panel.echo.analog=src->mask>>7;
        panel.echo.free_time=(src->mask>>6)&1u;
        panel.echo.rate=src->p[P_ON_O1]&127u;
        panel.echo.depth=src->p[P_ON_O2]&127u;
        panel.echo.time=src->p[P_ON_SUB]&127u;
        panel.echo.shape=limitu(src->p[P_ON_NOISE]&255u,5);
    }
    if(src->p[P_RV_MOD]==0x7642u && src->p[P_RV_TONE]>=40u && src->p[P_RV_TONE]<=240u)
        bpm=src->p[P_RV_TONE];
    copy_name(panel.name, src->name);
    for (unsigned i = 0; panel.name[i]; i++)
        if ((unsigned char)panel.name[i] < 32u || (unsigned char)panel.name[i] > 126u) panel.name[i] = ' ';
    finish_recall((tagged?((tag>>3)&3u):AP_UP));
}

#include "amber_mp.h"
#include "amber_bank.h"

/* Preserve R11 sector length, offsets, CRC and dual-slot rollback. */
static unsigned saved_arc(const storage_t *s)
{
    unsigned v=s->boot.arc_byte;
    return s->favorites[0].arc_byte==0xA7 && s->favorites[1].arc_byte==(v^255u) && v<=244u
        ? v+12u : ARC_DEFAULT;
}
static int valid_clock(unsigned v){
    return (v&0x88u)==0x88u && (v&0xe0u)!=0xa0u && (v&3u)!=3u && ((storage.clock_check^(v^255u))==0 || ((storage.clock_check^(v^255u))&0xc0)==0x40);
}
static const char *route_name(void){return am_dest==2?"BOTH":am_dest?"USB":"TRS";}
static unsigned route_pref(void){
    return 0x40u|notes_out|(host_out<<2)|(ignore_clock<<4)|(ignore_notes<<5);
}
static void restore_route(unsigned r){
    if((r&0xc0)!=0x40 || (r&3)==3)r=2;
    notes_out=r&3;host_out=(r>>2)&3;ignore_clock=(r>>4)&1;ignore_notes=(r>>5)&1;
}
static const char *notes_name(void){return !notes_out?"OFF":notes_out==1?"KEYS":"KEYS+SEQ";}
static void storage_read(void)
{
    pr_scan();
    static storage_t other;
    static seq_bank_t alternate;
    int a=!song_read(KONSEQUENT_STORE_AT,&storage,&songs);
    int b=!song_read(KONSEQUENT_STORE_AT+4096u,&other,&alternate);
    save_side=0;
    if (b && (!a || (int32_t)(other.serial-storage.serial)>0)) {
        storage=other; songs=alternate;save_side=1;
    }
    if (!(a || b)) {
        memset(&songs,0,sizeof songs);
        memset(&storage, 0, sizeof storage);
        storage.magic = SAVE_TAG;
        storage.volume = 36;
        storage.bpm = 120;
        storage.pad_level = 65;
    }
    unsigned opts=storage.clock_opts;
    /* R92 used 0xc8. Keep its tag as TRS and encode the other routes
       in the tag itself. Do not change the record size or CRC span. */
    /* Legacy complement means KEYS+SEQ with Host OUT disabled. Settings,
       including the new tagged bits, remain covered by the sector CRC. */
    restore_route(valid_clock(opts)?storage.clock_check^opts^255u:0);
    if(!valid_clock(opts))opts=0xc8u;
    am_dest=(opts^0xc8u)>>5;
    bronze=(opts>>4)&1u;send_clock=opts&3u;send_st=(opts>>2)&1u;
    travel = saved_arc(&storage);
    volume = limitu(storage.volume, 100);
    bpm = storage.bpm >= 40 && storage.bpm <= 240 ? storage.bpm : 120;
    midi_ch = limitu(storage.midi, 16);
    pad_level = limitu(storage.pad_level, 100);
    if (storage.have_boot == 1) {
        unpack_sound(&storage.boot);
        /* Preserve the independent boot snapshot and show its original A01
           address only while its complete program still matches. ARC uses
           the trailing byte of saved_sound_t, outside the patch. */
        if (pr_used(0) && !pr_fetch(0) &&
            !memcmp(&pr_buf.data.patch[0].sound,&storage.boot,sizeof(saved_sound_t)-1u) &&
            !memcmp(&pr_buf.data.patch[0].seq,&songs.slot[8],sizeof(seq_image_t)))
            pr_current=pr_pos=0;
    }
}

static int writable_sector(uint32_t addr)
{
    uint32_t signature;
    uint8_t bytes[128];
    if (st_read(addr+12u, &signature, sizeof signature)) return 0;
    if (signature == SAVE_TAG) return 1; /* includes interrupted saves from this firmware */
    for (unsigned pos = 0; pos < 4096; pos += sizeof bytes) {
        if (st_read(addr+pos, bytes, sizeof bytes)) return 0;
        for (unsigned i = 0; i < sizeof bytes; i++) if (bytes[i] != 255) return 0;
    }
    return 1;
}

enum { SAVE_FAV, SAVE_BOOT, SAVE_ARC, SAVE_PRESET, SAVE_THEME };
static void storage_write(unsigned mode)
{
    unsigned boot=mode==SAVE_BOOT, arc=mode==SAVE_ARC,theme=mode==SAVE_THEME;
    unsigned opts=(0xc8u^(am_dest<<5))|send_clock|(send_st<<2)|(bronze<<4);
    unsigned guard=opts^255u^route_pref();
    if(theme && storage.clock_opts==opts && storage.clock_check==guard &&
       storage.midi==midi_ch && storage.pad_level==pad_level){say("PREFS SAVED");return;}
    unsigned arc_value=page==PG_CAL?arc_edit:travel;
    if (arc && learning) { say("K5 LEFT  SET ARC"); return; }
    if (arc && arc_value==saved_arc(&storage)) { say("ARC UNCHANGED"); return; }
    if (!flash_ok) { say("FLASH UNAVAILABLE"); return; }
    unsigned next = save_side ^ 1u;
    uint32_t at = KONSEQUENT_STORE_AT + next*4096u;
    if (mode!=SAVE_PRESET && !writable_sector(at)) { say("FLASH SLOT OCCUPIED"); return; }
    save_mute = 1;
    unsigned start = fm1_ms;
    while (!gain_flat && !fault_muted && fm1_ms-start < 100u) fm1_wdt_feed();
    if (!gain_flat && !fault_muted) { save_mute = 0; say("SAVE BUSY"); return; }
    if (!arc && (fault_muted || ev_r!=ev_w || reload_seen!=reload_epoch || sound_seen!=sound_epoch)) {
        save_mute=0; say("SAVE BUSY"); return;
    }
    if(mode==SAVE_PRESET){
        int err=pr_commit(pr_pos);
        save_mute=0;
        if(err){say("BANK SAVE FAILED");return;}
        clean_edit();goto_page(PG_PLAY);say("PRESET SAVED");return;
    }
    static storage_t next_state;
    static seq_bank_t pending_songs;
    next_state=storage;
    pending_songs=songs;
    if(!arc && !theme) song_pack(&pending_songs.slot[boot?8u:save_slot],engine);
    if(boot || theme){
        next_state.clock_opts=opts;next_state.clock_check=guard;
        next_state.midi=midi_ch;next_state.pad_level=pad_level;
    }
    if(arc) {
        next_state.boot.arc_byte=(uint8_t)(arc_value-12u);
        next_state.favorites[0].arc_byte=0xA7;
        next_state.favorites[1].arc_byte=next_state.boot.arc_byte^255u;
    } else if(!theme) {
    if (boot) { pack_sound(&next_state.boot); next_state.have_boot = 1; }
    else {
        pack_sound(&next_state.favorites[save_slot]);
        copy_name(next_state.favorites[save_slot].name, draft_name);
        next_state.used |= (uint8_t)(1u << save_slot);
    }
    next_state.volume = (uint8_t)volume;
    next_state.bpm = (uint8_t)bpm;
    next_state.midi = (uint8_t)midi_ch;
    next_state.pad_level = (uint8_t)pad_level;
    }
    next_state.serial++;
    int err = song_commit(at,&next_state,&pending_songs);
    if (!err) { storage = next_state; songs=pending_songs; save_side = next; if(!arc && !theme)active_recall=recall_song=boot?8u:save_slot; }
    save_mute = 0;
    if(theme){say(err?"SAVE FAILED":"PREFS SAVED");return;}
    if (arc) { if(!err)travel=arc_value; say(err ? "SAVE FAILED" : "ARC SAVED"); return; }
    if (!err && !boot) { pr_current=PR_NONE; favorite = save_slot; copy_name(panel.name, draft_name); clean_edit(); }
    goto_page(boot ? PG_GLOBAL : PG_PLAY);
    if(!err && !boot && !pr_save){fav_flash=save_slot+1;flash_at=fm1_ms;}
    say(err ? "SAVE FAILED" : boot ? "BOOT SAVED" : "FAVORITE SAVED");
}

static unsigned out_ch(void) { return midi_ch ? midi_ch-1u : 0; }
/* Main loop only. Retry the current position if MIDI is busy. */
static void send_local_wheels(void)
{
    static unsigned last_cc;
    unsigned cc=mw_notice;
    if(cc!=last_cc && midi_send_ready()){
        if(cc)midi_send(0xB0u|out_ch(),1,cc&127u);
        last_cc=cc;
    }
    static unsigned sent = 8192u;
    unsigned v = local_bend;
    if (v != sent && midi_send_ready()) {
        midi_send(0xE0u|out_ch(),v&127u,v>>7);
        sent = v;
    }
}

/* Local keybed only. Pending release is flushed before external events. */
static unsigned pending_off, pending_start;
#include "host_notes.h"
/* Only locally generated notes enter this ledger, never received notes. */
static uint8_t route_notes[128];
static void route_note(unsigned st,unsigned n,unsigned v){
    route_notes[n&127]=(st==0x90 && v);
    midi_send(st|out_ch(),n,v);
}
static void route_release(unsigned host_only){
    if(host_only && !host_music_enabled())return;
    unsigned ch=out_ch();
    for(unsigned n=0;n<129;n++){
        if(n<128 && !route_notes[n])continue;
        unsigned a=n<128?n:64,st=(n<128?0x80:0xb0)|ch;
        if(host_only)midi_out_event((st>>4)|(st<<8)|(a<<16));
        else midi_send(st,a,0);
    }
    if(!host_only){
        memset(route_notes,0,sizeof route_notes);
        memset(local_sent,0,sizeof local_sent);
        arp_r=arp_w;
    }
}
static void send_panic(void)
{
    memset(host_note,0,sizeof host_note);
    pending_off = 0;
    recover_epoch++;
    quality = Q_ECO;
    seq_record = seq_playing = 0;
    panel.p[P_AR_PATTERN] = AP_UP;
    panel.p[P_AR_ON] = 0;
    publish(0);
    incoming_pedal = 0;
    memset(local_key, 0, sizeof local_key);
    memset(local_sent, 0, sizeof local_sent);
    arp_r = arp_w;
    for (unsigned ch = 0; ch < 16; ch++) {
        midi_send(0xB0u|ch,64,0);
        midi_send(0xB0u|ch,123,0);
        midi_send(0xB0u|ch,120,0);
    }
    say("MIDI PANIC");
}

/* R2 contact bridge: a distinct key is already moving before the old
   note is released. Wait at most 12 ms for the velocity contact. */
static int contact_pending(unsigned oldkey)
{
    for (unsigned j=0; j<FM1_NKEY; ++j)
        if (j != oldkey && (fm1_in.ks_stab[j] == 1u ||
                            (fm1_in.ks_stab[j] == 3u && !local_key[j]))) return 1;
    return 0;
}
static void flush_local_off(void)
{
    if (pending_off) {
        queue_event(0x80u, pending_off-1u, 0);
        pending_off = 0;
    }
}
static void set_param(unsigned id, float v);
#include "amber_midi.h"
static void poll_notes(void)
{
    if (pending_off && (panel.p[P_AR_ON] > .5f ||
        fm1_ticks()-pending_start >= 12000u*FM1_TICKS_PER_US)) flush_local_off();
    int32_t e;
    while ((e = smk_extkey_take()) >= 0) {
        unsigned key = (unsigned)e >> 8, vel = (unsigned)e & 127u;
        if (key >= FM1_NKEY) continue;
        unsigned note = vel ? (unsigned)(48+(int)key+12*local_octave) : local_key[key];
        if (!note) continue;
        if (vel) {
            last_local_note = note;
            if (seq_held_pad < SEQ_PADS && seq_grid_active()) {
                queue_detail(SEQ_WRITE_NOTE, seq_pad_step[seq_held_pad] - 1u, note, vel);
                seq_pad_written |= (uint16_t)(1u << seq_held_pad);
                continue;
            }
        }
        local_key[key] = (uint8_t)(vel ? note : 0);
        unsigned st = vel ? 0x90u : 0x80u;
        if (pending_off && (!vel || pending_off == note+1u)) flush_local_off();
        if (!vel && host_note[note]) { /* still held on the USB controller */ }
        else if (!vel && panel.p[P_AR_PATTERN]!=AP_REC && panel.p[P_AR_ON] <= .5f &&
            panel.p[P_DUO] <= .5f && panel.p[EA(E_MULTI)] <= .5f &&
            panel.p[EF(E_MULTI)] <= .5f && !physical_pedal && !incoming_pedal &&
            contact_pending(key)) {
            pending_off = note+1u;
            pending_start = fm1_ticks();
        } else {
            queue_event(st, note, vel);
            if (vel) flush_local_off();
        }
        if (vel) {
            local_sent[key] = notes_out && (notes_out==1 || panel.p[P_AR_ON] < 0.5f || panel.p[P_AR_PATTERN] == AP_REC);
            if (local_sent[key]) route_note(st,note,vel);
        } else if (local_sent[key]) {
            route_note(st,note,0);
            local_sent[key] = 0;
        }
    }
    uint8_t st,a,b;
    unsigned count = 0;
    if(host_drain){host_release_notes();if(host_drain)return;}
    while (count++ < 64 && midi_get(&st,&a,&b)) {
        if (st == 0xF8u) {
            trs_stamp=fm1_ms;trs_external=1;
            unsigned was_external=ext_clock;
            sync_receive(AM_RX_STAMP);
            if(was_external!=ext_clock)ui_dirty=1;
            if (sync_pending) {
                queue_event(0xF5u,sync_pending,0);
                sync_pending=0;
            }
        } else if (st==0xFAu || st==0xFBu || st==0xFCu) {
            sync_pending=st==0xFCu ? 0u : st;
            sync_armed_at=fm1_ms;
            queue_event(0xF5u,0xFCu,0);
        }
        if (st >= 0xF0u || (midi_ch && (st & 15u) != out_ch())) continue;
        a &= 127u; b &= 127u;
        if ((st & 0xF0u) != 0xF0u) flush_local_off();
        unsigned type = st & 0xF0u;
        if(host_track(type,a,b))continue;
        if(pr_midi(st,a,b))continue;
        if (type == 0xB0u && am_input(st & 15u,a,b)) continue;
        if (type == 0xB0u && a == 64) {
            incoming_pedal = b >= 64;
            queue_event(type, a, incoming_pedal || physical_pedal);
        } else if (type == 0xB0u && (a == 120 || a == 123)) queue_event(0xFFu,0,0);
        else if (type == 0x80u || type == 0x90u || type == 0xD0u || type == 0xE0u || (type == 0xB0u && a == 1))
            queue_event(type,a,b);

    }
    if (trs_external && fm1_ms-trs_stamp>500u) trs_external=0;
    if (ext_clock && fm1_ms-ext_stamp > 500u) { ext_clock=0; sync_count=0; ui_dirty=1; }
    if (sync_pending && fm1_ms-sync_armed_at>500u) sync_pending=0;
    if (arp_lost) { arp_lost = 0; send_panic(); }
    while (arp_r != arp_w && midi_send_ready()) {
        event_t ev = arp_out[arp_r++ % KQH];
        if(notes_out==2)route_note(ev.status,ev.a,ev.b);
    }
}

/* Five fresh scans give a robust reference, independent of the previous
 * patch. Do not let a single ADC outlier change the learned endpoints.
 * Require a sustained excursion in one direction, then keep normal
 * tracking until the next recall. No timer that releases on idle. */
static int mod_lo=485,mod_hi=615,mod_raw=-1;
static int mw_map(int m){
    return (int)limitu((mod_hi-m-12)*127/(mod_hi-mod_lo-12),127);
}
static void mw_learn(int m){
    if(m<mod_lo)mod_lo=m;
    if(m>mod_hi)mod_hi=m;
}
static int mw_accept(int raw){
    if(!mp_pickup){
        mw_learn(raw);
        return raw!=mod_raw;
    }
    unsigned frame=fm1_in.frames;
    if(mw_guard.frame==frame)return 0;
    mw_guard.frame=frame;
    if(mw_guard.count<5){
        unsigned i=mw_guard.count++;
        while(i && mw_guard.start[i-1]>raw){
            mw_guard.start[i]=mw_guard.start[i-1];--i;
        }
        mw_guard.start[i]=raw;
        if(mw_guard.count==5)mw_learn(mw_guard.start[2]);
        mp_last_mod=mw_map(raw);
        return 0;
    }
    mp_last_mod=mw_map(raw);
    int d=mp_last_mod-mw_map(mw_guard.start[2]);
    int side=d>=6?1:d<=-6?-1:0;
    if(!side){mw_guard.hits=0;mw_guard.side=0;return 0;}
    if(mw_guard.side!=side){
        mw_guard.side=side;mw_guard.hits=1;mw_guard.since=fm1_ms;
        return 0;
    }
    if(++mw_guard.hits<3 || fm1_ms-mw_guard.since<12u)return 0;
    mw_learn(raw);
    return 1;
}

/* One sample per DMA half, independent of LCD and CC traffic. Keep the
 * calibrated ADC fraction for synthesis, quantize only outgoing MIDI. */
static void sample_local_mod(void){
    if(fm1_in.frames<300u)return;
    int raw=fm1_in.wheel[1];
    if(!mw_accept(raw))return;
    mp_pickup=0;
    mod_raw=raw;
    mp_last_mod=mw_map(raw);
    int span=mod_hi-mod_lo-12;
    xp_mod=(float)limitu(mod_hi-raw-12,span)/(float)span;
    mw_notice=128u+(unsigned)mp_last_mod;
}
static void poll_wheels(void)
{
    static int pedal_rest = -1, pedal_candidate = -1;
    static uint32_t pedal_time;
    if (fm1_in.frames < 300u) return;
    send_local_wheels();
    unsigned raw = fm1_in.pedal;
    if (pedal_rest < 0) {
        if (raw >= 256u && raw <= 768u) return;
        int high = raw > 768u;
        if (high != pedal_candidate) { pedal_candidate = high; pedal_time = fm1_ms; }
        if (fm1_ms-pedal_time >= 100u) pedal_rest = high;
        return;
    }
    int down = pedal_rest ? raw < (physical_pedal ? 768u : 256u) : raw > (physical_pedal ? 256u : 768u);
    if (pedal_candidate != down) { pedal_candidate = down; pedal_time = fm1_ms; }
    if (down != physical_pedal && fm1_ms-pedal_time >= 12u) {
        physical_pedal = down;
        queue_event(0xB0u,64,physical_pedal || incoming_pedal);
        midi_send(0xB0u|out_ch(),64,down ? 127 : 0);
    }
}

static void poll_faders(void)
{
    for (unsigned i = 0; i < 4; i++) {
        unsigned value = fm1_in.fader[i], prev = fader_prev[i], id = faders[bank][i];
        if (value == prev) continue;
        fader_prev[i] = (uint8_t)value;
        if (prev > 127) continue;
        unsigned target = (unsigned)(panel.p[id]*127.0f + 0.5f);
        if (value+2u >= target && value <= target+2u) pickup[i] = 1;
        if ((value >= target && prev <= target) || (value <= target && prev >= target)) pickup[i] = 1;
        if (pickup[i]) set_param(id,value/127.0f);
        perf_show(8u+i,id);
    }
}

static const uint8_t osc_params[] = {P_O1_WAVE,P_O1_OCT,P_O2_WAVE,P_O2_OCT,P_O2_FREQ,P_O2_BEAT,P_SYNC,P_KBRESET,KS_NPARAM};
static const uint8_t mix_params[] = {P_MX_O1,P_MX_O2,P_MX_SUB,P_MX_NOISE,P_MX_FB,P_ON_O1,P_ON_O2,P_ON_SUB,P_ON_NOISE,P_ON_FB};
static const uint8_t filter_params[] = {P_CUTOFF,P_RES,P_DRIVE,P_EGAMT,P_KBTRACK,P_SLOPE};
static const uint8_t voice_params[] = {P_DUO,P_KBCTRL,P_PRIORITY,P_GL_ON,P_GL_TIME,P_GL_TYPE,P_GL_OSC,P_GL_GATED,P_GL_LEGATO,
                                     P_VOLUME,P_FINE,P_KB_OCT,P_BEND_UP,P_BEND_DN,P_BEND_DEST};
static const uint8_t arp_params[] = {P_AR_ON,P_AR_PATTERN,P_AR_DIV,P_AR_RANGE,P_AR_RATE,P_AR_SYNC,P_AR_GATE,P_AR_SWING,P_AR_BF,P_AR_INVERT,P_AR_LATCH};

static unsigned param_ids(unsigned pg, uint8_t *ids)
{
    switch (pg) {
    case PG_OSC: memcpy(ids,osc_params,sizeof osc_params); return sizeof osc_params;
    case PG_MIX: memcpy(ids,mix_params,sizeof mix_params); return sizeof mix_params;
    case PG_FILTER: memcpy(ids,filter_params,sizeof filter_params); return sizeof filter_params;
    case PG_VOICE: memcpy(ids,voice_params,sizeof voice_params); return sizeof voice_params;
    case PG_ARP: memcpy(ids,arp_params,sizeof arp_params); return sizeof arp_params;
    case PG_ENV:
        ; /* Place both ADSRs first. Pad the two 11-control extensions. */
        _Static_assert(E_COUNT==15 && KS_NPARAM<256,"ENV page layout");
        for(unsigned i=0;i<4;i++){ids[i]=P_AEG+i;ids[i+4]=P_FEG+i;}
        for(unsigned i=4;i<E_COUNT;i++){ids[4+i]=P_AEG+i;ids[16+i]=P_FEG+i;}
        ids[19]=KS_NPARAM;
        return 31;
    case PG_MOD1: case PG_MOD2:
        for (unsigned i = 0; i < M_COUNT; i++) ids[i] = (uint8_t)((pg == PG_MOD1 ? P_MOD1 : P_MOD2)+i);
        return M_COUNT;
    default: return 0;
    }
}

static int continuous(unsigned id)
{
    return id==P_O2_FREQ || id==P_CUTOFF || id==P_RES || id==P_DRIVE || id==P_O1_WAVE || id==P_O2_WAVE;
}
/* R26: keep preset units linear. Map calibrated physical displacement
 * to cents, inverting the same curve on entry (also after preset recall). */
static int tune_range(void){
    return panel.p[P_DUO]>.5f && (int)panel.p[P_KBCTRL]==KC_OFF ? 3600 : 700;
}
static int tune_cents(void){
    float c=(panel.p[P_O2_FREQ]*2.f-1.f)*tune_range();
    return (int)(c+(c<0?-.5f:.5f));
}
static void tune_move(int edges,int fine){
    static const float pos[]={0,128,256,512,768,1024,1536,2048,3072,4096,5120,6144,7168,8192};
    static const float cent[]={0,7.31f,14.7f,30,45,60.84f,93.4f,127.27f,200.2f,279.84f,368.4f,466.7f,576.2f,700};
    int range=tune_range();
    float v=panel.p[P_O2_FREQ]*2.f-1.f;
    float left=(float)(travel/2),right=travel-left;
    if(fine) v=(tune_cents()+edges)/(float)range;
    else {
        float c=__builtin_fabsf(v)*700.f;
        int i=1;
        while(i<13 && c>cent[i])i++;
        float x=pos[i-1]+(c-cent[i-1])*(pos[i]-pos[i-1])/(cent[i]-cent[i-1]);
        float u=(range==700?x/8192.f:__builtin_fabsf(v))*(v<0?-left:right)+edges;
        if(__builtin_fabsf(u)<.003f)u=0;
        x=__builtin_fabsf(u)*8192.f/(u<0?left:right);
        i=1;
        while(i<13 && x>pos[i])i++;
        c=cent[i-1]+(x-pos[i-1])*(cent[i]-cent[i-1])/(pos[i]-pos[i-1]);
        v=(u<0?-1.f:1.f)*(range==700?c/700.f:x/8192.f);
    }
    set_param(P_O2_FREQ,v<=-.99999f?0.f:v>=.99999f?1.f:.5f+.5f*v);
    for(unsigned i=0;i<4;i++)if(faders[bank][i]==P_O2_FREQ)pickup[i]=0;
}
/* R61. Advance to the next semitone in the direction of rotation.
 * Use completed encoder cycles only, independent of the calibrated ARC.
 * Do not quantize stored values when entering the page or loading a sound. */
static void tune_semitones(int steps)
{
    if(!steps)return;
    int c=tune_cents(), base=c/100;
    if(c%100){
        if(steps>0 && c<0)--base;
        if(steps<0 && c>0)++base;
    }
    int range=tune_range();
    int target=(base+steps)*100;
    if(target>range)target=range;
    if(target< -range)target= -range;
    tune_move(target-c,1);
}
static void turn_param(unsigned id, int step)
{
    const ks_param_t *p=&KS_PARAMS[id];
    if(id==P_O2_FREQ){tune_move(step,0);return;}
    float increment=continuous(id)?1.f/(float)travel:
        (p->kind==PK_CHOICE || p->kind==PK_SWITCH ? 1.f : .0125f);
    float v=panel.p[id]+step*increment;
    float max=ks_param_max((int)id);
    if(continuous(id)){if(v<.00001f)v=0.f;if(v>.99999f)v=1.f;}
    set_param(id,v<0.f?0.f:v>max?max:v);
    for(unsigned i=0;i<4;i++)if(faders[bank][i]==id)pickup[i]=0;
}

/* K5 Performance uses the same calibrated quadrature edges as cutoff.
 * Suppress an isolated edge at OFF. Credit it on confirmed motion so
 * batched events and slow turns cover exactly the same physical arc. */
static void play_glide(int edges){
    int on=panel.p[P_GL_ON]>.5f;
    perf_show(4,P_GL_TIME);
    if(!on){
        if(edges<=0){glide_armed=0;return;}
        if(glide_armed && glide_epoch==sound_epoch && fm1_ms-glide_stamp<=320u)edges++;
        if(edges==1){
            glide_armed=1;glide_epoch=sound_epoch;glide_stamp=fm1_ms;return;
        }
    }
    glide_armed=0;
    float v=(on?panel.p[P_GL_TIME]:0.f)+edges*(1.f/(float)travel);
    if(v<.0001f)v=0.f;
    panel.p[P_GL_ON]=v>0.f;
    set_param(P_GL_TIME,v>.99999f?1.f:v);
}
static unsigned fx_group(void) { return page - PG_CHORUS; }
static unsigned fx_first(unsigned g) { return g == 0 ? KF_CHO_RATE : g == 1 ? KF_DLY_TIME : KF_REV_SIZE; }

static void preset_next(int direction)
{
    pr_pos=limitu((int)(pr_pos/16u)+direction,7)*16u+pr_pos%16u;
    replace_armed=0;message=0;ui_dirty=1;
}
static const char *slot_name(unsigned id){
    return pr_used(id)?browser_names[id]:mp_slot(id)?mp_pilots[id-16].s.name:0;
}
static int destination_used(void){
    return pr_save?slot_name(pr_pos)!=0:(storage.used & (1u<<save_slot))!=0;
}
static void confirm_save(void){
    if(destination_used() && !replace_armed){
        if(pr_used(pr_pos) && pr_fetch(pr_pos/8u)){say("PRESET READ ERROR");return;}
        copy_name(replace_name,slot_name(pr_pos));
        replace_armed=1;message=0;ui_dirty=1;return;
    }
    replace_armed=0;
    storage_write(SAVE_PRESET);
}

static void host_toggle(void);
static void host_release(void);
static void host_close_clock(void){
    if(!uh.on)return;
    unsigned irq=fm1__lock();
#if BOARD_SMK37
    if(am_usb.run)uh_stop=1;
    am_usb=(am_reader){0};
#else
    if(am_usb_sent)uh_stop=1;
    am_usb_sent=am_usb_pending=0;
#endif
    fm1__unlock(irq);
}
static void turn(unsigned knob, int step, int edges)
{
    if(page==PG_SAVE && !pr_save)return;
    if(page==PG_DIAG && knob==0){
        if(step){diag_detail=step>0;ui_dirty=1;}
        return;
    }
    if(page==PG_CAL && learning && knob==0){
        travel_count+=edges;
        if(travel_count>1000)travel_count=1000;
        if(travel_count< -1000)travel_count= -1000;
        ui_dirty=1;return;
    }
    if(!step && (!edges || knob>=7 || page==PG_CAL || page==PG_GLOBAL || page==PG_SAVE || page==PG_PRESET ||
            (page>=PG_CHORUS && page<=PG_REVERB)))return;
    if (knob == 7) { volume = limitu((int)volume + step*2,100); perf_show(7,KS_NPARAM); ui_dirty = 1; return; }
    if (page == PG_PRESET || (page==PG_SAVE && pr_save)) {
        if(knob==3){preset_next(step);return;}
        if(knob==0){
            pr_pos=limitu((int)pr_pos+step,PR_NONE-1u);replace_armed=0;message=0;ui_dirty=1;
            if(page==PG_PRESET)pr_load(pr_pos);
            return;
        }
        if(page==PG_PRESET)return;
    }
    if (page == PG_SAVE) {
        replace_armed=0;

        if (knob == 1) name_pos = limitu((int)name_pos+step,15);
        if (knob == 2) {
            unsigned limit = sizeof name_chars-2;
            unsigned has = 0;
            for (; has < limit && name_chars[has] != draft_name[name_pos]; has++) {}
            if (!draft_name[name_pos]) has = 0;
            for (unsigned i = 0; i < name_pos; i++) if (!draft_name[i]) draft_name[i] = ' ';
            draft_name[name_pos] = name_chars[limitu((int)has+step,limit)];
        }
        ui_dirty = 1;
        return;
    }
    if (page == PG_CAL) {
        if (knob==0) arc_edit=12u+limitu((int)arc_edit-12+step,244);
        if (knob==4 && step>0 && !learning) {
            learning=1;travel_count=0;say("K1  TURN ARC");
        } else if(knob==4 && step<0 && learning){
            unsigned n=(unsigned)(travel_count<0?-travel_count:travel_count);
            if(n>=12 && n<=256){arc_edit=n;say("ARC SET");}
            else say("ARC 12-256");
            learning=0;
        }
        ui_dirty=1;return;
    }
    if (page == PG_GLOBAL) {
        if(!step)return;
        int dir=step>0?1:-1;
        if(host_page){
            if(!knob && (step>0)!=uh.want && uh.want==uh.on){
                if(uh.on){route_release(1);host_close_clock();uh_closing=fm1_ms?fm1_ms:1u;}
                host_toggle();
            }
            if(knob==1){
                ignore_clock=step>0;
                if(ignore_clock && uh.on){sync_pending=sync_count=ext_clock=0;trs_external=0;}
            }
            if(knob==2){
                ignore_notes=step<0;
                if(ignore_notes && uh.on){host_drain=128;host_release_notes();}
            }
            if(knob==3){
                unsigned dest=limitu((int)host_out+dir,3);
                if(!(dest&2) && (host_out&2))route_release(1);
                if(!(dest&1) && (host_out&1))host_close_clock();
                host_out=dest;
            }
            if(knob==4)pad_level=limitu((int)pad_level+step*3,100);
            ui_dirty=1;return;
        }
        if(knob==3){
            unsigned mode=limitu((int)notes_out+dir,2);
            if(mode!=notes_out){route_release(0);notes_out=mode;}
        }
        if (knob == 0) bpm = 40 + limitu((int)bpm-40+step,200);
        if (knob == 1) { bronze=step>0; message=0; }
        if (knob == 2) {
            unsigned next = limitu((int)midi_ch+step,16);
            if (next != midi_ch) { route_release(0);host_release();queue_event(0xFFu,0,0);midi_ch=next; }
        }

        if (knob == 4) send_clock=limitu((int)send_clock+(step>0)-(step<0),2);
        if (knob == 5) send_st=limitu((int)send_st+step,1);
        if (knob == 6) am_dest=limitu((int)am_dest+(step>0)-(step<0),2);
        ui_dirty = 1;
        return;
    }
    if (page >= PG_CHORUS && page <= PG_REVERB) {
        unsigned g = fx_group();
        if(page==PG_DELAY){
            kf_echo_t *a=&panel.echo;
            if(knob==5){
                unsigned next=step>0;
                if(next!=a->analog && a->free_time){
                    unsigned ms=kf_delay_ms(*a);
                    a->analog=next;
                    a->time=kf_nearest_time(*a,ms);
                }
                a->analog=next;row=0;message=0;publish(0);return;
            }
            if(!row && knob==6){
                a->free_time=step>0;message=0;publish(0);return;
            }
            if(a->analog && knob==6){
                a->depth=limitu((int)a->depth+step*2,127);message=0;publish(0);return;
            }
            if(a->analog && row){
                if(knob==0)a->rate=limitu((int)a->rate+step,127);
                if(knob==1)a->depth=limitu((int)a->depth+step*2,127);
                if(knob==2)a->shape=limitu((int)a->shape+step,5);
                if(knob==3)a->free_time=step>0;
                publish(0);return;
            }
            if(a->free_time && knob==1){
                a->time=limitu((int)a->time+step,127);publish(0);return;
            }
        }
        if (knob == 0) panel.mask = step > 0 ? panel.mask | (1u << g) : panel.mask & ~(1u << g);
        if (knob > 0 && knob <= (g ? 4u : 3u)) {
            unsigned i = fx_first(g)+knob-1;
            panel.fx[i] = (uint8_t)limitu((int)panel.fx[i]+step*(i == KF_DLY_TIME ? 1 : 2),kf_max[i]);
        }
        publish(0);
        return;
    }
    uint8_t ids[32];
    unsigned count = param_ids(page, ids);
    if(page==PG_OSC && !enc_bank){
        if(knob==5 && edges){row=4;tune_move(edges,1);ui_dirty=1;return;}
        if(row==8 && knob==0){
            if(step){panel.drift_cut=limitu((int)panel.drift_cut-step,100);publish(0);}
            return;
        }
        if(row==4 && knob==0){tune_semitones(step);return;}
        if(row==4 && knob==6 && edges){tune_move(edges,0);return;}
    }
    if(page==PG_PLAY || (enc_bank && count) || (knob<4 && row+knob<count)){
        unsigned id=page==PG_PLAY || (enc_bank && count) ? fast[knob]:ids[row+knob];
        if(id==KS_NPARAM)return;
        if(page==PG_PLAY && id==P_GL_TIME){if(edges)play_glide(edges);return;}
        if(page==PG_ARP && !seq_view && !enc_bank && (id==P_AR_ON || id==P_AR_PATTERN)){
            if(!step || seq_record)return;
            if(id==P_AR_ON){
                if(panel.p[P_AR_PATTERN]>=AP_REC){
                    if(step<0)return;
                    panel.p[P_AR_PATTERN]=last_arp;
                }
                set_param(P_AR_ON,step>0);
            }else{
                int pattern=panel.p[P_AR_PATTERN]>=AP_REC?(int)last_arp:(int)panel.p[P_AR_PATTERN];
                set_param(P_AR_PATTERN,limitu(pattern+step,AP_RANDOM));
            }
            return;
        }
        int movement=continuous(id)?edges:step;
        if(movement){turn_param(id,movement);perf_show(knob,id);}
    }
    else if (count && knob == 4) {
        row = limitu((int)row+step*4,((count-1u)/4u)*4u);
        ui_dirty = 1;
    }
}

/* Defer navigation until key-up. A hold takes effect while still down
 * and consumes its own release, including a late release after a busy poll. */
static void fx_button(unsigned pressed,unsigned released)
{
    enum { FX_IDLE, FX_PENDING, FX_HELD };
    static unsigned state,down_at;
    if(pressed & (1u<<BTN_FX)){state=FX_PENDING;down_at=fm1_ms;}
    if(state==FX_PENDING && fm1_ms-down_at>=700u){
        state=FX_HELD;
        fx_dry=1;
        say(load_guard==2u?"DSP BYPASS / RELOAD":"FX DRY");
    }
    if(released & (1u<<BTN_FX)){
        if(state==FX_PENDING){
            if(fx_dry){
                fx_dry=0;
                say(load_guard==2u?"DSP BYPASS / RELOAD":panel.mask?"FX RESTORED":"FX OFF IN PATCH");
            }else{
                message=0;
                goto_page(page>=PG_CHORUS && page<PG_REVERB?page+1u:PG_CHORUS);
            }
        }
        state=FX_IDLE;
    }
}

static void browser(void){
    message=0;
    if(pr_current<PR_NONE)pr_pos=pr_current;
    goto_page(PG_PRESET);
}
static void play_next(int inc){
    if(seq_record || fault_muted || save_mute)return;
    /* One address per press, including empty slots. Both arrows leave a favorite at A01. */
    unsigned id=pr_current<PR_NONE?(pr_current+inc)&127u:(favorite<8 || inc>0?0u:127u);
    if(pr_used(id)||mp_slot(id)){
        pr_load(id);
        if(pr_current!=id)return;
    }else{
        factory_load(0);
        pr_pos=pr_current=id;
    }
    message=0;card_on=1;card_at=fm1_ms;xp_notice=0;
}
#include "host94.h"
static void panel_buttons(unsigned pressed, unsigned released)
{
    unsigned held = fm1_in.buttons;
    xp_buttons(&pressed,released);
    fx_button(pressed,released);
    /* While muted, PLAY is recovery even on a storage page. */
    if (fault_muted && (pressed & (1u<<BTN_PLAY))) {
        send_panic();
        goto_page(PG_DIAG);
        say("RECOVER / FX OFF");
        return;
    }
    if ((held & ((1u<<BTN_GLO)|(1u<<BTN_PLAY))) == ((1u<<BTN_GLO)|(1u<<BTN_PLAY)) &&
        (pressed & ((1u<<BTN_GLO)|(1u<<BTN_PLAY)))) { send_panic(); return; }
    if(page==PG_SAVE && !pr_save){
        if(pressed&((1u<<BTN_HOME)|(1u<<BTN_SEL)|(1u<<BTN_SAVE))){message=0;goto_page(PG_PLAY);}
        else if(pressed==(1u<<BTN_PLAY))storage_write(SAVE_FAV);
        return;
    }
    if (pressed & (1u<<BTN_HOME)) {
        if(page==PG_PLAY && !fault_muted){
            xp_view^=1u;
            xp_down=xp_notice=0;
            message=0;
        }
        goto_page(PG_PLAY);
    }
    if (pressed & (1u<<BTN_EDIT)) goto_page(PG_OSC);
    if (pressed & (1u<<BTN_ENV)) { enc_bank=0; goto_page(PG_ENV); }
    if (pressed & (1u<<BTN_LFO)) goto_page(page == PG_MOD1 ? PG_MOD2 : PG_MOD1);
    if (pressed & (1u<<BTN_GLO)){host_page=page==PG_GLOBAL && !host_page;goto_page(PG_GLOBAL);ui_valid=0;}
    if (pressed & (1u<<BTN_SEQ)) show_steps();
    if (pressed & (1u<<BTN_ARP)) arp_button();
    if (pressed & (1u<<BTN_PLAY)) {
        if (page == PG_CAL) storage_write(SAVE_ARC);
        else if(page==PG_GLOBAL) storage_write(SAVE_THEME);
        else if (page == PG_SAVE) confirm_save();
        else playback_button();
    }
    static unsigned rec_start;
    if (pressed & (1u<<BTN_REC)) rec_start = fm1_ms;
    if (released & (1u<<BTN_REC)) {
        if (fm1_ms-rec_start >= 700u) {
            queue_event(0xFEu,0,0);
            seq_record = 0;
            say("SEQUENCE CLEARED");
        } else {
            seq_record ^= 1u;
            if (seq_record) queue_event(SEQ_ARM,0,0);
        }
        seq_playing = 0;
        panel.p[P_AR_PATTERN] = seq_record ? AP_REC : AP_SEQ;
        panel.p[P_AR_ON] = 0;
        publish(0);
        seq_view=1;
        if(seq_record) {seq_page=0;message=0;}
        goto_page(PG_ARP);
    }
    if (pressed & (1u<<BTN_SAVE)) {
        if (page == PG_CAL) say("PLAY SAVE ARC");
        else if (page == PG_GLOBAL) storage_write(SAVE_BOOT);
        else if (page == PG_SAVE) goto_page(PG_PLAY);
        else {
            message=0;pr_save=1;
            if(pr_current<PR_NONE)pr_pos=pr_current;
            name_pos = 0; copy_name(draft_name, panel.name); goto_page(PG_SAVE); }
    }
    if (pressed & (1u<<BTN_SEL)) {
        if (page == PG_PRESET) {sel_pending=1;sel_at=fm1_ms;}
        else if (page == PG_SAVE) { message=0;goto_page(PG_PLAY); }
        else if (page==PG_ARP && seq_record) queue_event(SEQ_LINK,0,0);
        else if (page==PG_ARP) {
            set_param(P_AR_LATCH,1.f-panel.p[P_AR_LATCH]);message=0;
        }
        else browser();
    }
    if(sel_pending && page==PG_PRESET){
        if(fm1_ms-sel_at>=800u){factory_load(0);goto_page(PG_PLAY);say("INIT");}
        else if(released&(1u<<BTN_SEL))goto_page(PG_PLAY);
    }
    if (pressed & (1u<<BTN_KNOB_BANK)) {
        if(page==PG_GLOBAL)return;
        enc_bank ^= 1u; ui_dirty = 1;
    }
    if (pressed & (1u<<BTN_FADER_BANK)) {
        perf_active=0;bank = (bank+1u)%4u;
        memset(pickup,0,sizeof pickup);
        memset(fader_prev,255,sizeof fader_prev);
        ui_dirty = 1;
    }
    /* Service menu: both arrows must be held together from GLOBAL.
       Only button edges arm the timer. Never use a blocking delay. */
    static unsigned service_start;
    const unsigned arrows=(1u<<BTN_LEFT)|(1u<<BTN_RIGHT);
    if(page==PG_GLOBAL && held==arrows){
        if(pressed&arrows)service_start=fm1_ms;
        else if(service_start && fm1_ms-service_start>=1000u){
            diag_detail=0;message=0;goto_page(PG_DIAG);
        }
        return;
    }
    service_start=0;
    if (pressed & ((1u<<BTN_LEFT)|(1u<<BTN_RIGHT))) {
        int inc = pressed & (1u<<BTN_LEFT) ? -1 : 1;
        if(page==PG_PLAY){
            if(pressed==(1u<<BTN_LEFT)||pressed==(1u<<BTN_RIGHT))play_next(inc);
        }else if(page==PG_DIAG && inc>0){
            goto_page(PG_CAL);message=0;
        }else if(page==PG_CAL && inc<0){
            goto_page(PG_DIAG);message=0;
        }else if (seq_grid_active()) {
            seq_page = limitu((int)seq_page + inc, seq_last_page());
            ui_dirty = 1;
        } else if(page==PG_DELAY && panel.echo.analog){
            row=inc>0?1u:0u;ui_dirty=1;message=0;
        } else if(page==PG_PRESET){if(pressed==(1u<<BTN_LEFT)||pressed==(1u<<BTN_RIGHT))turn(0,inc,0);}
        else if(page==PG_SAVE && pr_save) preset_next(inc);
        else {
            uint8_t ids[32];
            unsigned count = param_ids(page,ids);
            if (count) row = limitu((int)row+4*inc,((count-1u)/4u)*4u);
            ui_dirty = 1;
        }
    }
    if (pressed & (1u<<BTN_OCT_DOWN) && local_octave > -3) { local_octave--; ui_dirty = 1; }
    if (pressed & (1u<<BTN_OCT_UP) && local_octave < 3) { local_octave++; ui_dirty = 1; }
}

static void seq_pad_event(unsigned pad, int pressed)
{
    const unsigned bit = 1u << pad;
    if (seq_record || reload_epoch!=reload_seen) { seq_reset_pads();return; }
    if (pressed) {
        unsigned current_page = limitu((int)seq_page, seq_last_page());
        seq_pad_step[pad] = (uint8_t)(current_page * SEQ_PADS + pad + 1u);
        seq_pad_written &= (uint16_t)~bit;
        seq_held_pad = pad;
    } else if (seq_pad_step[pad]) {
        if (!(seq_pad_written & bit))
            queue_event(SEQ_TOGGLE_STEP, seq_pad_step[pad] - 1u, last_local_note);
        seq_pad_step[pad] = 0;
        seq_pad_written &= (uint16_t)~bit;
        if (seq_held_pad == pad) {
            seq_held_pad = SEQ_PADS;
            for (unsigned i = 0; i < SEQ_PADS; i++)
                if (seq_pad_step[i]) seq_held_pad = i;
        }
    }
}

static void pad8_time(void){
    if(p8mode && fm1_ms-p8at>=250u)browser();
}
static void pad_poll(void)
{
    int32_t e;
    pad8_time();
    if(xp_live() || seq_record || fault_muted)fav_hold=0;
    if(fav_hold && fm1_ms-fav_at>=800u){
        save_slot=fav_hold-1;pr_save=0;message=0;
        copy_name(draft_name,panel.name);goto_page(PG_SAVE);
    }
    int grid = seq_grid_active();
    if(!xp_live())xp_down=0;
    if ((!grid || seq_record) && seq_held_pad < SEQ_PADS) seq_reset_pads();
    while ((e = smk_pad_take()) >= 0) {
        unsigned p = (unsigned)e >> 8;
        int pressed = (e & 127) != 0;
        if (seq_grid_active() && p < SEQ_PADS) {
            seq_pad_event(p, pressed);
            continue;
        }
        if(page==PG_SAVE && !pr_save)continue;
        if(p>=8 && p<16 && page!=PG_PRESET && page!=PG_SAVE && !xp_live()){
            if(pressed){
                fav_hold=seq_record||fault_muted?0:p-7;
                fav_at=fm1_ms;
            }else if(fav_hold==p-7){
                fav_hold=0;
                if(storage.used & (1u<<(p-8))){
                    unpack_sound(&storage.favorites[p-8]);
                    favorite=p-8;message=0;goto_page(PG_PLAY);
                }else say("EMPTY FAVORITE");
            }
            continue;
        }
        if(p==7 && page!=PG_SAVE && page!=PG_PRESET){
            p8mode=pressed;
            if(pressed)p8at=fm1_ms;
            continue;
        }
        if(p>=8 && p<16 && xp_live()){xp_pad(p-8,pressed);continue;}
        if (!pressed) continue;
        if(p<16 && (page==PG_PRESET || (page==PG_SAVE && pr_save))){
            p8mode=0;pr_pos=pr_pos/16u*16u+p;replace_armed=0;message=0;ui_dirty=1;
            if(page==PG_PRESET)pr_load(pr_pos);
            continue;
        }
        if (p < 8) {
            if(page!=PG_SAVE){
                if(page==nav[p]){
                    uint8_t ids[32];
                    unsigned count=param_ids(page,ids);
                    row=row+4u<count ? row+4u : 0u;
                    message=0;ui_dirty=1;
                }else goto_page(nav[p]);
            }
            continue;
        }
    }
}

#include "amber_librarian.h"
#include "amber_lab.h"

static void cv_label(int x,int y,const char *text,uint16_t ink)
{
    cv_lcd_text_on(x,y,text,ink,KC_BG);
}

static void draw_value(unsigned idx,const char *label,const char *value,unsigned use)
{
    int y = page==PG_GLOBAL ? 1+(int)idx*20 : 9+(int)idx*25;
    cv_label(14,y,label,KC_DIM);
    int w = lcd_text_width(value);
    cv_label(w > 180 ? 8 : 225-w,y,value,use ? KC_ACCENT : KC_INK);
    cv_rect(14,y+19,211,1,KC_LINE);
}

static void numeric(char *b, unsigned value)
{
    fmt_int(b,(int32_t)value);
}

/* Display only. Hide clock jitter and preserve the local tempo for fallback. */
static void tempo_label(char *v){
    if(ext_clock)memcpy(v,"EXT",4);
    else numeric(v,bpm);
}

/* Performance overlay uses the footer only. Values are from panel state,
 * including pickup targets, never the unlatched physical position. */
/* Foreground only. The audio callback already publishes cursor, hint and
 * length. Refresh the 24-line strip independently of the 10 Hz scope. */
static unsigned strip_draw_time,strip_last;
static int seq_strip_active(void){
    return page==PG_PLAY && (seq_record || seq_on()) && !fault_muted && load_guard!=2u;
}
static unsigned seq_strip_state(void){
    unsigned irq=fm1__lock();
    int cursor=seq_cursor;
    unsigned len=recording_steps,hint=seq_hint;
    fm1__unlock(irq);
    unsigned pos=cursor>=0 && (unsigned)cursor<len ? (unsigned)cursor+1u : 0u;
    return pos | (len<<8) | (hint<<16) | (seq_record<<20) |
           ((unsigned)(panel.p[P_AR_LATCH]>.5f)<<21);
}
static void seq_strip_draw(int y,unsigned state){
    unsigned pos=state&255u,len=(state>>8)&255u,hint=(state>>16)&15u;
    int rec=(state>>20)&1, lat=(state>>21)&1;
    char v[12];
    cv_rect(12,y,216,24,KC_ACCENT);
    cv_lcd_text_on(19,y+4,rec?"SEQ REC":"SEQ ON",KC_BG,KC_ACCENT);
    if(rec){
        for(int i=-5;i<=5;i++){
            int r=(i==5||i==-5)?2:(i==4||i==-4)?3:(i==3||i==-3)?4:5;
            cv_rect(88-r,y+12+i,2*r+1,1,KC_BG);
        }
    }else if(!pos){
        cv_rect(83,y+6,4,12,KC_BG);cv_rect(90,y+6,4,12,KC_BG);
    }else{
        for(int i=0;i<10;i++){
            int r=6-(i*6/10);
            cv_rect(84+i,y+12-r,1,2*r,KC_BG);
        }
    }
    const char *mode=rec?(hint==1?"ARMED":len==KS_SEQ_MAX?"FULL":hint==2?"TIE":hint==3?"NOTE?":"STEP"):
                     !len?"EMPTY":lat?"LATCH":pos?"RUN":"READY";
    cv_lcd_text_on(106,y+4,mode,KC_BG,KC_ACCENT);
    cv_rect(161,y+5,1,14,KC_LINE);
    if(rec){pos=hint==1?0:len;len=KS_SEQ_MAX;}
    if(len){
        numeric(v,pos?pos:(rec?0:1));
        cv_lcd_text_on(195-lcd_text_width(v),y+4,v,KC_BG,KC_ACCENT);
        cv_lcd_text_on(195,y+4,"/",KC_BG,KC_ACCENT);
        numeric(v,len);cv_lcd_text_on(203,y+4,v,KC_BG,KC_ACCENT);
    }else cv_lcd_text_on(179,y+4,"--/--",KC_BG,KC_ACCENT);
    strip_last=state;strip_draw_time=fm1_ms;
}
/* Foreground only. SPI1 is shared. Do not switch pins during LCD DMA.
 * Measure actual service gaps AFTER waiting for the previous DMA. No
 * phase catch-up bursts: a delayed refresh starts a fresh interval. */
#include "amber_octave_leds.h"
static void panel_leds(unsigned elapsed_ms);
static void panel_service(void)
{
    if(led_started && fm1_ms-led_stamp<11u)return;
    lcd_sync();
    unsigned now=fm1_ms,gap=now-led_stamp;
    if(led_started){
        unsigned lo=led_stats&255u,hi=(led_stats>>8)&255u;
        unsigned slow=(led_stats>>16)&255u,fast=led_stats>>24;
        unsigned val=gap<255u?gap:255u;
        if(!lo || val<lo)lo=val;
        if(val>hi)hi=val;
        if(gap>22u)slow=(slow+1u)&255u;
        if(gap<10u)fast=(fast+1u)&255u;
        led_stats=lo|(hi<<8)|(slow<<16)|(fast<<24);
    }else{led_started=1;gap=11u;}
    led_stamp=now;
    panel_leds(gap);
}
static void panel_region(unsigned x,unsigned y)
{
    /* 12 rows of RGB565 at 12 MHz take 3.84 ms plus window setup.
     * Keep the original pixel buffer immutable until the final DMA
     * completes. cv_begin() fences that last transfer, as before. */
    for(unsigned r=0;r<cv_h;r+=12u){
        unsigned rows=cv_h-r;
        if(rows>12u)rows=12u;
        lcd_sync();
        panel_service();
        lcd_blit(x,y+r,cv_w,rows,cv_px+r*cv_w);
    }
}

static void panel_blit(unsigned y){panel_region(0,y);}
static void seq_strip_update(void){
    unsigned state=seq_strip_state();
    if(state==strip_last){strip_draw_time=fm1_ms;return;}
    cv_begin(240,24,KC_BG);seq_strip_draw(0,state);panel_blit(210);
}

static int xp_visible(void){
    return xp_notice && xp_live() && load_guard!=2u &&
        (xp_down || fm1_ms-xp_release<420u);
}
static void xp_draw(void){
    unsigned p=xp_last,value=xp_reading[p];
    int seq=seq_strip_active(),y=seq?3:9;
    char text[8];
    numeric(text,value);
    cv_label(14,y,p==7 && panel.p[P_ON_FB]<.5f ? "FEEDBACK OFF":xp_label[p],KC_INK);
    cv_label(222-lcd_text_width(text),y,text,KC_ACCENT);
    int bar=(value*208u+63u)/127u,by=seq?24:36;
    cv_rect(15,by,208,4,KC_LINE);
    if(bar)cv_rect(15,by,bar,4,KC_ACCENT);
}
static void perf_draw(void){
    char v[24],key[3]={(char)(perf_slot<8?'K':'F'),(char)('1'+(perf_slot&7)),0};
    unsigned id=perf_id;
    float t=id==KS_NPARAM?volume*.01f:panel.p[id];
    int off=id==P_GL_TIME && panel.p[P_GL_ON]<.5f;
    if(off){t=0;copy_name(v,"OFF");}
    else if(id==P_O2_FREQ){
        int c=tune_cents();
        v[0]=c<0?'-':'+';
        numeric(v+1,(unsigned)(c<0?-c:c));
    }else if(id!=KS_NPARAM && KS_PARAMS[id].kind==PK_BIPOLAR){
        int delta=(int)(t*200.f+.5f)-100;
        fmt_int(v,delta);
    }else fmt_fix(v,(int)(t*1000.f+.5f),1);
    int y=seq_strip_active()?2:9;
    cv_label(14,y,key,KC_ACCENT);
    cv_label(42,y,id==KS_NPARAM?"Master":KS_SHORT[id],KC_INK);
    cv_label(201-lcd_text_width(v),y,v,KC_ACCENT);
    if(!off)cv_label(204,y,id==P_O2_FREQ?"ct":"%",KC_ACCENT);
    unsigned w=(unsigned)(t*208.f+.5f);
    if(seq_strip_active()){
        int waiting=perf_slot>=8 && !pickup[perf_slot-8];
        unsigned raw=waiting?fader_prev[perf_slot-8]:0;
        int x=waiting?82:15, range=223-x;
        if(waiting)cv_label(14,18,raw<(unsigned)(t*127.f+.5f)?"PICK UP":"PICK DN",KC_DIM);
        cv_rect(x,24,range+1,4,KC_LINE);
        int bar=(int)(t*range+.5f);
        if(bar>0)cv_rect(x,24,bar,4,KC_ACCENT);
        if(waiting)cv_rect(x-1+(int)((raw*(unsigned)range+63u)/127u),21,3,10,KC_INK);
        return;
    }
    cv_rect(15,36,209,5,KC_LINE);
    if(w)cv_rect(15,36,w,5,KC_ACCENT);
    if(perf_slot>=8 && !pickup[perf_slot-8]){
        unsigned raw=fader_prev[perf_slot-8];
        cv_rect(14+(raw*208u+63u)/127u,32,3,13,KC_INK);
        cv_label(15,46,raw<(unsigned)(t*127.f+.5f)?"PICKUP  UP":"PICKUP  DOWN",KC_DIM);
    }
}
static void echo_draw(void){
    char v[20];
    static const char *const shapes[]={"SINE","TRI","SAW UP","SAW DOWN","SQUARE","RANDOM"};
    const kf_echo_t *a=&panel.echo;
    if(row && a->analog){
        fmt_fix(v,(int32_t)kf_echo_hz100(a->rate),2);
        draw_value(0,"K1 RATE HZ",v,1);
        numeric(v,a->depth);draw_value(1,"K2 DEPTH",v,1);
        draw_value(2,"K3 WAVE",shapes[a->shape],1);
        draw_value(3,"K4 TIME",a->free_time?"FREE":"SYNC",1);
        cv_label(14,104,"<  DELAY",KC_DIM);
    }else{
        draw_value(0,"K1 DELAY",(panel.mask&KF_DELAY)?"ON":"OFF",1);
        if(a->free_time){
            numeric(v,kf_delay_ms(*a));draw_value(1,"K2 TIME MS",v,1);
        }else draw_value(1,"K2 TIME",delay_names[panel.fx[KF_DLY_TIME]],1);
        numeric(v,panel.fx[KF_DLY_FB]);draw_value(2,"K3 FEEDBACK",v,1);
        numeric(v,panel.fx[KF_DLY_TONE]);draw_value(3,"K4 TONE",v,1);
        cv_label(14,104,"K5 MIX",KC_DIM);
        numeric(v,panel.fx[KF_DLY_MIX]);cv_label(90,104,v,KC_ACCENT);
        if(a->analog)cv_label(158,104,"MOD >",KC_DIM);
    }
}

static void draw_param_list(void)
{
    uint8_t ids[32];
    unsigned count = param_ids(page,ids);
    if(page==PG_OSC && row==8){
        char amount[8];
        numeric(amount,100u-panel.drift_cut);
        draw_value(0,"OSC DRIFT %",amount,1);
        cv_label(13,105,enc_bank?"KNOB A":"K1 DRIFT   K5 PAGE",KC_DIM);
        return;
    }
    const char *prefix[] = {"K1", "K2", "K3", "K4"};
    for (unsigned i = 0; i < 4 && row+i < count; i++) {
        unsigned id = ids[row+i];
        if(id==KS_NPARAM)continue;
        const ks_param_t *d = &KS_PARAMS[id];
        char value[18];
        if(page==PG_ARP && !seq_view && id==P_AR_ON && panel.p[P_AR_PATTERN]>=AP_REC)
            copy_name(value,seq_record?"REC":"OFF");
        else if (d->kind == PK_CHOICE) copy_name(value,d->choice[(unsigned)panel.p[id]]);
        else if (d->kind == PK_SWITCH) copy_name(value,panel.p[id] > 0.5f ? "ON" : "OFF");
        else if(id==P_O2_FREQ){
            int c=tune_cents();
            value[0]=c<0?'-':'+';
            numeric(value+1,(unsigned)(c<0?-c:c));
        }
        else numeric(value,(unsigned)(panel.p[id]*100.0f+0.5f));
        draw_value(i,id==P_VOLUME?"Voice Vol":KS_SHORT[id],value,1);
        if(page!=PG_OSC || enc_bank)cv_label(13+(int)i*46,105,prefix[i],KC_DIM);
        else if(!i)cv_label(13,105,row?"K1 SEMI K6 CT K7 VAR":"K5 PAGE   K6 FINE",KC_DIM);
    }
    if (row+4 < count) cv_label(205,105,">",KC_ACCENT);
}

static void draw_scope(int y_center)
{
    int16_t frame[64];
    unsigned irq = fm1__lock();
    for (unsigned i = 0; i < 64; i++) frame[i] = wave[i];
    fm1__unlock(irq);

    int lo = frame[0], hi = frame[0];
    for (unsigned i = 1; i < 64; i++) {
        if (frame[i] < lo) lo = frame[i];
        if (frame[i] > hi) hi = frame[i];
    }
    const int height = bronze?44:50, span = hi - lo;
    const int gain = span > 2 ? (height << 20) / span : 0;
    const int base = gain ? y_center + height/2 : y_center;
    int y = base - (((frame[0] - lo) * gain) >> 20);
    if(!bronze)cv_rect(14,y_center,212,1,KC_LINE);
    for (unsigned i = 1; i < 64; i++) {
        int next = base - (((frame[i] - lo) * gain) >> 20);
        cv_line(14+(int)(i-1u)*211/63,y,14+(int)i*211/63,next,KC_ACCENT);
        y = next;
    }
}

static void stage_text(int x,int y,const char *s,int w,int h,unsigned c){
    if(x<0)x=120-(lcd_text_width(s)/8*6-1)*w/2;
    for(;*s;s++,x+=6*w){
        unsigned ch=(unsigned char)*s;
        if(ch<32 || ch>126)ch='?';
        for(int j=0;j<7;j++)for(int i=0;i<5;i++)
            if(LCD_DOTS[ch-32][j]&(16u>>i))cv_rect(x+i*w,y+j*h,w,h,c);
    }
}
/* R88: only the foreground owns this cache. Always repaint transient views.
 * No framebuffer, no checksums, and no drawing from either audio core. */
#include "bronze88.h"
static unsigned trace_at;
static void draw_ui(void)
{
    char v[24],slot[8];
    unsigned play=page==PG_PLAY,seq=seq_strip_active(),now=fm1_ms;
    unsigned transient=perf_visible()||xp_visible();
    unsigned card=play && card_on && now-card_at<900u && !fault_muted && !transient && !edited();
    unsigned ordinary=play || (page>=PG_OSC && page<=PG_VOICE) ||
        (page>=PG_CHORUS && page<=PG_GLOBAL && !seq_grid_active());
    if(play && card && bronze)card=0;
    unsigned gold_view=!(page==PG_GLOBAL && host_page) && bronze && (ordinary || page==PG_CAL) && !card;
    const char *mode=panel.p[P_DUO]>.5f?"DUO":"MONO";
    if(pr_current<PR_NONE)pr_label(slot,pr_current);
    else if(favorite<8)fav_label(slot,favorite);
    else memcpy(slot,"---",4);
    typedef struct {
        unsigned theme,fastbank,mix,pg,sub,bat,card,slot,fav,dirty,duo,xp,dry,seq,external,tempo,mask;
        int oct;
        char name[17];
    } heading;
    static heading prev;
    heading h={bronze,enc_bank,page==PG_REVERB?panel.fx[KF_REV_MIX]:page==PG_DELAY?panel.fx[KF_DLY_MIX]:0,page,row,smk_battery_level,card,pr_current,favorite,edited(),panel.p[P_DUO]>.5f,
        xp_available()?1+xp_view:0,fx_dry,seq,seq?ext_clock:0,seq&&!ext_clock?bpm:0,panel.mask,local_octave,{0}};
    memcpy(h.name,panel.name,sizeof h.name);
    int full=!ordinary || !ui_valid || prev.theme!=bronze || prev.card!=card || prev.fastbank!=enc_bank || prev.pg!=page || prev.sub!=row;
    int title=full || memcmp(&prev,&h,sizeof h);
    prev=h;
    ui_valid=ordinary;
    static sound_t previous;
    static unsigned setup[11];
    unsigned values[]={bpm,ext_clock,midi_ch,pad_level,send_clock,send_st,am_dest,enc_bank,seq_record,host_state,route_pref()|(host_page<<8)};
    int body=title || (!play && (memcmp(&panel,&previous,sizeof panel) || memcmp(values,setup,sizeof values)));
    if(!play && body){previous=panel;memcpy(setup,values,sizeof values);}
    static unsigned footer[10];
    unsigned f[]={volume,bank,enc_bank,ext_clock,ext_clock?0:bpm,seq,load_guard,fault_muted,transient,midi_ch};
    static const char *notice;
    const char *msg=message && now-notice_start<2000u?message:0;
    int bottom=full || (bronze && play && title) || transient || notice!=msg || memcmp(footer,f,sizeof f) || (!play && body);
    if(gold_view && page==PG_FILTER){
        static float slope88,track88;
        bottom=full || transient || footer[8] || msg || notice || fault_muted || footer[7] ||
            slope88!=panel.p[P_SLOPE] || track88!=panel.p[P_KBTRACK];
        slope88=panel.p[P_SLOPE];track88=panel.p[P_KBTRACK];
    }
    notice=msg;memcpy(footer,f,sizeof f);
    if(title){
    cv_begin(240,56,KC_BG);
    if(gold_view){
        bronze_top(seq);
        if(play)bronze_title(slot);else bronze_page();
    }else{
    cv_label(14,8,APP_NAME,KC_ACCENT);
    if(xp_available())cv_label(86,8,xp_view?"XP":"FAV",KC_ACCENT);
    if(fx_dry)cv_label(seq_strip_active() && ext_clock?115:119,8,"FX DRY",KC_ALERT);
    if(seq_strip_active()){
        if(ext_clock)cv_label(fx_dry?168:148,8,"EXT",KC_ACCENT);
        else if(!fx_dry){
            numeric(v,bpm);
            cv_label(151-lcd_text_width(v),8,v,KC_INK);
            cv_label(158,8,"BPM",KC_DIM);
        }
    }
    smk_battery_icon(201,10);
    cv_rect(14,30,212,1,KC_LINE);
    if(page==PG_PLAY){
        int dirty=edited();if(dirty)card=0;
        if(!card){
            cv_rect(12,32,216,24,KC_ACCENT);
            stage_text(18,34,slot,3,3,KC_BG);
            if(dirty)stage_text(favorite<8?132:78,37,"*",2,2,KC_BG);
            cv_lcd_text_on(188,36,mode,KC_BG,KC_ACCENT);
        }
    }else if(page==PG_PRESET){
        cv_rect(0,0,240,56,KC_BG);
        cv_label(10,8,"PRESETS",KC_ACCENT);
        cv_label(116,8,"PLAY",KC_DIM);
        cv_label(212-lcd_text_width(slot),8,slot,KC_ACCENT);
        if(edited())cv_label(216,8,"*",KC_ACCENT);
        for(unsigned i=0;i<8;i++){
            v[0]='A'+i;v[1]=0;
            if(i==pr_pos/16u){
                cv_rect(9+i*28,29,26,23,KC_ACCENT);
                cv_lcd_text_on(18+i*28,33,v,KC_BG,KC_ACCENT);
            }else cv_label(18+i*28,33,v,KC_DIM);
        }
    }else if(page==PG_SAVE){
        if(pr_save)pr_label(v,pr_pos);else fav_label(v,save_slot);
        cv_rect(10,26,220,30,KC_ACCENT);
        cv_lcd_text_on(16,34,pr_save?"SAVE PRESET":"SAVE FAV",KC_BG,KC_ACCENT);
        stage_text(pr_save?172:118,30,v,3,3,KC_BG);
    }else{
        cv_rect(12,33,216,18,KC_ACCENT);
        cv_lcd_text_on(14,35,seq_grid_active()?"SEQUENCER":page_name[page],KC_BG,KC_ACCENT);
    }
    }
    panel_blit(0);
    }
    if(gold_view){
        if(play){
            if(full || now-trace_at>=100u){
                trace_at=now; cv_begin(240,52,KC_BG);
                cv_rect(6,0,228,52,KC_LINE);
                cv_rect(7,1,226,50,0x0841);
                for(int j=1;j<8;j++)cv_rect(6+j*228/8,1,1,50,0x20e2);
                for(int j=13;j<52;j+=13)cv_rect(7,j,226,1,0x3123);
                draw_scope(26);panel_blit(56);
            }
            bronze_play(full);
        }else if(body)knobs88(full);
    }else if(body){
    cv_begin(240,120,KC_BG);
    if (page == PG_PLAY) {
        if(card){
            stage_text(-1,1,slot,7,7,KC_ACCENT);
            cv_label(79,100,mode,KC_ACCENT);
        }else draw_scope(68);
        stage_text(-1,card?58:13,panel.name,lcd_text_width(panel.name)<=96?3:2,card?4:3,KC_INK);
        char oct[]="OCT +0";
        if(local_octave<0)oct[4]='-';
        oct[5]=(char)('0'+(local_octave<0?-local_octave:local_octave));
        cv_label(14,100,local_octave?oct:"OCT 0",KC_DIM);
        if (fx_dry) cv_label(105,100,"FX DRY",KC_ALERT);
        else if (panel.mask & KF_CHORUS) cv_label(132,100,"CHO",KC_ACCENT);
        if (!fx_dry && (panel.mask & KF_DELAY)) cv_label(166,100,"DLY",KC_ACCENT);
        if (!fx_dry && (panel.mask & KF_REVERB)) cv_label(201,100,"REV",KC_ACCENT);
    } else if (page == PG_PRESET) {
        unsigned start=(pr_pos&~15u)+limitu((int)(pr_pos%16u)-2,11);
        for(unsigned j=0;j<5;j++){
            unsigned id=start+j,y=j*24,focus=id==pr_pos;
            const char *name=slot_name(id);if(!name)name="-";
            pr_label(v,id);
            if(focus)cv_rect(5,y,232,23,KC_ACCENT);
            if(id==pr_current)cv_rect(9,y+5,3,13,focus?KC_BG:KC_ACCENT);
            if(focus)cv_lcd_text_on(17,y+4,v,KC_BG,KC_ACCENT);
            else cv_label(17,y+4,v,KC_DIM);
            stage_text(lcd_text_width(name)>120?43:51,y+4,name,2,2,focus?KC_BG:KC_INK);
        }
    } else if (page==PG_GLOBAL && host_page) {
        draw_value(0,"K1 USB HOST",host_label(),1);
        draw_value(1,"K2 CLOCK IN",ignore_clock?"IGNORE":"AUTO",1);
        draw_value(2,"K3 NOTES IN",ignore_notes?"OFF":"ON",1);
        draw_value(3,"K4 HOST OUT",host_out==3?"ALL":host_out==2?"NOTES":host_out?"CLOCK":"OFF",1);
        numeric(v,pad_level);draw_value(4,"K5 PAD LEVEL",v,1);
        draw_value(5,"CLOCK",ext_clock?"EXTERNAL":"INTERNAL",0);
    } else if (page == PG_GLOBAL) {
        tempo_label(v);draw_value(0,"K1  BPM",v,1);
        draw_value(1,"K2  THEME","CLASSIC",1);
        numeric(v,midi_ch);draw_value(2,"K3  MIDI",midi_ch?v:"OMNI",1);
        draw_value(3,"K4 NOTES OUT",notes_name(),1);
        draw_value(4,"K5 SEND CLOCK",send_clock==2?"ON":send_clock?"ARP":"OFF",1);
        draw_value(5,"K6 SEND ST/STP",send_st?"ON":"OFF",1);
    } else if (page == PG_CAL) {
        numeric(v,learning?(unsigned)(travel_count<0?-travel_count:travel_count):arc_edit);
        draw_value(0,learning?"K1  LEARN":arc_edit==travel?"K1  ARC":"K1  ARC *",v,1);
        numeric(v,travel);draw_value(1,"ACTIVE ARC",v,0);
        draw_value(2,"K5  LEARN",learning?"ON":"OFF",1);
        draw_value(3,"PLAY","SAVE ARC",1);
        cv_label(14,104,"<  BACK",KC_DIM);
    } else if (page == PG_DIAG) {
        if(diag_detail){
            numeric(v,peak_us); draw_value(0,"PEAK US",v,1);
            numeric(v,peak_voice); draw_value(1,"VOICE US",v,1);
            numeric(v,peak_fx); draw_value(2,"FX US",v,1);
            numeric(v,peak_other); draw_value(3,"OTHER US",v,1);
        } else {
        numeric(v,render_us); draw_value(0,"BLOCK (US)",v,1);
        numeric(v,peak_us); draw_value(1,"PEAK (US)",v,1);
        numeric(v,late_blocks); draw_value(2,"DEADLINE",v,1);
        numeric(v,invalid_samples); draw_value(3,"INVALID",v,1);
        }
        cv_label(133,104,dual_locked?"C1 STOP":load_guard==2u?"FX BYPASS":dual_live?"DUAL FX":shadow_stats[0]==1?"C1 TEST":shadow_stats[0]==2?"C1 OK":shadow_stats[0]?"C1 STOP":probe_result[0]==1?"C1 PASS":probe_result[0]?"C1 FAIL":"CAL >",(dual_locked || load_guard==2u)?KC_ALERT:KC_DIM);
        cv_label(14,104,APP_VER,KC_DIM);
    } else if (page == PG_SAVE) {
        int editing=pr_save && !replace_armed;
        if(editing){
            cv_label(14,6,"K2 MOVE        K3 LETTER",KC_DIM);
            stage_text(25,29,draft_name,2,3,KC_INK);
            cv_rect(25+12*name_pos,54,10,3,KC_ACCENT);
        }else{
            cv_label(14,6,"NEW NAME",KC_DIM);
            stage_text(-1,29,draft_name,2,3,KC_INK);
        }
        cv_rect(14,64,212,1,KC_LINE);
        if(destination_used()){
            cv_label(14,70,editing?"DESTINATION":"REPLACE",KC_DIM);
            stage_text(-1,91,pr_save?(replace_armed?replace_name:slot_name(pr_pos)):storage.favorites[save_slot].name,2,3,KC_INK);
        }else cv_label(14,84,"EMPTY SLOT",KC_DIM);
    } else if(page==PG_DELAY){echo_draw();
    } else if (page >= PG_CHORUS && page <= PG_REVERB) {
        unsigned g = fx_group(), first = fx_first(g);
        draw_value(0,"K1  EFFECT",panel.mask & (1u<<g) ? "ON" : "OFF",1);
        for (unsigned i = 0; i < (g ? 4u : 3u); i++) {
            unsigned id = first+i;
            numeric(v,panel.fx[id]);
            if (i < 3) draw_value(i+1,fx_names[id],id == KF_DLY_TIME ? delay_names[panel.fx[id]] : v,1);
            else { cv_label(14,104,"K5 MIX",KC_DIM); cv_label(195,104,v,KC_ACCENT); }
        }
    } else draw_param_list();
    panel_blit(56);
    if(play)trace_at=now;
    }else if(play && !card && now-trace_at>=100u){
        trace_at=now;
        cv_begin(240,51,KC_BG); draw_scope(25); panel_blit(99);
    }
    if(!bottom){
        if(seq && now-strip_draw_time>=8u)seq_strip_update();
        return;
    }
    cv_begin(240,64,KC_BG);
    cv_rect(14,0,212,1,KC_LINE);
    if(page==PG_SAVE && !fault_muted){
        cv_label(14,7,pr_save && !replace_armed?"K1 PRESET        K4 BANK":"SCALE TO CANCEL",KC_DIM);
        cv_rect(10,30,220,27,KC_ACCENT);
        const char *prompt=message?message:replace_armed?"PLAY AGAIN TO CONFIRM":
            pr_save && destination_used()?"PLAY TO REPLACE":"PLAY TO SAVE";
        cv_lcd_text_on(120-lcd_text_width(prompt)/2,36,prompt,KC_BG,KC_ACCENT);
        panel_blit(176);return;
    }
    if(page==PG_PRESET && !fault_muted){
        cv_label(12,9,message && fm1_ms-notice_start<2000u?message:"K1 <> PRESET     K4 BANK",KC_INK);
        cv_label(12,37,"SCALE            HOME",KC_DIM);
        panel_blit(176);return;
    }
    if(bronze && play && !transient && !msg)smk_battery_icon(136,10);
    if(seq_strip_active()){
        if(xp_visible())xp_draw();
        else if(perf_visible())perf_draw();
        else if(message && fm1_ms-notice_start<2000u)cv_label(14,9,message,KC_ACCENT);
        else {
            cv_label(14,9,bank_name[bank],KC_INK);
            numeric(v,volume);cv_label(166,9,"VOL",KC_DIM);
            cv_label(219-lcd_text_width(v),9,v,KC_INK);
        }
        seq_strip_draw(34,seq_strip_state());
        panel_blit(176);return;
    }
    if(xp_visible()){xp_draw();panel_blit(176);return;}
    if(perf_visible()){
        perf_draw();panel_blit(176);return;
    }
    if(gold_view && !fault_muted && !msg &&
       (page==PG_GLOBAL || page==PG_ENV || page==PG_FILTER || page==PG_MIX || (page==PG_OSC && row==4 && !enc_bank))){
        bronze_bottom();panel_blit(176);return;
    }
    if(page==PG_GLOBAL){
        if(host_page)cv_label(14,9,"PLAY PREFS",KC_DIM);else {cv_label(14,9,"K7 CLOCK OUT",KC_DIM);cv_label(119,9,route_name(),KC_INK);}
    }else cv_label(14,9,bank_name[bank],KC_INK);
    numeric(v,volume);
    cv_label(166,9,"VOL",KC_DIM);
    cv_label(219-lcd_text_width(v),9,v,KC_INK);
    if (fault_muted) {
        cv_label(14,29,fault_muted == MUTE_DEADLINE ? "MUTE: DSP TIME" : "MUTE: DSP SIGNAL",KC_ALERT);
        cv_label(14,46,"PLAY: RECOVER",KC_ACCENT);
    }
    else if (message && fm1_ms-notice_start < 2000u) cv_label(14,38,message,KC_ACCENT);
    else if (load_guard==2u && page==PG_PLAY) cv_label(14,38,"FX BYPASS / RELOAD",KC_ALERT);
    else if(page==PG_DELAY){
        cv_label(14,38,panel.echo.analog?"K6 ANALOG":"K6 PING PONG",KC_ACCENT);
        cv_label(143,38,row?"K7 MOD":panel.echo.free_time?"K7 FREE":"K7 SYNC",KC_ACCENT);
    }
    else if (page == PG_ARP) {
        int lat=panel.p[P_AR_LATCH]>.5f;
        if (seq_grid_active()) {
            const char *label=seq_record ? (seq_hint==1?"REC ARMED":seq_hint==2?"REC TIE":
                seq_hint==3?"NEED NOTE":recording_steps>=KS_SEQ_MAX?"REC FULL":"REC") :
                !seq_on()?(lat?"OFF LATCH":"SEQ OFF"):!recording_steps?"EMPTY":
                seq_cursor<0?(lat?"ON LATCH":"ON READY"):(lat?"RUN LATCH":"RUN");
            cv_label(14,38,label,KC_DIM);
            numeric(v,recording_steps);
            cv_label(136-lcd_text_width(v),38,v,KC_ACCENT);
            numeric(v,seq_page+1u);cv_label(167,38,v,KC_ACCENT);
            cv_label(185,38,"/4",KC_ACCENT);
        } else cv_label(14,38,lat?"SCALE LATCH ON":"SCALE LATCH OFF",KC_DIM);
    }     else if (page == PG_GLOBAL) {
        cv_label(10,38,host_page?"2/3 GLOBE MODE":"1/3 GLOBE USB",KC_DIM);
        cv_label(176,38,host_label(),uh.on?KC_ACCENT:KC_INK);
    }
    else if (page == PG_CAL) cv_label(14,38,learning?"K5 LEFT  SET ARC":"K5 LEARN  PLAY SAVE ARC",KC_DIM);
    else if (page == PG_DIAG) {
        if(diag_detail){
            cv_label(14,38,"PEAK FX MASK",KC_DIM);
            numeric(v,peak_mask);cv_label(165,38,v,KC_ACCENT);
        } else {
        numeric(v, render_us*100u / (HALF_FRAMES*1000000u/FS));
        cv_label(14,38,"LOAD  %",KC_DIM);
        cv_label(93,38,v,KC_ACCENT);
        cv_label(151,38,load_guard==2u?"BYPASS":"",KC_DIM);
        }
    } else if (page == PG_ENV) {
        int amp=row==0 || (row>=8 && row<20);
        const float *p=panel.p+(amp?P_AEG:P_FEG);
        int a = 70+(int)(p[E_A]*43.0f), d = a+(int)(p[E_D]*37.0f);
        int r = 218-(int)(p[E_R]*34.0f), h = 55-(int)(p[E_S]*28.0f);
        cv_label(14,39,amp ? "AMP" : "FILTER",KC_DIM);
        cv_line(70,55,a,26,KC_ACCENT); cv_line(a,26,d,h,KC_ACCENT);
        cv_line(d,h,r,h,KC_ACCENT); cv_line(r,h,218,55,KC_ACCENT);
    }
    else {
        tempo_label(v);
        if(bronze && play){
            cv_label(8,38,"BPM",KC_DIM);
            cv_label(39,38,v,ext_clock?KC_ACCENT:KC_INK);
            cv_label(73,38,"MIDI",KC_DIM);
            numeric(v,midi_ch);
            cv_label(111,38,midi_ch?v:"OMNI",KC_ACCENT);
            char oct[]={local_octave<0?'-':'+',(char)('0'+(local_octave<0?-local_octave:local_octave)),0};
            cv_label(154,38,oct,KC_INK);
            cv_label(182,38,enc_bank?"KNOB A":"KNOBS",KC_DIM);
        }else{
            cv_label(14,38,"BPM",KC_DIM);
            cv_label(84,38,v,ext_clock?KC_ACCENT:KC_INK);
            cv_label(156,38,enc_bank ? "KNOB A" : "KNOBS",KC_DIM);
        }
    }
    panel_blit(176);
}

/* Display only. No independent oscillator clock; no writes to either LFO.
 * A short per-pad filter softens irregular LED updates and keyboard resets.
 * Cross-modulation is reflected only when present in the audio phase. */
static unsigned mod_pad_intensity(float *level,float phase,float hz,unsigned selected,unsigned ms)
{
    float pulse=.5f;
    if(phase>=0.f && phase<1.f && hz>0.f && hz<14.f){
        float x=1.f-2.f*__builtin_fabsf(phase-.5f);
        pulse=x*x*(3.f-2.f*x);
        if(hz>5.f)pulse+=(.5f-pulse)*((hz-5.f)/9.f);
    }
    if(ms>100u || *level<0.f)*level=pulse;
    else *level+=(pulse-*level)*((float)ms/(16.f+(float)ms));
    return (selected?50u:12u)+(unsigned)(*level*(selected?50.f:64.f)+.5f);
}

static void panel_leds(unsigned elapsed_ms)
{
    static const uint8_t nav_green[8] = {145,156,151,164,172,177,190,182};
    static const uint8_t fav_green[8] = {144,150,156,162,147,153,159,165};
    unsigned grid = seq_grid_active(), start = 0, length = 0, enabled = 0;
    int cursor = -1;
    static float levels[2]={-1.f,-1.f};
    float phase[2], hz[2];
    uint32_t ignored;
    if (grid) start = limitu((int)seq_page, seq_last_page()) * SEQ_PADS;
    unsigned irq = fm1__lock();
    for (unsigned mod = 0; mod < 2; mod++){
        phase[mod]=ks_lfo_panel_phase(engine,mod);
        hz[mod]=ks_lfo_panel_rate(engine,mod,&ignored);
    }
    if (grid) {
        length = (unsigned)ks_seq_length(engine);
        cursor = seq_record && seq_hint!=1 && length ? (int)length-1 : seq_cursor;
        for (unsigned p = 0; p < SEQ_PADS; p++)
            if (ks_seq_enabled(engine, start + p)) enabled |= 1u << p;
    }
    fm1__unlock(irq);
    unsigned lights[2];
    for (unsigned mod=0;mod<2;mod++)
        lights[mod]=mod_pad_intensity(&levels[mod],phase[mod],hz[mod],
                                      page==(mod?PG_MOD2:PG_MOD1),elapsed_ms);
    for (unsigned p = 0; p < SEQ_PADS; p++) {
        unsigned g, b = 5, intensity;
        if (grid) {
            unsigned step = start + p;
            if (seq_pad_step[p] == step + 1u || (int)step == cursor) {
                g = 207; b = 32; intensity = 100;
            } else if (enabled & (1u << p)) {
                g = 172; intensity = 54;
            } else if (step < length) {
                g = 138; intensity = 9;
            } else {
                g = 150; intensity = 0;
            }
        } else if(page==PG_PRESET || (page==PG_SAVE && pr_save)){
            unsigned id=pr_pos/16u*16u+p;
            g=224;b=163;intensity=pr_used(id)||mp_slot(id)?36:4;
            if(id==pr_current){g=149;b=0;intensity=100;}
            else if(id==pr_pos && intensity>4)intensity=56;
        } else if (p < 8) {
            g = nav_green[p];
            unsigned nav_page = nav[p];
            if (nav_page == PG_MOD1 || nav_page == PG_MOD2) {
                unsigned mod = nav_page == PG_MOD2;
                intensity = lights[mod];
            } else intensity = page == nav_page ? 100 : 31;
        } else if(xp_live()){
            unsigned idx=p-8u,raw=xp_reading[idx];
            g=idx<2?190:idx<4?55:idx==7?22:115;
            b=idx<4?255:25;
            intensity=18u+(raw*82u+63u)/127u;
        } else {
            unsigned slot = p - 8u;
            g = fav_green[slot];
            intensity = favorite == slot || (page == PG_SAVE && save_slot == slot) ? 100 :
                        (storage.used & (1u << slot)) ? 41 : 17;
        }
        if(!grid && page==PG_SAVE && !pr_save){
            unsigned t=(fm1_ms-fav_at)&1023u;
            g=154;intensity=p==8u+save_slot?20u+(t<512?t:1023-t)*80u/512u:9u;
        }else if(!grid && page==PG_SAVE){
            g=12;b=2;
            intensity=p==pr_pos%16u?100:22;
        }else if(!grid && p==7 && page!=PG_PRESET){
            g=224;b=163;intensity=p8mode?36+(fm1_ms-p8at)/4:36;
            if(intensity>100)intensity=100;
        }
        unsigned level = pad_level * intensity;
        if(fav_flash && fm1_ms-flash_at>=420u)fav_flash=0;
        if(fav_flash && p==fav_flash+7u){padled_set(p,0,255u*pad_level/100u,0);continue;}
        padled_set(p,(uint8_t)(255u*level/10000u),(uint8_t)(g*level/10000u),(uint8_t)(b*level/10000u));
    }
    amber_octave_leds(local_octave);
    fm1_led_key(BTN_FADER_BANK,bank != 0);
    fm1_led_key(BTN_KNOB_BANK,enc_bank != 0);
    fm1_led_key(BTN_PLAY,seq_on());
    fm1_led_key(BTN_SEQ,seq_grid_active());
    fm1_led_key(BTN_SEL,page==PG_ARP && (seq_record?seq_hint==2:panel.p[P_AR_LATCH]>.5f));
    fm1_led_key(BTN_REC,seq_record);
    fm1_led_key(BTN_ARP,panel.p[P_AR_ON] > 0.5f && !seq_on());
    fm1_led_key(BTN_FX,fx_dry ? ((fm1_ms>>8)&1u) : panel.mask != 0);
    padled_flush();
}

#ifdef AMBER_CONTROLLER
#include "controller_bridge.h"
#endif
static void app_idle(void)
{
#ifdef AMBER_CONTROLLER
    if(mm_on || mm_wait_release){fm1_wdt_feed();return;}
#endif
    if (initialized && !input_paused) {
        if (seq_grid_active()) pad_poll();
        poll_notes();
        send_local_wheels();
        fm1_wdt_feed();
    }
}

/* lcd_init leaves the SMK panel black until storage_read selects the theme. */
static const uint8_t splash_dots[26][7] = {
    {0x3f, 0x1c, 0x0e, 0xff, 0x9f, 0xf7, 0xfc},
    {0x7f, 0x9e, 0x1e, 0xff, 0xdf, 0xf7, 0xfe},
    {0xff, 0xdf, 0x3e, 0xe1, 0xdc, 0x07, 0x0e},
    {0xe1, 0xdf, 0xfe, 0xe1, 0xdc, 0x07, 0x0e},
    {0xe1, 0xdf, 0xfe, 0xff, 0x9f, 0xe7, 0xfe},
    {0xff, 0xdd, 0xee, 0xff, 0x9f, 0xe7, 0xfc},
    {0xff, 0xdc, 0xce, 0xe1, 0xdc, 0x07, 0x78},
    {0xe1, 0xdc, 0x0e, 0xe1, 0xdc, 0x07, 0x3c},
    {0xe1, 0xdc, 0x0e, 0xff, 0xdf, 0xf7, 0x1e},
    {0xe1, 0xdc, 0x0e, 0xff, 0x9f, 0xf7, 0x0e},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x01, 0xe7, 0x9e, 0x7f, 0xf8, 0x7f, 0xfe},
    {0x01, 0xe7, 0x9e, 0xff, 0xfc, 0x7f, 0xfe},
    {0x03, 0xcf, 0x3d, 0xff, 0xfe, 0xff, 0xfe},
    {0x03, 0xcf, 0x3d, 0xff, 0xfe, 0xff, 0xfe},
    {0x07, 0x9e, 0x78, 0x00, 0x7c, 0x03, 0xf8},
    {0x07, 0x9e, 0x78, 0x00, 0xf8, 0x07, 0xf0},
    {0x0f, 0x3c, 0xf0, 0x3f, 0xf0, 0x0f, 0xe0},
    {0x0f, 0x3c, 0xf0, 0x7f, 0xe0, 0x1f, 0xc0},
    {0x1e, 0x79, 0xe0, 0x7f, 0xf0, 0x3f, 0x80},
    {0x1e, 0x79, 0xe0, 0x01, 0xf0, 0x7f, 0x00},
    {0x3c, 0xf3, 0xc0, 0x03, 0xe0, 0xfe, 0x00},
    {0x3c, 0xf3, 0xcf, 0xff, 0xe1, 0xfc, 0x00},
    {0x79, 0xe7, 0x9f, 0xff, 0xc3, 0xf8, 0x00},
    {0x79, 0xe7, 0x9f, 0xff, 0x87, 0xf0, 0x00},
    {0xf3, 0xcf, 0x0f, 0xff, 0x0f, 0xe0, 0x00},
};
static void draw_splash(void)
{
    lcd_fill(0,0,240,240,KC_BG);
    cv_begin(240,104,KC_BG);
    if(bronze){
        for(unsigned y=0;y<18;y++)for(unsigned x=0;x<106;x++)cv_rect(14+2*x,22+2*y,2,2,gold_pixel(y*106+x));
        cv_label(64,70,"MARCUS PADRINI",KC_INK);
    }else for (unsigned y=0;y<26;y++)
        for (unsigned x=0;x<55;x++)
            if (splash_dots[y][x>>3] & (128u>>(x&7u))) {
                cv_rect(10+4*x,4*y,4,4,RGB(64,96,128));
                cv_rect(10+4*x,4*y,3,3,KC_INK);
            }
    cv_blit(0,68);
#ifdef AMBER_CORE_PROBE
    if(dual_request){
        cv_begin(240,24,KC_BG);
        cv_label(72,5,shadow_stats[0]==1u?"DUAL FX TEST":"DUAL FX OFF",KC_INK);
        cv_blit(0,186);
    }
#endif
}

#include "init88.h"
static void app_main(void)
{
    restore_fonts();
    restore_band32();
#ifdef AMBER_CORE_PROBE
    if(dual_request)draw_text_box(0,110,240,&FONT_S,"C1 SYNTH",C_WHITE,1);
#endif
    engine = ks_reset((float)FS);
    ks_param(engine, P_QUALITY, Q_ECO);
    kf_init();
    palette_set(1);
    smk_pad_events = 1;
    factory_load(0);
#ifdef AMBER_CORE_PROBE
    if(dual_request)draw_text_box(0,110,240,&FONT_S,"C1 BANK",C_WHITE,1);
#endif
    storage_read();
#ifdef AMBER_CONTROLLER
    mm_boot();
#endif
    RING_PUBLISH();
    initialized = 1;
    draw_splash();
    unsigned splash_start = fm1_ms, splash_active = 1;
    unsigned last_draw = 0;
    for (;;) {
        uint32_t released, pressed;
        input_paused = 1;
        platform_poll();
        input_paused = 0;
        if(uh.msg)host_notice();
#ifdef AMBER_CONTROLLER
        if (controller_service()){ui_valid=0;continue;}
#endif
        pad_poll();
        poll_notes();
        poll_wheels();
        poll_faders();
        pressed = fm1_input_edges(&released);
#ifdef AMBER_CORE_PROBE
        if(amber_boot_held)amber_consume_boot(fm1_in.buttons,&pressed,&released);
#endif
        if (pressed) splash_active = 0;
#ifdef AMBER_CONTROLLER
        if(controller_entry(&pressed,released)){ui_valid=0;continue;}
#endif
        panel_buttons(pressed,released);
        if(!xp_live())xp_down=0;
        for (unsigned k = 0; k < 8; k++) {
            unsigned irq=fm1__lock();
            int step=fm1_in.enc_steps[k],edges=tribute_edges[k];
            fm1_in.enc_steps[k]=0;tribute_edges[k]=0;
            fm1__unlock(irq);
            if (step) splash_active = 0; /* Ignore isolated edges for dismissal only. */
            if (step || edges) turn(k,step,edges);
        }
        if (smk_battery_poll()) ui_dirty = 1;
        panel_service();
        unsigned now = fm1_ms;
        if(xp_notice && (!xp_live() || (!xp_down && now-xp_release>=420u))){xp_notice=0;ui_dirty=1;}
        if(xp_visible() && now-last_draw>=50u)ui_dirty=1;
        if(perf_active && now-perf_mark>=1700u){perf_active=0;ui_dirty=1;}
        if (splash_active) {
            if (now-splash_start < 4000u && page==PG_PLAY && !message && !fault_muted) continue;
            splash_active = 0;
            ui_dirty = 1;
        }
        static int last_cursor=-1;
        static unsigned last_length,last_hint;
        if (seq_grid_active() && (last_cursor!=seq_cursor || last_length!=recording_steps || last_hint!=seq_hint)) {
            if (seq_record && recording_steps && recording_steps!=last_length && seq_hint!=1)
                seq_page=(recording_steps-1)/SEQ_PADS;
            if ((last_cursor<0)!=(seq_cursor<0) || last_length!=recording_steps || last_hint!=seq_hint) ui_dirty=1;
            last_cursor=seq_cursor;last_length=recording_steps;last_hint=seq_hint;
        }
        if ((ui_dirty && now-last_draw >= 25u) || now-last_draw >= (page == PG_PLAY ? 100u : 500u)) {
            ui_dirty = 0;
            last_draw = now;
            draw_ui();
        } else if(seq_strip_active() && now-strip_draw_time>=8u){
            seq_strip_update();
        }
    }
}

#ifndef AMBER_CORE_PROBE
void fm1_c1_main(void)
{
    for (;;) {}
}

#endif

void *memmove(void *dest, const void *src, unsigned n)
{
    unsigned char *d = dest;
    const unsigned char *s = src;
    if ((uintptr_t)d <= (uintptr_t)s) {
        while (n--) *d++ = *s++;
    } else {
        while (n) { n--; d[n] = s[n]; }
    }
    return dest;
}
