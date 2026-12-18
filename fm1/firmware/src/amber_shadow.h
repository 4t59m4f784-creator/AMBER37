/* SPDX-License-Identifier: GPL-3.0-only
 * R60 opt-in parallel experiment. Only the audio ISR hands out one private
 * copy at a time. No worker pointer to the engine, live FX state or output.
 * A failed job is never retried. No polling loop in the audio callback. */
#pragma once
static volatile unsigned shadow_stats[10]; /* status, sent, checked, differences,
     send max ticks, worker max ticks, check max ticks, skipped, faults, pending */
static unsigned shadow_started, shadow_pending, shadow_job;
static volatile unsigned shadow_cost;
static volatile unsigned dual_request,dual_live,dual_locked,dual_stats[12];
#ifdef AMBER_RESET_DIAGNOSTICS
#define C1_MARK(n) do { if(dual_request)amber_mark(n,shadow_stats[1],shadow_stats[2]); } while(0)
#else
#define C1_MARK(n) ((void)0)
#endif
/* A successful copy check alone does not let CPU1 change live FX. */
static unsigned shadow_enable_fx(void)
{
    if(!dual_request || dual_live || dual_locked || !fm1_mc_on || fm1_mc_barred() ||
       probe_result[0]!=PROBE_PASS || !probe_result[9] || shadow_stats[0]!=2u ||
       shadow_stats[2]!=1024u || shadow_stats[3] || shadow_pending || fm1_mc_lost ||
       fm1_core1_fault.count || fm1_mc_box.bad || !fm1_mc_done(fm1_mc_box.job))return 0;
    dual_live=1;
    C1_MARK(7);
    fm1_mc_sync();
    return 1;
}
static void shadow_finish(unsigned code)
{
    if(code==2u && dual_request && fm1_mc_on && !fm1_mc_lost &&
       !fm1_core1_fault.count && !fm1_mc_box.bad && !shadow_pending &&
       shadow_stats[2]==1024u && !shadow_stats[3]){
        shadow_stats[0]=2;
        C1_MARK(6);
        fm1_mc_sync();
        return;
    }
    fm1_mc_hold();
    fm1_mc_sync();
    shadow_stats[8]=fm1_core1_fault.count+fm1_mc_box.bad+fm1_mc_lost;
    if(code==3u || code==4u || shadow_stats[8])fm1_mc_bar_set();
    fm1_mc_bar.barred&=~2u;
    shadow_stats[9]=shadow_pending=0;
    probe_result[9]=0;
    shadow_stats[0]=code;
    C1_MARK(8);
    fm1_mc_sync();
}
static void shadow_arm(void)
{
    if(probe_result[0]!=PROBE_PASS)return;
    fm1_mc_sync();
    if(fm1_mc_barred() || !fm1_mc_on || fm1_core1_fault.count || fm1_mc_box.bad ||
       fm1_mc_lost || !fm1_mc_done(fm1_mc_box.job)){shadow_finish(3);return;}
    shadow_started=fm1_ms;
    probe_result[9]=1;
    shadow_stats[0]=1;
    C1_MARK(2);
}
/* Stereo tap and feedback on a copy of the last 16 pre-FX samples.
 * The same integer computation runs on both cores. */
static inline __attribute__((always_inline)) void shadow_vector(probe_buffer_t *p,unsigned tag)
{
    uint32_t l=tag,r=~tag;
    for(unsigned i=0;i<16;i++){
        uint32_t x=p->samples[i], y=p->samples[(i+11)&15];
        p->left[i]=l=x*3u+y+(r>>2);
        p->right[i]=r=y*3u+x+(l>>2);
    }
    p->ticket=tag;
}
/* Execute the copy check from CPU1 RAM, without calls back into flash. */
#ifdef AMBER_RESET_DIAGNOSTICS
__attribute__((section(".c1_text"),noinline,used))
#endif
static void shadow_worker(uint32_t tag)
{
#ifdef AMBER_RESET_DIAGNOSTICS
    /* A short call from RAM cannot reach the out-of-line XIP timer helper. */
    unsigned t=fm1_mc_ticks_ram();
    shadow_vector(&probe_b,tag);
    shadow_cost=fm1_mc_ticks_ram()-t;
#else
    unsigned t=fm1_mc_ticks();
    shadow_vector(&probe_b,tag);
    shadow_cost=fm1_mc_ticks()-t;
#endif
}
static void shadow_send(const int32_t *dry)
{
    unsigned t=fm1_mc_ticks(),signal=0;
    for(unsigned i=0;i<16;i++){
        uint32_t x=(uint32_t)dry[i];
        signal|=x;
        probe_a.samples[i]=probe_b.samples[i]=x;
    }
    if(!signal){shadow_stats[7]++;return;}
    unsigned tag=shadow_stats[1]+1;
    probe_b.ticket=0;
    fm1_mc_sync();
    C1_MARK(3);
    if(!fm1_mc_run(shadow_worker,tag)){shadow_finish(3);return;}
    shadow_job=fm1_mc_box.job;
    shadow_stats[9]=shadow_pending=shadow_stats[1]=tag;
    C1_MARK(4);
    unsigned ticks=fm1_mc_ticks()-t;
    if(ticks>shadow_stats[4])shadow_stats[4]=ticks;
}
static void shadow_check(void)
{
    unsigned t=fm1_mc_ticks();
    if(!fm1_mc_done(shadow_job) || fm1_core1_fault.count || fm1_mc_box.bad){
        shadow_finish(3);return;
    }
    fm1_mc_sync();
    shadow_vector(&probe_a,shadow_pending);
    unsigned errors=probe_b.ticket!=shadow_pending;
    for(unsigned i=0;i<16;i++){
        errors+=probe_a.left[i]!=probe_b.left[i];
        errors+=probe_a.right[i]!=probe_b.right[i];
    }
    shadow_stats[3]+=errors;
    if(errors){shadow_finish(4);return;}
    if(shadow_cost>shadow_stats[5])shadow_stats[5]=shadow_cost;
    shadow_stats[9]=shadow_pending=0;
    unsigned ticks=fm1_mc_ticks()-t;
    if(ticks>shadow_stats[6])shadow_stats[6]=ticks;
    if(++shadow_stats[2]>=1024u)shadow_finish(2);
    else C1_MARK(5);
}
