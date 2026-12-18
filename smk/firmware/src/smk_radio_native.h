/* SPDX-License-Identifier: GPL-3.0-only */
/* The opt-in AC1 radio build reuses the own stacks from fm1-base, while AC1
 * retains its panel, USB, synthesizer, flash layout and audio core selection. */
#include "smk_wireless_midi.h"
#include "smk_radio_power.h"
#include "fm1_clock.h"
#define FM1B_BLE 1
#define FM1B_BLE_OWN 1
#define FM1B_WIFI 1
#define FM1B_WIFI_OWN 1
#define FM1B_WIFI_AP 1
#define FM1B_WIFI_MEM 0
#define FM1B_WIFI_JANK 0
#define FM1_RF_WIFI_IQ 1
#define BLE_DIAG 0
#define PLAT_SMK37 1
#define APP_WIFI_STORE
#define APP_BLE_STORE
#define BLE_DEVICE_NAME "AMBER37"
#define BLE_NAME_HEX 0
#include "plat.h"

uint32_t plat_ticks24(void) { return fm1_ticks(); }
uint32_t plat_ms(void) { return fm1_ms; }
static uint32_t fm1_uptime_ms(void) { return fm1_ms; }
const uint8_t *plat_chip_uid(void) { return 0; }
uint32_t plat_midi_count(int port,int out) { (void)port; (void)out; return 0; }
uint32_t plat_midi_ago(int port,int out) { (void)port; (void)out; return 0; }
int app_ble_load(struct plat_ble_rec *record) { (void)record; return 0; }
int app_ble_save(const struct plat_ble_rec *record) { (void)record; return 0; }

#include "wifi_nets.h"
static struct wn_store native_wifi_store;
void *app_wifi_store(void) { return &native_wifi_store; }
void app_wifi_store_dirty(void) {}

#include "plat_lock.c"
#include "radio.c"
#include "wifi_own.c"

_Static_assert(sizeof(struct wn_store)==sizeof native_wifi_store,"Wi-Fi store layout");
static SmkWirelessMidi native_wireless;
static SmkMidiQueue native_cable;
enum { NATIVE_WIFI=1u, NATIVE_BLE=2u };
static uint8_t native_radios, native_running;
static bool native_initialized, native_active, native_rails_ready;
static char native_ip[16];

static bool native_wifi_error;
#include "smk_wifi_persist.h"

static void native_datagram(void *receiver,uint32_t ip,uint16_t port,const uint8_t *packet,
                            uint32_t size,int64_t at_us)
{
    (void)at_us;
    smk_wireless_udp_receive(receiver,ip,port,packet,size);
}

static bool native_udp_open(void *context,uint16_t port,SmkRadioReceive receive,void *receiver)
{
    (void)context;
    if (receive!=smk_wireless_udp_receive) return false;
    /* The main loop dispatches datagrams outside audio and BLE IRQs. */
    return plat_net_udp_open(port,native_datagram,receiver)==0;
}

static void native_udp_close(void *context,uint16_t port)
{
    (void)context;
    plat_net_udp_close(port);
}

static bool native_udp_send(void *context,uint16_t local,SmkRtpPeer peer,
                            const uint8_t *packet,size_t size)
{
    (void)context;
    return plat_net_udp_send(local,peer.address,peer.port,packet,size)==0;
}

static bool native_ble_send(void *context,SmkMidiPacket packet)
{
    (void)context;
    if (!ble_midi_out_room(TO_BLE_HOST)) return false;
    const uint32_t status=packet.status;
    const uint32_t bytes=(status>>4) | status<<8 |
                         (uint32_t)packet.first<<16 | (uint32_t)packet.second<<24;
    ble_midi_tap(bytes,TO_BLE_HOST);
    return true;
}

static bool native_cable_send(void *context,SmkMidiPacket packet)
{
    (void)context;
    if (!smk_tx_ready()) return false;
    smk_tx_message(packet.status,packet.first,packet.second);
    return true;
}

static void native_init(void)
{
    if (native_initialized) return;
    const SmkRadioTransport backend={native_udp_open,native_udp_close,native_udp_send,native_ble_send,0};
    smk_wireless_init(&native_wireless,backend,fm1_ticks() ^ 0x534d4b52u);
    native_initialized=true;
}

static void native_radio_power(void)
{
    /* Preserve the stock reference's supply order. MIDI mode is already
     * silent here. The adjustment precedes RF calibration on first use. */
    uint32_t state=plat_lock();
    for (unsigned attempt=0;attempt<3;attempt++) {
        fm1_vdc14_raise(7);
        fm1_sysvdd_raise(15);
        if (fm1_vdc14()==7 && fm1_sysvdd()==15) break;
    }
    fm1_power_stock();
    native_rails_ready=fm1_vdc14()==7 && fm1_sysvdd()==15 && fm1_clock_stock()>=0;
    plat_unlock(state);
}

