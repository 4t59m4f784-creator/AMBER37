/* SPDX-License-Identifier: GPL-3.0-only
 * R59: opt-in production HAL test, before audio, USB and flash jobs.
 * No live synth, DMA, FX or preset pointers are visible to the job.
 * Result stays in RAM for USB op 8. No persisted enable flag. */
#pragma once
#include <stdint.h>
enum { PROBE_STABLE, PROBE_PASS, PROBE_BLOCKED, PROBE_START,
       PROBE_JOB, PROBE_DATA, PROBE_LIMIT };
static unsigned probe_result[10];
typedef struct {
    volatile uint32_t samples[256];
    volatile uint32_t left[256],right[256];
    volatile uint32_t ticket;
} probe_buffer_t;
static probe_buffer_t probe_a __attribute__((aligned(64)));
static probe_buffer_t probe_b __attribute__((aligned(64)));
/* Synthetic two-tap stereo delay with cross feedback, unsigned wrap is
 * deliberate. Exercise shared data and XIP fetch, not the live reverb. */
static __attribute__((noinline)) void probe_vector(probe_buffer_t *b,uint32_t tag)
{
    uint32_t x=tag*2654435761u,y=~x;
    unsigned n=tag%3u==0 ? 256u : tag%3u==1 ? 16u : 64u;
    for(unsigned j=0;j<n;j++){
        unsigned pos=(j*7u+tag)&255u;
        uint32_t a=b->samples[pos], c=b->samples[(pos+1u)&255u];
        uint32_t l=(a*3u+c)+(y>>3),r=(c*3u+a)+(x>>3);
        b->left[j]=x=l^(x<<3);
        b->right[j]=y=r^(y<<1);
    }
    b->ticket=tag;
}
static void probe_worker(uint32_t tag){probe_vector(&probe_b,tag);}
static void probe_boot(unsigned keys,unsigned p3,unsigned unsafe,unsigned keep_running)
{
    if(keys!=((1u<<BTN_LEFT)|(1u<<BTN_RIGHT)))return;
    unsigned *r=probe_result;
    r[0]=PROBE_BLOCKED;
    if(unsafe)return;
    if(fm1_mc_bar.magic!=FM1_MC_BAR_MAGIC || ((p3&1u)&&!(p3&(4u|0x40u)))){
        fm1_mc_bar.magic=FM1_MC_BAR_MAGIC;fm1_mc_bar.barred=0;
    }
    /* A reset inside an unfinished probe must not auto-retry it. */
    if(fm1_mc_bar.barred&2u)fm1_mc_bar_set();
    if(fm1_mc_barred())return;
    fm1_mc_bar.barred|=2u;
    fm1_mc_sync();
    uint32_t t0=fm1_mc_ticks();
    if(!fm1_mc_start()){r[0]=PROBE_START;goto finish;}
    r[0]=PROBE_PASS;
    for(unsigned tag=1;tag<=1536u;tag++){
        if(fm1_mc_ticks()-t0>24000u*350u){r[0]=PROBE_LIMIT;break;}
        fm1_wdt_feed();
        uint32_t seed=tag*0x9e3779b9u;
        for(unsigned j=0;j<256;j++){
            seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
            uint32_t sample=(j&7u)?seed:((j&8u)?0x00200000u:0u);
            probe_a.samples[j]=probe_b.samples[j]=sample;
        }
        probe_b.ticket=0;
        fm1_mc_sync();
        if(!fm1_mc_run(probe_worker,tag)){r[0]=PROBE_JOB;break;}
        probe_vector(&probe_a,tag);
        if(fm1_mc_wait()!=0 || fm1_core1_fault.count || fm1_mc_box.bad){
            r[0]=PROBE_JOB;break;
        }
        fm1_mc_sync();
        unsigned n=tag%3u==0 ? 256u : tag%3u==1 ? 16u : 64u;
        r[3]+=probe_b.ticket!=tag;
        for(unsigned j=0;j<n;j++){
            r[3]+=probe_a.left[j]!=probe_b.left[j];
            r[3]+=probe_a.right[j]!=probe_b.right[j];
        }
        if(r[3]){r[0]=PROBE_DATA;break;}
        r[1]=tag;
    }
finish:
    /* R64: never restart this CPU after a successful test. Leave it idle
     * in the RAM loop only when its final job has been acknowledged. */
    fm1_mc_sync();
    if(r[0]==PROBE_PASS && (!fm1_mc_on || fm1_core1_fault.count || fm1_mc_box.bad ||
       fm1_mc_lost || r[1]!=1536u || !fm1_mc_done(fm1_mc_box.job)))r[0]=PROBE_JOB;
    if(r[0]!=PROBE_PASS || !keep_running){
        fm1_mc_hold();
        fm1_mc_sync();
        if(r[0]!=PROBE_PASS){r[2]=r[1]+1u;fm1_mc_bar_set();}
        fm1_mc_bar.barred&=~2u;
    }
    r[4]=fm1_mc_max_ticks;r[5]=fm1_mc_ticks()-t0;
    r[6]=fm1_core1_fault.count;r[7]=fm1_mc_box.bad;r[8]=fm1_mc_lost;
    r[9]=fm1_mc_on;
}
