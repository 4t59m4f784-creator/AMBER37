/* SPDX-License-Identifier: GPL-3.0-only
 * Factory-only loader. Stock application bytes occupy the complete program area. */
#include "../src/amber_layout.h"
#include "../src/amber_program.h"
static uint32_t am_crc(const uint8_t *p, unsigned n){
    uint32_t c=~0u;
    while(n--){
        c^=*p++;
        for(unsigned i=0;i<8;i++) c=(c>>1)^(0xedb88320u & (0u-(c&1u)));
    }
    return ~c;
}
static uint32_t am_u32(const uint8_t *p){
    return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
static int am_page(const uint8_t *p){
    return am_u32(p)==0x59474e44u && am_u32(p+4)==3628u &&
        am_u32(p+12)==0x31375041u && p[20]<32 && p[21] && p[22]==1 &&
        am_u32(p+8)==am_crc(p+12,3628);
}
static int am_blank(const uint8_t *p){
    for(unsigned k=0;k<4096;k++)if(p[k]!=255)return 0;
    return 1;
}

/* Block interrupted SMKSYNTH restores and prevent accidental use as an Amber update.
 * Factory pages written before a power failure need to be accepted on retry. */
static int am_migrate(uint32_t fl_off,uint8_t *src,uint8_t *tmp){
    (void)fl_off;(void)tmp;
    if(ldr_fread(0x55000u,src,4096))return -8;
    if(!memcmp(src,"SMKRST2!",8))return -17;
    for(unsigned at=0x30000u;at<AM_FIRST;at+=4096u){
        if(ldr_fread(at,src,4096))return -8;
        if(am_page(src))return -20;
    }
    return 0;
}
