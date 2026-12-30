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
    /* Amber R98 Elite (19876). */
    {0x892cb607u, 0x843376d3u, 0xb84c698eu, 0x18eae8bfu, 0xf587a53fu, 0x99730788u, 0x24cadb15u, 0x021855ceu, 0x21e4fdfcu, 0xf7d43eafu, 0x046e6059u, 0x85d69fceu, 0x93edd4bbu, 0xe34005ccu, 0x9797de1eu, 0xb57b477cu, 0x3a299234u},
    /* Amber R97 Elite (19874). */
    {0x43a7e2feu, 0x7b6c7df6u, 0x9b2f50e4u, 0xa2aa9181u, 0xdb6f7fb5u, 0x57e13d5bu, 0xce9d2512u, 0xf68d2ce9u, 0x7588feb3u, 0xd0a6c854u, 0xb1a88df5u, 0xd8435bb5u, 0xfae6622cu, 0x821282c2u, 0x4ff83676u, 0x8fdb1b6du, 0x3a299234u},
    /* Amber R96 Elite (19872). */
    {0xdde74da5u, 0x4322a28du, 0xf8a9d59au, 0x2ee64034u, 0x5cade62du, 0x1f6c4c2du, 0x2e534fb9u, 0x7ca3c8dbu, 0x807a42b4u, 0xfbe33b94u, 0x7b628e3bu, 0xf00a2d9du, 0x547e6280u, 0x43230308u, 0x358224beu, 0x4d724d79u, 0x3a299234u},
    /* Amber R95 Elite (19870), verified stock layout of the Amber app. */
    {0xf824503bu, 0x1f92b6edu, 0x110ae68fu, 0x31567345u, 0x829e31dcu, 0x0d87e702u, 0xca81e69cu, 0x4621333eu, 0x286fee9eu, 0xa0bb9a96u, 0x27c09e3eu, 0xe69c99acu, 0xa9f70ceau, 0x66a8b095u, 0xff43f32fu, 0x14a71072u, 0x3a299234u},
    {0x24ae7c9au, 0x471505deu, 0xd5f75bd6u, 0x982f34ceu, 0x464a2759u, 0xb78dbfacu, 0xdc4eab9eu, 0xeb994c38u, 0xad4e8e70u, 0x0631d1ebu, 0x49e08b1cu, 0xbda80331u, 0xeb0dd6cfu, 0x8bad0b76u, 0xb4fd5653u, 0x002c3587u, 0x08799733u},
    /* R92 release and R93 lab. Accept only the matching model. */
    {0x7781e1bau, 0xbba77c58u, 0xd5a7fadau, 0x14a0bdcau, 0x69708187u, 0xc35638e8u, 0xf7a73e82u, 0x5f3ab520u, 0xaedc1398u, 0x09afe2abu, 0x432cdfa3u, 0x2a6100a3u, 0x9dc9aa2eu, 0xe7436204u, 0xf772e386u, 0x06aba851u, 0x3a299234u},
    {0x12210819u, 0x356a80e8u, 0x815f7c1cu, 0x08a4352cu, 0xc5d88c48u, 0xfc05ff56u, 0xe5eeb864u, 0x971c618du, 0xd3c6442au, 0x47a6fce8u, 0x8c30b7ebu, 0x3db26d1fu, 0xdcf8ca40u, 0xe22b7460u, 0x7c07090bu, 0x49479784u, 0x3a299234u},
#else
    /* Amber R98 Pro (19876). */
    {0x892cb607u, 0xa2412b97u, 0xceca8fabu, 0x55e529b0u, 0xf587a53fu, 0x99730788u, 0x24cadb15u, 0x021855ceu, 0x21e4fdfcu, 0xf7d43eafu, 0x046e6059u, 0x85d69fceu, 0x93edd4bbu, 0xe34005ccu, 0x9797de1eu, 0xe99b408cu, 0x3a299234u},
    /* Amber R97 Pro (19874). */
    {0xa231ab7du, 0xdd368270u, 0xa1440503u, 0x7cad52bau, 0x80594900u, 0x1207c289u, 0x7c662379u, 0x78fdf639u, 0x9155029bu, 0x2aba186eu, 0x71007c4du, 0xe84d2820u, 0x5ef665e0u, 0x67ead890u, 0xb6d0f1b3u, 0x7f25c804u, 0x3a299234u},
    /* Amber R96 Pro (19872). */
    {0xdde74da5u, 0xb6df7aaeu, 0xc313205fu, 0xb5ad5ee8u, 0x5cade62du, 0x1f6c4c2du, 0x2e534fb9u, 0x7ca3c8dbu, 0x807a42b4u, 0xfbe33b94u, 0x7b628e3bu, 0xf00a2d9du, 0x547e6280u, 0x43230308u, 0x358224beu, 0xc21d9bdau, 0x3a299234u},
    /* Amber R95 Pro (19870), verified stock layout of the Amber app. */
    {0x1222fe2du, 0xd7ecba25u, 0x600e6e39u, 0xdae6c744u, 0x7d1be5f4u, 0x002a1093u, 0xf02af2dbu, 0xdd02d936u, 0xa8f1ac2bu, 0x23629068u, 0x1a963268u, 0xeeb71f61u, 0x3f445390u, 0xcb9f3e7bu, 0x74c4fe26u, 0x58988195u, 0x3a299234u},
    {0x1d1adb6eu, 0x6f4c93f2u, 0xc5585ebdu, 0x450b60abu, 0xbeb61b4bu, 0xaf5631c9u, 0x17bced29u, 0xdabf8b52u, 0xdf5b8652u, 0xf351b887u, 0x502cc09du, 0xd12f051bu, 0x67d72ce9u, 0x9076cd7au, 0x9352ed64u, 0x4e3e23dau, 0x2ac07d27u},
    /* R92 release and R93 lab. Accept only the matching model. */
    {0x479c8603u, 0xb66575ccu, 0xb0275d0bu, 0x96032e73u, 0x4c4c0801u, 0x20b5c603u, 0x77d639a3u, 0x8a2c1038u, 0x9dbc43f5u, 0x11a80fefu, 0xd44cd93au, 0x900b22ffu, 0x4de8bcfcu, 0xca6c2f0eu, 0x8dbbebddu, 0x84ddcc20u, 0x3a299234u},
    {0x1d98b55eu, 0xa4972cc7u, 0x669687ceu, 0x386c0ae9u, 0x20b3f81fu, 0x763b2124u, 0x3878a606u, 0x9244d39cu, 0xf132d4a6u, 0x1a7890f3u, 0x24dccccau, 0xe84150a1u, 0x40a67b1fu, 0xa9fef0ddu, 0xee014865u, 0xea632b9cu, 0x3a299234u},
    /* Verified R94 Pro application sectors only (no user data). */
    {0x0234e59fu, 0x40798647u, 0xa72a9517u, 0xe567f6cfu, 0xb1393366u, 0xf37450beu, 0x142743eeu, 0x566a2036u, 0x76406803u, 0x340d0bdbu, 0xd35e188bu, 0x91137b53u, 0xbb4fc3f9u, 0xf902a021u, 0x1e51b371u, 0x5c1cd0a9u, 0x3a299234u},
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
