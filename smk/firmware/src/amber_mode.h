/* SPDX-License-Identifier: GPL-3.0-only
 * Third GLOBE page. PLAY confirms K1, the OCT chord is direct.
 * Integer pixels on the Amber LCD grid. No extra frame or audio state. */
static void amber_mode_draw(void){
    cv_begin(240,56,KC_BG);
    cv_label(14,8,APP_NAME,KC_ACCENT);
    smk_battery_icon(201,10);
    cv_rect(14,30,212,1,KC_LINE);
    cv_rect(12,33,216,18,KC_ACCENT);
    cv_lcd_text_on(14,35,"3/3 MODE",KC_BG,KC_ACCENT);
    cv_lcd_text_on(130,35,"ACTIVE SYNTH",KC_BG,KC_ACCENT);
    panel_blit(0);
    cv_begin(240,120,KC_BG);
    /* A 270-degree sweep with a single detent at either end. */
    for(int y=-19;y<=19;y++)for(int x=-19;x<=19;x++){
        int d=x*x+y*y, px=119+2*x,py=45+2*y;
        if(d<225){
            int dx=mm_mode_target?x:-x;
            unsigned pointer=dx>=0 && y>=0 && dx-y>=-1 && dx-y<=1 && d<158;
            cv_rect(px,py,2,2,pointer||d<=3?KC_BG:KC_INK);
        }else if(d>=296 && d<=362 && (y<=0 || x>=y || -x>=y)){
            cv_rect(px,py,2,2,mm_mode_target || (x<0 && -x<=y+2)?KC_ACCENT:KC_LINE);
        }
    }
    const char *label=mm_mode_target?"MIDI":"SYNTH";
    int start=120-(mm_mode_target?34:43);
    for(;*label;label++,start+=18){
        const uint8_t *rows=LCD_DOTS[(unsigned)*label-' '];
        for(unsigned y=0;y<7;y++)for(unsigned x=0;x<5;x++)
            if(rows[y]&(16u>>x))cv_rect(start+3*x,91+3*y,3,3,KC_ACCENT);
    }
    panel_blit(56);
    cv_begin(240,64,KC_BG);
    cv_rect(14,0,212,1,KC_LINE);
    cv_label(14,9,"K1  SELECT",KC_INK);
    cv_label(146,9,"PATCH EXIT",KC_DIM);
    const char *action=(uh.on||uh.want)?"USB HOST OFF FIRST":mm_mode_target?"PLAY  ENTER MIDI":"HOLD OCT- + OCT+  1S";
    cv_label(120-lcd_text_width(action)/2,37,action,KC_ACCENT);
    panel_blit(176);
}
