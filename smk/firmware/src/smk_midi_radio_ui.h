/* SPDX-License-Identifier: GPL-3.0-only */
/* Included by the controller UI, after the canvas and radio back end. */

enum { MM_WIFI_OFF, MM_WIFI_STARTING, MM_WIFI_READY, MM_WIFI_ERROR };

static void mui_radio_icon(int x, int y, bool bluetooth, uint16_t color)
{
    if (bluetooth) {
        cv_line2(x,y-19,x,y+19,color);
        cv_line2(x,y-19,x+11,y-9,color);
        cv_line2(x+11,y-9,x-11,y+11,color);
        cv_line2(x,y+19,x+11,y+9,color);
        cv_line2(x+11,y+9,x-11,y-11,color);
    } else {
        for (int r=10;r<=24;r+=7)
            for (int dy=-r;dy<=0;dy++)
                for (int dx=dy;dx<=-dy;dx++) {
                    const int d=dx*dx+dy*dy;
                    if (d<=r*r && d>=(r-2)*(r-2))
                        cv_pset(x+dx,y+16+dy,color);
                }
        cv_disc(x,y+16,2,0,color);
    }
}

static void mui_radio_tile(int x, bool bluetooth, bool on)
{
    const uint16_t color=on ? (bluetooth ? RGB(116,183,255) : RGB(118,223,180)) : C_DIMT;
    cv_rect(x,47,107,139,blend565(C_PANEL,color,on ? 42 : 18));
    mui_border(x,47,107,139,color);
    mui_radio_icon(x+53,91,bluetooth,color);
    zm_center(x+53,132,bluetooth ? "BLUETOOTH" : "WI-FI",16,C_CREAM);
    zm_center(x+53,158,on ? "ON" : "OFF",16,color);
}

static void mui_radio_footer(void)
{
    const unsigned y=198;
    cv_begin(240,240-y,C_PANEL);
    cv_oy=-(int)y;
    cv_rect(8,201,224,1,C_RULE);
    cv_text(8,207,&FONT_S,"< BLUETOOTH",C_CREAM);
    const char *wifi="WI-FI >";
    cv_text(232-text_w(&FONT_S,wifi),207,&FONT_S,wifi,C_CREAM);
    const char *back=mm_radio_view==MM_RADIO_MENU ? "PATCH   MIDI MODE" : "PATCH   WIRELESS MIDI";
    zm_center(120,224,back,16,C_DIMT);
    mui_end(y);
}

static void mui_draw_radio(void)
{
    static unsigned previous_view, previous_radios, previous_wifi;
    static bool previous_link;
    static uint32_t sampled_at;
    const bool full=mm_radio_refresh || mm_radio_view!=previous_view;
    const unsigned radios=native_radios;
    if (!full && radios==previous_radios && fm1_ms-sampled_at<100u) return;
    sampled_at=fm1_ms;
    const bool wifi_on=(radios&NATIVE_WIFI)!=0, ble_on=(radios&NATIVE_BLE)!=0;
    const bool wifi=mm_radio_view==MM_RADIO_WIFI, ble=mm_radio_view==MM_RADIO_BLE;
    const bool menu=mm_radio_view==MM_RADIO_MENU;
    const bool on=wifi ? wifi_on : ble_on;
    const unsigned wifi_state=!wifi_on ? MM_WIFI_OFF :
        !native_rails_ready || native_wifi_error || plat_wifi_ap_state()==WIFI_AP_FAILED ? MM_WIFI_ERROR :
        native_ip[0] ? MM_WIFI_READY : MM_WIFI_STARTING;
    const bool linked=wifi ? wifi_state==MM_WIFI_READY && native_wireless.rtp.connected :
                            ble_on && native_wireless.ble_up;
    const bool header=full || ((radios^previous_radios)&(wifi ? NATIVE_WIFI : NATIVE_BLE));
    const bool body=full || (menu && radios!=previous_radios) ||
        (wifi && wifi_state!=previous_wifi) || (ble && header);
    const bool status=!menu && (body || linked!=previous_link);

    const uint16_t color=wifi ? RGB(118,223,180) : RGB(116,183,255);
    if (full || (!menu && header)) {
        cv_begin(240,42,C_PANEL);
        zm_text(9,7,menu ? "WIRELESS MIDI" : wifi ? "WI-FI" : "BLUETOOTH",24,C_CREAM);
        cv_rect(9,36,222,1,menu ? C_AMBER : color);
        if (!menu) zm_center(211,11,on ? "ON" : "OFF",16,on ? color : C_DIMT);
        mui_end(0);
    }

    if (body) {
        const unsigned y=42;
        cv_begin(240,120,C_PANEL);
        cv_oy=-(int)y;
        if (menu) {
            mui_radio_tile(9,true,ble_on);
            mui_radio_tile(124,false,wifi_on);
        } else if (wifi) {
            cv_text(10,46,&FONT_S,"DIRECT AP",color);
            if (wifi_state==MM_WIFI_READY) {
                char ssid[33]={0}, pass[PLAT_WIFI_AP_KEY_MAX]={0};
                char port[6];
                *put_dec(port,SMK_RTP_BASE_PORT)=0;
                plat_wifi_ap_name(ssid);
                plat_wifi_ap_default_key(pass);
                zm_text(9,60,native_ip,32,C_CREAM);
                cv_text(10,94,&FONT_S,"PORT",C_DIMT);
                zm_text(57,93,port,16,C_CREAM);
                cv_rect(9,114,222,1,C_RULE);
                cv_text(10,122,&FONT_S,"SSID",C_DIMT);
                cv_text(10,144,&FONT_S,"KEY",C_DIMT);
                cv_text(57,122,&FONT_S,ssid,C_CREAM);
                cv_text(57,144,&FONT_S,pass,C_CREAM);
            } else {
                const char *message=wifi_state==MM_WIFI_OFF ? "WI-FI OFF" :
                    wifi_state==MM_WIFI_ERROR ? (native_wifi_error ? "KEY SAVE ERROR" : "WI-FI ERROR") : "STARTING";
                zm_center(120,90,message,28,wifi_state==MM_WIFI_ERROR ? C_RED : C_CREAM);
            }
        } else {
            mui_radio_icon(120,79,true,ble_on ? color : C_DIMT);
            if (ble_on) {
                zm_center(120,110,"DEVICE NAME",16,C_DIMT);
                zm_center(120,132,BLE_DEVICE_NAME,28,C_CREAM);
            } else zm_center(120,132,"BLUETOOTH OFF",20,C_DIMT);
        }
        mui_end(y);
    }

    if (status || (menu && body)) {
        const unsigned y=162;
        cv_begin(240,36,C_PANEL);
        cv_oy=-(int)y;
        if (menu) {
            mui_radio_tile(9,true,ble_on);
            mui_radio_tile(124,false,wifi_on);
        } else if ((wifi && wifi_state==MM_WIFI_READY) || (ble && ble_on)) {
            const char *label=linked ? "MIDI CONNECTED" : wifi ? "WAITING FOR MIDI" : "READY TO PAIR";
            cv_disc(15,179,3,linked ? 0 : 1,linked ? color : RGB(96,176,255));
            zm_text(24,171,label,16,linked ? color : RGB(96,176,255));
        }
        mui_end(y);
    }
    if (full) mui_radio_footer();
    if (full || body || status || (!menu && header)) mm_draw_t=fm1_ms;
    previous_view=mm_radio_view;
    previous_radios=radios;
    previous_wifi=wifi_state;
    previous_link=linked;
    mm_radio_refresh=false;
    mm_screen_dirty=0;
}
