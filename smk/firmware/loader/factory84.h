/* SPDX-License-Identifier: GPL-3.0-only
 * Destructive first install from stock V016 only. Never linked into the booting synth.
 * Stage the entire factory payload in RAM until transport CRC passes. */
static uint8_t factory_seed[10][4096];
static const uint32_t factory_crc[]={
#include "seed84_crc.h"
};
_Static_assert(sizeof factory_crc==40 && AM_FIRST==0x41000u && AM_END==0x54000u,"R84 SMK layout");
static int factory_commit(uint32_t at,const uint8_t *p,uint8_t *cur){
    if((at&4095u) || !((at>=AM_FIRST && at<AM_END) || at==0xb5000u || at==0xb6000u))return -18;
    if(ldr_fread(at,cur,4096))return -8;
    if(p && ota_memeq(cur,p,4096))return 0;
    if(!am_blank(cur)){
        if(ldr_erase(at))return -9;
        ota_idle();
        if(ldr_fread(at,cur,4096)||!am_blank(cur))return -11;
    }
    if(!p)return 0;
    /* Commit header last. All writes stay within one NOR page. */
    if(ldr_prog(at+12,p+12,244))return -10;
    for(unsigned k=256;k<4096;k+=256){
        ota_idle();
        if(ldr_prog(at+k,p+k,256))return -10;
    }
    if(ldr_fread(at,cur,4096)||!ota_memeq(cur+12,p+12,4084))return -11;
    if(ldr_prog(at,p,12))return -10;
    if(ldr_fread(at,cur,4096)||!ota_memeq(cur,p,4096))return -11;
    return 0;
}
static int factory_install(uint8_t *cur){
    for(unsigned g=0;g<10;g++){
        ota_idle();
        if(am_crc(factory_seed[g],4096)!=factory_crc[g])return -18;
    }
    for(unsigned g=0;g<19;g++){
        uint8_t *p=g<8?factory_seed[g]:g<16?factory_seed[8]:0;
        if(g>=8 && g<16){
            ota_wr32(p+16,g+1);p[20]=g;
            ota_wr32(p+8,am_crc(p+12,3628));
        }
        int rc=factory_commit(AM_FIRST+4096*g,p,cur);
        if(rc)return rc;
    }
    int rc=factory_commit(0xb5000u,factory_seed[9],cur);
    return rc?rc:factory_commit(0xb6000u,0,cur);
}
