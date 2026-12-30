/* SPDX-License-Identifier: GPL-3.0-only
 * Controller only. Use the fractional Q8 mux reading, before ADC rounding.
 * Slow one-count moves must not be discarded. Keep a small end margin
 * at BOTH stops and a Schmitt window around the last MIDI code. */
#pragma once
typedef struct {int lo,hi,q,v; unsigned stamp;} am_mod_cc_t;
static int am_mod_step(am_mod_cc_t *s,int raw,unsigned ms){
    if(!s->hi){
        s->lo=490*256;s->hi=610*256;
        s->q=raw;s->v=-1;
    }else{
        if(ms==s->stamp)return s->v;
        int d=raw-s->q;
        s->q+=(unsigned)(d+3*256)<=6*256 ? d/16 : d/4;
    }
    s->stamp=ms;
    if(s->q<s->lo)s->lo=s->q;
    if(s->q>s->hi)s->hi=s->q;
    int span=s->hi-s->lo-20*256;
    int x=(s->hi-10*256-s->q)*127;
    if(x<=0)s->v=0;
    else if(x>=span*127)s->v=127;
    else if(s->v<0)s->v=(x+span/2)/span;
    else{
        int diff=x-span*s->v;
        if(diff>=span+span/2)s->v=(x-span/2)/span;
        if(diff<=-span-span/2)s->v=(x+span/2+span-1)/span;
    }
    return s->v;
}
