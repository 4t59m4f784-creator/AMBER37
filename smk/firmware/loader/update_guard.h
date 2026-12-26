/* SPDX-License-Identifier: GPL-3.0-only
 * All accepted sources share the same program boundary. No program migration. */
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
static unsigned am_at(unsigned i){return 0x30000u+i*4096u;}
static int am_migrate(uint32_t fl_off,uint8_t *src,uint8_t *tmp){
    static const uint32_t source_crc[][AM_SHIFT]={
#ifdef AMBER_ELITE
    {0x24ae7c9au, 0x471505deu, 0xd5f75bd6u, 0x982f34ceu, 0x464a2759u, 0xb78dbfacu, 0xdc4eab9eu, 0xeb994c38u, 0xad4e8e70u, 0x0631d1ebu, 0x49e08b1cu, 0xbda80331u, 0xeb0dd6cfu, 0x8bad0b76u, 0xb4fd5653u, 0x002c3587u, 0x08799733u},
    /* R92 release and R93 lab. Accept only the matching model. */
    {0x7781e1bau, 0xbba77c58u, 0xd5a7fadau, 0x14a0bdcau, 0x69708187u, 0xc35638e8u, 0xf7a73e82u, 0x5f3ab520u, 0xaedc1398u, 0x09afe2abu, 0x432cdfa3u, 0x2a6100a3u, 0x9dc9aa2eu, 0xe7436204u, 0xf772e386u, 0x06aba851u, 0x3a299234u},
    {0x12210819u, 0x356a80e8u, 0x815f7c1cu, 0x08a4352cu, 0xc5d88c48u, 0xfc05ff56u, 0xe5eeb864u, 0x971c618du, 0xd3c6442au, 0x47a6fce8u, 0x8c30b7ebu, 0x3db26d1fu, 0xdcf8ca40u, 0xe22b7460u, 0x7c07090bu, 0x49479784u, 0x3a299234u},
#else
    {0x1d1adb6eu, 0x6f4c93f2u, 0xc5585ebdu, 0x450b60abu, 0xbeb61b4bu, 0xaf5631c9u, 0x17bced29u, 0xdabf8b52u, 0xdf5b8652u, 0xf351b887u, 0x502cc09du, 0xd12f051bu, 0x67d72ce9u, 0x9076cd7au, 0x9352ed64u, 0x4e3e23dau, 0x2ac07d27u},
    /* R92 release and R93 lab. Accept only the matching model. */
    {0x479c8603u, 0xb66575ccu, 0xb0275d0bu, 0x96032e73u, 0x4c4c0801u, 0x20b5c603u, 0x77d639a3u, 0x8a2c1038u, 0x9dbc43f5u, 0x11a80fefu, 0xd44cd93au, 0x900b22ffu, 0x4de8bcfcu, 0xca6c2f0eu, 0x8dbbebddu, 0x84ddcc20u, 0x3a299234u},
    {0x1d98b55eu, 0xa4972cc7u, 0x669687ceu, 0x386c0ae9u, 0x20b3f81fu, 0x763b2124u, 0x3878a606u, 0x9244d39cu, 0xf132d4a6u, 0x1a7890f3u, 0x24dccccau, 0xe84150a1u, 0x40a67b1fu, 0xa9fef0ddu, 0xee014865u, 0xea632b9cu, 0x3a299234u},
    {0x20de6d89u, 0xdeb6a785u, 0x8bc93125u, 0x0ef984d3u, 0xe7345b93u, 0x1f6008f6u, 0xc525c4a8u, 0x9e1fc840u, 0xd8f0ba46u, 0xae0b0b2au, 0x1a06f34cu, 0x9c946f46u, 0x082958bbu, 0x299464e3u, 0xe26c5938u, 0x29dd6830u, 0x3a299234u},
#endif
    };
    for(unsigned i=0;i<AM_SHIFT;i++){
        unsigned at=am_at(i);
        if(ldr_fread(at,src,4096))return -8;
        uint32_t crc=am_crc(src,4096);
        unsigned known=0;
        for(unsigned k=0;k<sizeof(source_crc)/sizeof(source_crc[0]);k++)
            known |= crc==source_crc[k][i];
        if(known || am_blank(src))continue;
        /* Retry after interruption. Only erased or destination bytes. */
        if(am_page(src))return -20;
        for(unsigned k=0;k<4096;k+=512)
            if(ota_read(fl_off+at+k,tmp+k,512))return -7;
        for(unsigned k=0;k<4096;k++)
            if(src[k]!=255 && src[k]!=tmp[k])return -20;
    }
    return 0;
}
