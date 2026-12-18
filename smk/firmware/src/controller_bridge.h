/* SPDX-License-Identifier: GPL-3.0-only
 * The Amber adapter is the sole owner of the synth/controller transition.
 * Stop audio before resetting the voice. Keep sequencer memory and the panel. */
#include "controller_ui.h"
enum { PG_MIDI=PG_COUNT,PG_CONTROLS };
#include "smk_midi_layout.h"
#include "amber_mode.h"
static unsigned controller_releasing, controller_menu, controller_drain;
static void controller_suspend(void){
    unsigned irq=fm1__lock();
    mm_on=1;
    fm1__unlock(irq);
    pending_off=0;
    arp_r=arp_w;ev_r=ev_w;
    memset(local_sent,0,sizeof local_sent);
    memset(local_key,0,sizeof local_key);
    xp_down=xp_notice=0;xp_at=xp_pitch=0;
    xp_restore();ks_all_off(engine);ks_sustain(engine,0);
    static const unsigned ids[]={P_CUTOFF,P_RES,P_DRIVE,P_MX_FB};
    for(unsigned i=0;i<4;i++)ks_param(engine,ids[i],panel.p[ids[i]]);
    seq_cursor=-1;incoming_pedal=physical_pedal=0;
    gain_q12=0;kf_flush_start();flushing=1;
    smk_pedal.blocked=1;smk_pedal.down=0;
    controller_releasing=controller_menu=controller_drain=0;
    while(smk_pad_take()>=0){}while(smk_extkey_take()>=0){}
}
#include "smk_midi_mode_ui.h"
static void controller_discard(void){
    uint32_t rel;fm1_input_edges(&rel);
    while(smk_extkey_take()>=0){}while(smk_pad_take()>=0){}
    for(unsigned e=0;e<8;e++)fm1_enc_take(e);
    mm_discard_midi();
}
static int controller_service(void){
    if(mm_on){
        if(controller_releasing){
            controller_discard();mm_service();
            if(mm_panic_left || mm_r!=mm_w)return 1;
            if(!controller_drain){controller_drain=fm1_ms;return 1;}
            if(fm1_ms-controller_drain<250u)return 1;
#ifdef OBV_WIRELESS_MIDI
            native_stop();native_radios=0;
#endif
            controller_releasing=0;mm_wait_release=1;RING_PUBLISH();mm_on=0;
            return 1;
        }
        if(smk_battery_poll())mm_full_dirty();
        mm_poll();return 1;
    }
    if(mm_wait_release){
        controller_discard();
        if(fm1_in.buttons||fm1_in.keys)return 1;
        for(unsigned p=0;p<16;p++)if(fm1_in.pad_st[p])return 1;
        for(unsigned e=0;e<8;e++)tribute_edges[e]=0;
        for(unsigned f=0;f<4;f++){pickup[f]=0;fader_prev[f]=fm1_in.fader[f];}
        smk_pedal.blocked=1;smk_pedal.down=0;ext_clock=0;
        goto_page(PG_PLAY);ui_dirty=1;
        mm_wait_release=0;return 1;
    }
    if(controller_menu){
        uint32_t rel,b=fm1_input_edges(&rel);
        int step=fm1_enc_take(0);
        for(unsigned i=1;i<8;i++)fm1_enc_take(i);
        poll_notes();poll_wheels();
        if(page!=PG_GLOBAL){controller_menu=0;ui_dirty=1;return 1;}
        /* GLOBE first can open this menu before PLAY arrives. */
        if((b&(1u<<BTN_PLAY)) && (fm1_in.buttons&(1u<<BTN_GLO))){
            controller_menu=0;send_panic();ui_dirty=1;return 1;
        }
        if(step && mm_mode_target!=(unsigned)(step>0)){mm_mode_target=step>0;amber_mode_draw();}
        if(b&((1u<<BTN_GLO)|(1u<<BTN_HOME)|(1u<<BTN_SEL))){
            if(b&(1u<<BTN_GLO))goto_page(PG_GLOBAL);
            if(b&(1u<<BTN_HOME))goto_page(PG_PLAY);
            controller_menu=0;ui_dirty=1;
            for(unsigned e=0;e<8;e++)tribute_edges[e]=0;
        }else if((b&(1u<<BTN_PLAY))&&mm_mode_target)mm_enter();
        return 1;
    }
    return 0;
}
static int controller_entry(unsigned b){
    if(page!=PG_GLOBAL || !(b&((1u<<BTN_SEL)|(1u<<BTN_GLO))) ||
       (fm1_in.buttons&(1u<<BTN_PLAY)))return 0;
    if(seq_record||fault_muted||save_mute||lab_session||lab_owned){say("FINISH REC / LAB");return 1;}
    controller_menu=1;mm_mode_target=0;amber_mode_draw();return 1;
}
