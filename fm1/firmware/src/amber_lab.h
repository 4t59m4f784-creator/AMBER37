/* SPDX-License-Identifier: GPL-3.0-only
 * USB only, main loop only. No unsolicited messages, writes or fault reset.
 * F0 7D 41 4D 42 25 01 op arg token checksum F7 (sum of data == 0 mod 128).
 * op 0 read, 1 enter, 2 leave, 3 recall (0 factory INIT, 1..8 favorite),
 * 4 set live master to 90, 5 peak, 6 most recent deadline miss, 7 live panel, 8 patch peaks, 9 bench status, 10/16 volatile P16, 10/17 temporary ARP setup, 11 dual, 12 reset evidence, 13 enable qualified FX in a dry bench session, 14 mailbox and USB evidence. A local page change releases remote ownership. */
static unsigned lab_home,lab_row,lab_detail,lab_stamp,lab_session;
static void lab_leave(void)
{
    if(lab_owned && page==PG_DIAG) {
        goto_page(lab_home);row=lab_row;diag_detail=lab_detail;
    }
    lab_owned=lab_session=0;
}
#include "amber_librarian.h"
static int lab_route(void)
{
    const uint8_t *p;
    uint32_t n;
    if(lab_session && (page!=PG_DIAG || fm1_ms-lab_stamp>=15000u))lab_leave();
    if(!ota_frame_get(&p,&n))return 1;
    if(n>=6 && p[0]==0x7d && p[1]=='A' && p[2]=='M' && p[3]=='B' && p[4]==37 && p[5]==2){
        int ok=lib_io(p,n);ota_frame_done();return ok;
    }
    if(n!=10 || p[0]!=0x7d || p[1]!='A' || p[2]!='M' || p[3]!='B' || p[4]!=37 || p[5]!=1)
        return 0; /* normal identity and installer requests stay pending */
    unsigned op=p[6],arg=p[7],token=p[8],sum=0;
    for(unsigned i=0;i<n;i++)sum+=p[i];
    ota_frame_done();
    if((sum&127u) || op>18 || !token || (op==17 ? arg>=FR_COUNT : op==3 ? arg>8 : op==10 ? (arg!=16 && arg!=17) : arg!=0))return 1;
    /* Reserve enough room for the entire reply before any change. */
    if(!initialized || sx_open || sx_busy || so_w-so_r>SXQ-48u)return 1;
    unsigned status=0;
    if((op>=5 && op<=9) || op==11 || op==12 || op==14 || op==15 || op==16 || op==17 || op==18) { /* read-only, no page change */ }
    else if(op==1) {
        if(page==PG_SAVE || learning || seq_record || save_mute || fault_muted)status=1;
        else if(lab_session && token!=lab_session)status=2;
        else {
            if(page!=PG_DIAG){
                lab_home=page;lab_row=row;lab_detail=diag_detail;
                goto_page(PG_DIAG);lab_owned=1;diag_detail=0;
            }
            lab_session=token;
        }
    } else if(op && (token!=lab_session || page!=PG_DIAG))status=2;
    else if(op==2)lab_leave();
    else if(op==3 || op==4 || op==10 || op==13){
        unsigned held=physical_pedal || incoming_pedal;
        for(unsigned i=0;i<FM1_NKEY;i++)held|=local_key[i];
        if(held || seq_record || seq_playing || save_mute || fault_muted ||
           reload_seen!=reload_epoch || ev_w!=ev_r)status=1;
        else if(op==13){
            status=1;
#ifdef AMBER_CORE_PROBE
            unsigned gate_irq=fm1__lock();
            if(
#ifdef FM1_MC_GUARD
               !fm1_reject.reason && !uac.feed && !uac.flowing &&
#endif
               !flushing && !ext_clock && !panel.mask && !fx_dry && !factory && favorite==8 &&
               !panel.p[P_AR_ON] && !late_blocks && !invalid_samples && !fault_muted &&
               sound_seen==sound_epoch && shadow_enable_fx())status=0;
            fm1__unlock(gate_irq);
#endif
        }
        else if(op==10){
            /* Volatile and session-scoped. Never enter SAVE or start REC.
             * Use the migration marker, never another patch that happened to occupy H16. */
            if(pr_bench>=PR_NONE)status=4;
            else if(ext_clock || flushing || sound_seen!=sound_epoch)status=1;
            else if(arg==16){
                unsigned was=reload_epoch;
                pr_load(pr_bench);
                if(reload_epoch==was || pr_current!=pr_bench)status=4;
            }else if(pr_current!=pr_bench || panel.mask!=7 || fx_dry)status=1;
            else{
                panel.p[P_AR_ON]=panel.p[P_AR_SYNC]=1.f;
                panel.p[P_AR_LATCH]=0.f;panel.p[P_AR_PATTERN]=AP_UP;
                panel.p[P_AR_DIV]=DV_16;panel.p[P_AR_RANGE]=4.f;
                last_arp=AP_UP;seq_view=0;seq_playing=seq_on();
                bpm=170;publish(0);
            }
        }
        else if(op==4){volume=90;ui_dirty=1;}
        else if(!arg)factory_load(0);
        else if(storage.used&(1u<<(arg-1u))){
            unpack_sound(&storage.favorites[arg-1u]);favorite=arg-1u;
        } else status=3;
    }
    if((op<5 || op==10) && lab_session==token)lab_stamp=fm1_ms;
    unsigned irq=fm1__lock();
    unsigned fields[]={fm1_ms,render_us,peak_us,late_blocks,invalid_samples,
        load_guard,fault_muted,peak_voice,peak_fx,peak_other,peak_mask,
        panel.mask,volume,travel,page,lab_session==token,favorite<8?favorite+1u:0u,
        factory,reload_epoch,reload_seen,sound_epoch,sound_seen,flushing,midi_ch,fx_dry,led_stats};
    /* Same wire length as status. The first 11 fields stay unchanged. */
    if(op==5) for(unsigned i=0;i<15;i++)fields[11+i]=peak_state[i];
    if(op==6) for(unsigned i=0;i<26;i++)fields[i]=last_late[i];
    if(op==8){
        unsigned window[16]={fm1_ms,reload_seen,patch_blocks,patch_peak,patch_voice,patch_fx,
            patch_other,patch_guard,patch_mask,late_blocks-patch_late_base,invalid_samples-patch_bad_base,
            load_guard,ext_clock,ext_clock?ext_bpm:bpm,late_blocks,invalid_samples};
        for(unsigned i=0;i<16;i++)fields[i]=window[i];
        for(unsigned i=0;i<10;i++)fields[16+i]=probe_result[i];
    }
    if(op==9){
        unsigned info[16]={fm1_ms,pr_current,pr_pos,reload_seen,sound_seen,bpm,ext_clock,
            (unsigned)panel.p[P_AR_ON],(unsigned)panel.p[P_AR_PATTERN],
            (unsigned)panel.p[P_AR_DIV],(unsigned)panel.p[P_AR_RANGE],(unsigned)panel.p[P_AR_LATCH],
            (unsigned)panel.p[P_AR_SYNC],panel.mask,volume,load_guard};
        for(unsigned i=0;i<16;i++)fields[i]=info[i];
        for(unsigned i=0;i<10;i++)fields[i+16]=shadow_stats[i];
    }
    if(op==11){ /* read-only dual FX telemetry, cumulative per boot */
        unsigned dc[14]={fm1_ms,dual_request,dual_live,dual_locked,probe_result[9],
            shadow_stats[0],shadow_stats[2],late_blocks,invalid_samples,load_guard,
            fault_muted,patch_peak,panel.mask,fx_dry};
        for(unsigned i=0;i<14;i++)fields[i]=dc[i];
        for(unsigned i=0;i<12;i++)fields[14+i]=dual_stats[i];
    }
    if(op==12){
#ifdef AMBER_RESET_DIAGNOSTICS
        amber_report(fields);
#else
        for(unsigned i=0;i<26;i++)fields[i]=0;
#endif
    }
    if(op==14){
#ifdef FM1_MC_GUARD
        /* Take a coherent published snapshot. Only expose CPU1 evidence once
         * its rejection has been committed and it has stopped running. */
        unsigned m[26]={fm1_ms,0,0,0,0,0,0,0,0,0,0,
            fm1_mc_box.job,(uint32_t)(uintptr_t)fm1_mc_box.fn,
            fm1_mc_box.arg,fm1_mc_box.check,fm1_mc_box.done,fm1_mc_box.bad,
            fm1_mc_lost,fm1_core1_fault.count,fm1_mc_on,
            uac.feed,uac.flowing,uac.r48,uac.pkts,uac.underruns,uac.overruns};
        if(!fm1_mc_on && fm1_reject.reason){
            fm1_mc_sync();
            m[1]=fm1_reject.reason;m[2]=fm1_reject.expected;
            m[3]=fm1_reject.first.job;m[4]=fm1_reject.first.fn;
            m[5]=fm1_reject.first.arg;m[6]=fm1_reject.first.check;
            m[7]=fm1_reject.second.job;m[8]=fm1_reject.second.fn;
            m[9]=fm1_reject.second.arg;m[10]=fm1_reject.second.check;
        }
        for(unsigned i=0;i<26;i++)fields[i]=m[i];
#else
        for(unsigned i=0;i<26;i++)fields[i]=0;
#endif
    }
    if(op==16){ /* Read-only bank B snapshot. */
        fields[0]=fm1_ms;fields[1]=pr_current;fields[2]=pr_pos;
        fields[3]=pr_index[2].mask;fields[4]=pr_index[3].mask;
        fields[5]=xp_bank;fields[6]=xp_live();fields[7]=page;
        fields[8]=recording_steps;fields[9]=mp_pickup;
        fields[10]=late_blocks;fields[11]=invalid_samples;fields[12]=load_guard;
        fields[13]=peak_us;fields[14]=fault_muted;
        for(unsigned j=0;j<5;j++)fields[15+j]=!pr_used(16u+j);
        fields[20]=pr_bench; /* 0..127, 128 if absent */
        fields[21]=PR_NONE;
        fields[22]=travel;
        fields[23]=fr_slot(store_active);
        fields[24]=storage.serial;
        fields[25]=store_fault;
    }
    if(op==18){ /* F15: read only, counts in ticks at 24 MHz. */
        fields[7]=recall_slices; fields[8]=recall_max_ticks;
        fields[9]=recall_count; fields[10]=recall_deferred;
    }
    if(op==15){ /* Read-only pad telemetry, no page change. */
        fields[0]=fm1_ms; fields[1]=xp_bank;fields[2]=xp_live();
        fields[3]=xp_down;fields[4]=page;fields[5]=late_blocks;
        fields[6]=invalid_samples;fields[7]=load_guard;
        fields[8]=fault_muted;fields[9]=peak_us;
        for(unsigned i=0;i<8;i++){
            fields[10+i]=0;
            fields[18+i]=0; /* smoothed expression 0..127 */
        }
    }
    fm1__unlock(irq);
    /* Op 17 arg 0..37. Boot snapshot plus current save state. No SPI here. */
    if(op==17){
        const fr_page_t *r=fr_pages+arg;
        fields[0]=fm1_ms;fields[1]=2;fields[2]=FR_COUNT;fields[3]=arg;
        fields[4]=fr_addr(arg);
        fields[5]=r->kind;fields[6]=r->crc;fields[7]=r->ff;fields[8]=r->zero;
        fields[9]=r->first;fields[10]=r->last;fields[11]=r->serial;
        fields[12]=r->group;fields[13]=r->mask;fields[14]=r->flags;
        fields[15]=fr_free;fields[16]=fr_missing;fields[17]=fr_scan_error;
        fields[18]=flash_ok;fields[19]=store_fault;fields[20]=fr_dirty;
        fields[21]=fr_result;fields[22]=travel;fields[23]=fr_slot(store_active);
        fields[24]=fr_slot(store_previous);fields[25]=storage.serial;
    }
    if(op==7){
        /* Panel is main-loop owned. Do float conversions outside the lock. */
        static const unsigned ids[24]={P_CUTOFF,P_RES,P_KBTRACK,P_EGAMT,P_DRIVE,
            P_MX_O1,P_MX_O2,P_MX_SUB,P_MX_NOISE,P_MX_FB,P_O1_WAVE,P_O2_WAVE,
            EF(E_A),EF(E_D),EF(E_S),EF(E_R),EF(E_VEL),EF(E_KB),
            P_AR_GATE,P_AR_SWING,P_AR_RATE,P_AR_ON,P_AR_SYNC,P_AR_LATCH};
        fields[0]=fm1_ms; fields[1]=sound_epoch;
        for(unsigned i=0;i<24;i++)fields[2+i]=(unsigned)(panel.p[ids[i]]*65535.f+.5f);
    }
    uint8_t msg[144]={0xf0,0x7d,'A','M','B',37,1,(uint8_t)(64u+op),
        (uint8_t)arg,(uint8_t)token,(uint8_t)status};
    _Static_assert(13u+5u*(sizeof(fields)/sizeof(fields[0]))<=sizeof(msg),"lab reply exceeds buffer");
    unsigned pos=11;
    for(unsigned i=0;i<sizeof(fields)/sizeof(fields[0]);i++)
        for(unsigned j=0;j<5;j++)msg[pos++]=(fields[i]>>(7*j))&127u;
    sum=0;
    for(unsigned i=1;i<pos;i++)sum+=msg[i];
    msg[pos++]=(0u-sum)&127u;
    msg[pos++]=0xf7;
    ota_wire_send(msg,pos);
    return 1;
}
