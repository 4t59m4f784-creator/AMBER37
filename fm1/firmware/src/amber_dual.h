/* SPDX-License-Identifier: GPL-3.0-only
 * R62. One owner of the entire FX chain at a time. Three handoffs per
 * 256-frame callback. No wait loop, no worker access to DMA or voice state.
 * The final 64 frames always run on CPU0. Nothing pending between IRQs.
 */
#pragma once
static struct {
    int32_t dry[64], stereo[128];
    volatile unsigned ticket, cost, hash;
} dual_buf __attribute__((aligned(64)));
static unsigned dual_job, dual_tag;
enum { DC_SENT, DC_DONE, DC_BLOCKS, DC_LATE, DC_REFUSED, DC_FAULT,
       DC_DATA, DC_ABORT, DC_SEND_MAX, DC_WORK_MAX, DC_READ_MAX, DC_PENDING };
static void dual_max(unsigned i,unsigned x){if(x>dual_stats[i])dual_stats[i]=x;}
static void dual_worker(uint32_t tag)
{
    unsigned t=fm1_mc_ticks(),step=(tag&1u)?16u:64u;
    for(unsigned j=0;j<64;j+=step)
        kf_mix(dual_buf.stereo+2*j,dual_buf.dry+j,step);
    uint32_t h=tag;
    for(unsigned i=0;i<128;i++)h=h*33u+(uint32_t)dual_buf.stereo[i];
    dual_buf.hash=h;
    dual_buf.cost=fm1_mc_ticks()-t;
    dual_buf.ticket=tag;
}
static void dual_stop(unsigned reason)
{
    /* Never retry kf_mix on a possibly half-advanced delay/reverb. */
    fm1_mc_hold();
    fm1_mc_sync();
    fm1_mc_bar_set();
    fm1_mc_bar.barred&=~2u;
    dual_stats[reason]++;
    dual_stats[DC_PENDING]=0;
    dual_locked=1;
    dual_live=probe_result[9]=0;
    fm1_mc_sync();
}
static unsigned dual_bad(void)
{
    return !fm1_mc_on || fm1_core1_fault.count || fm1_mc_box.bad || fm1_mc_lost;
}
static unsigned dual_tile(int32_t *tile,unsigned end,unsigned step)
{
    unsigned t=fm1_mc_ticks();
    if(dual_bad())return DC_FAULT;
    if(end>64u){
        if(!fm1_mc_done(dual_job))return DC_LATE;
        fm1_mc_sync();
        if(dual_bad())return DC_FAULT;
        if(dual_buf.ticket!=dual_tag)return DC_DATA;
        uint32_t h=dual_tag;
        int32_t *prev=tile-128;
        for(unsigned i=0;i<128;i++){
            int32_t v=dual_buf.stereo[i];
            if(v < -32767 || v > 32767)return DC_DATA;
            h=h*33u+(uint32_t)v;
            prev[i]=v;
        }
        if(h!=dual_buf.hash)return DC_DATA;
        dual_stats[DC_PENDING]=0;
        dual_stats[DC_DONE]++;
        dual_max(DC_WORK_MAX,dual_buf.cost);
        dual_max(DC_READ_MAX,fm1_mc_ticks()-t);
    }
    t=fm1_mc_ticks();
    for(unsigned i=0;i<64;i++)dual_buf.dry[i]=tile[2*i];
    if(end==256u){
        for(unsigned j=0;j<64;j+=step)kf_mix(tile+2*j,dual_buf.dry+j,step);
        dual_stats[DC_BLOCKS]++;
    }else{
        for(unsigned i=0;i<128;i++)dual_buf.stereo[i]=tile[i];
        dual_tag=((dual_stats[DC_SENT]+1u)<<1)|(step==16u);
        dual_buf.ticket=~dual_tag;
        fm1_mc_sync();
        if(!fm1_mc_run(dual_worker,dual_tag))return DC_REFUSED;
        dual_job=fm1_mc_box.job;
        dual_stats[DC_SENT]++;
        dual_stats[DC_PENDING]=1;
        dual_max(DC_SEND_MAX,fm1_mc_ticks()-t);
    }
    return 0;
}
