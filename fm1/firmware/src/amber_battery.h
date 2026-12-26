/* SPDX-License-Identifier: GPL-3.0-only
 * FM-1 PB1 / ADC3. Thresholds and 4-count hysteresis per Charles Vestal's
 * fm1-base/device/plat_fm1.c (1842e0b8, stock FM-1 scale). Raw level only.
 * USB enumeration does not indicate battery capacity or charge state. */
#pragma once
static int bat_level=-1;
static unsigned bat_q, bat_fail, bat_at;
static int bat_sample(int raw){
    int before=bat_level;
    if(raw<=0 || raw>=1023){
        if(++bat_fail>=4){bat_fail=4;bat_level=-1;bat_q=0;}
    }else{
        bat_fail=0;
        bat_q=bat_q?(bat_q*7u+(unsigned)raw*8u+4u)/8u:(unsigned)raw*8u;
        int value=(int)(bat_q>>3);
        if(bat_level<0)bat_level=(value>=531)+(value>=561)+(value>=591);
        else{
            while(bat_level<3 && value>=535+30*bat_level)++bat_level;
            while(bat_level>0 && value<527+30*(bat_level-1))--bat_level;
        }
    }
    return before!=bat_level;
}
static void bat_draw(void){
    int x=128,y=10;
    uint16_t color=bat_level<0?KC_DIM:bat_level==0?KC_ALERT:KC_INK;
    cv_rect(x,y,23,13,color);cv_rect(x+23,y+4,3,5,color);
    cv_rect(x+1,y+1,21,11,KC_BG);
    if(bat_level<0)cv_rect(x+7,y+6,9,1,color);
    else if(!bat_level)cv_rect(x+3,y+3,2,7,color);
    else for(int i=0;i<bat_level;i++)cv_rect(x+3+6*i,y+3,5,7,color);
}
