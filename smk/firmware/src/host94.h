/* SPDX-License-Identifier: GPL-3.0-only */
/* Volatile, local-only opt-in. No boot flag and no extra settings sector. */
static unsigned host_state;
static const char *host_label(void){
    return !usb_host_active()?"OFF":usb_host_connected()?(uh.out_mps?"I/O":"IN"):
        host_state==UH_MSG_LOW?"LOW":host_state==UH_MSG_NOMIDI?"NO IN":"WAIT";
}
static void host_release(void){
    sync_pending=sync_count=ext_clock=trs_external=0;
    if(incoming_pedal){incoming_pedal=0;queue_event(0xB0,64,physical_pedal);}
    if(host_ctl&1)queue_event(0xE0,0,64);
    if(host_ctl&2)queue_event(0xB0,1,0);
    if(host_ctl&4)queue_event(0xD0,0,0);
    host_ctl=0;
    host_drain=128;
    host_release_notes();
}
static void host_toggle(void){
    if(!uh.on){
        if(usb.config || usb.ota_req || usb.uboot_req ||
           sx_ready || sx_busy || lab_owned || save_mute || fault_muted || seq_record || host_drain){
            say("UNPLUG USB / STOP REC");return;
        }
    }
    usb_host_switch(!uh.on);
    ui_dirty=1;
}
static void host_notice(void){
    unsigned e=usb_host_message();
    if(e==UH_MSG_OFF || e==UH_MSG_LOST)host_release();
    if(e==UH_MSG_ON)sync_pending=sync_count=ext_clock=0;
    host_state=e;
    say(e==UH_MSG_TXOFF?"USB OUT ERROR":e==UH_MSG_MIDI?"USB MIDI READY":e==UH_MSG_OFF?"USB HOST OFF":
        e==UH_MSG_NOMIDI?"NO MIDI INPUT":e==UH_MSG_LOW?"LOW SPEED":
        e==UH_MSG_LOST?"USB MIDI LOST":"USB HOST ON");
    ui_dirty=1;
}
