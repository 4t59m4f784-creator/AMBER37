/* SPDX-License-Identifier: GPL-3.0-only */
/* Main loop only. USB Host disconnect must not panic the local keybed. */
static uint8_t host_note[128];
static unsigned host_ctl,host_drain;
static int host_local(unsigned n){
    for(unsigned k=0;k<FM1_NKEY;k++)if(local_key[k]==n && n)return 1;
    return 0;
}
static void host_release_notes(void){
    while(host_drain && ev_w-ev_r<KEQ-12u){
        unsigned n=--host_drain;
        if(host_note[n] && !host_local(n))queue_event(0x80,n,0);
        host_note[n]=0;
    }
}
static int host_track(unsigned type,unsigned n,unsigned v){
    if(!uh.on)return 0;
    if(type==0x80 || type==0x90){
        unsigned on=type==0x90 && v;
        host_note[n]=on;
        return !on && host_local(n);
    }
    if(type==0xE0)host_ctl|=1;
    if(type==0xB0 && n==1)host_ctl|=2;
    if(type==0xD0)host_ctl|=4;
    return 0;
}