static void native_ble_off(void)
{
    if (native_wireless.ble_up) {
        smk_midi_queue_flush(&native_wireless.bluetooth);
        smk_midi_queue_drain(&native_wireless.bluetooth,native_ble_send,0);
        ble_poll();
    }
    plat_ble_enable(0);
    smk_wireless_ble(&native_wireless,false);
}

static void native_stop(void)
{
    if (!native_active) return;
    smk_wireless_wifi(&native_wireless,false);
    native_ble_off();
    plat_wifi_mode(WIFI_MODE_OFF);
    wifi_poll();
    smk_midi_queue_flush(&native_cable);
    native_running=0;
    native_active=false;
    native_ip[0]=0;
    radio_clean_exit();
}

static void native_ap_name(void)
{
    own_store_load();
    if (!wn_st.ap.ssid_len) amber_ap_name(&wn_st);

}

static void native_wifi_apply(void)
{
    smk_wireless_wifi(&native_wireless,false);
    plat_wifi_mode(WIFI_MODE_OFF);
    wifi_poll();
    native_wifi_error=false;
    if (native_radios&NATIVE_WIFI) {
        native_ap_name();
        native_wifi_error=!native_wifi_provision();
        if (!native_wifi_error) plat_wifi_mode(WIFI_MODE_AP);
    }
}

static void native_poll(void)
{
    smk_midi_queue_drain(&native_cable,native_cable_send,0);
    if (!smk_controller_active || !native_radios || !native_rails_ready) {
        native_stop();
        return;
    }
    if (!native_active) {
        native_init();
        plat_ble_enable(0);
        native_active=true;
    }
    const unsigned changed=native_radios^native_running;
    if (changed&NATIVE_BLE) {
        if (native_radios&NATIVE_BLE) {
            plat_ble_enable(1);
            plat_ble_start();
        } else native_ble_off();
    }
    if (changed&NATIVE_WIFI)
        native_wifi_apply();
    native_running=native_radios;
    if (native_radios&NATIVE_WIFI) {
        native_wireless.milliseconds=fm1_ms;
        wifi_poll();
    }
    ble_poll();
    /* Consume inbound BLE from the stack only. The controller never routes it. */
    uint32_t packet,from;
    for (unsigned i=0;i<16 && ble_midi_in(&packet,&from);i++) {}
    const uint32_t ip=(native_radios&NATIVE_WIFI) && plat_wifi_ap_state()==WIFI_AP_UP
        ? plat_wifi_ip() : 0;
    smk_wireless_wifi(&native_wireless,ip!=0);
    smk_wireless_ble(&native_wireless,(native_radios&2u) && plat_ble_connected());
    smk_wireless_poll(&native_wireless,fm1_ms);
    if (ip) {
        char *out=native_ip;
        for (unsigned i=0;i<4;i++) {
            if (i) *out++='.';
            out=put_dec(out,(ip>>(8*i))&255u);
        }
        *out=0;
    } else native_ip[0]=0;
}

static bool native_output_ready(void)
{
    /* Preserve USB/TRS behavior with radio features off. During transport
     * overlap, the cable has its own queue and cannot gate USB or wireless. */
    return native_active || midi_send_ready();
}

static void native_controller_send(uint32_t status,uint32_t first,uint32_t second)
{
    if (!native_active || !smk_controller_active) {
        midi_send(status,first,second);
        return;
    }
    const SmkMidiPacket packet={(uint8_t)status,(uint8_t)first,(uint8_t)second};
    midi_out_event((status>>4) | status<<8 | (first&127u)<<16 | (second&127u)<<24);
    smk_midi_queue_push(&native_cable,packet);
    smk_wireless_controller_event(&native_wireless,packet);
}

static int native_radio_config(void)
{
    const uint8_t *request;
    uint32_t length;
    if (!ota_frame_get(&request,&length) || length<6 || memcmp(request,"\x7dSMKR",5))
        return 0;
    unsigned result=0;
    const unsigned cmd=request[5];
    if (!smk_controller_active) result=1;
    else if (!native_rails_ready) result=4;
    else if (cmd==2 && length==7 && request[6]<=3) native_radios=request[6];
    else if (cmd!=3 || length!=6) result=2;
    ota_frame_done();
    unsigned wifi_state=WIFI_OFF;
    if (native_radios&NATIVE_WIFI) {
        const int ap=plat_wifi_ap_state();
        wifi_state=native_wifi_error || ap==WIFI_AP_FAILED ? WIFI_FAILED : native_ip[0] ? WIFI_CONNECTED : WIFI_STARTING;
    }
    uint8_t response[30]={0xf0,0x7d,'S','M','K','R',(uint8_t)(cmd|64u),(uint8_t)result,
                          native_radios,(uint8_t)native_wireless.rtp.connected,
                          (uint8_t)native_wireless.ble_up,(uint8_t)wifi_state,
                          (uint8_t)plat_wifi_fail()};
    unsigned end=13;
    for (unsigned i=0;native_ip[i] && i<sizeof native_ip-1;i++)
        response[end++]=(uint8_t)native_ip[i];
    response[end++]=0xf7;
    ota_wire_send(response,end);
    return 1;
}
