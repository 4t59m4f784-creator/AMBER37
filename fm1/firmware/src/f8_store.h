/* SPDX-License-Identifier: GPL-3.0-only
 * FM-1 only. Boot scanner reads old data in place, never writes it.
 * Reclaim only erased sectors or exact address-specific padding CRCs. */
#define F8_LO 0x78000u
#define F8_BANK 0x7c000u
#define F8_HI 0x90000u
static int f8_padding(uint32_t at,uint32_t crc){
    static const uint32_t expected[24]={ /* F6/F7 encrypted unused app bytes */
        0x76406803u, /* 0x78000 */
        0x340d0bdbu, /* 0x79000 */
        0xd35e188bu, /* 0x7a000 */
        0x91137b53u, /* 0x7b000 */
        0xbb4fc3f9u, /* 0x7c000 */
        0xf902a021u, /* 0x7d000 */
        0x1e51b371u, /* 0x7e000 */
        0x5c1cd0a9u, /* 0x7f000 */
        0x7c36989cu, /* 0x80000 */
        0x3e7bfb44u, /* 0x81000 */
        0xd928e814u, /* 0x82000 */
        0x9b658bccu, /* 0x83000 */
        0x6b3d17eeu, /* 0x84000 */
        0x29707436u, /* 0x85000 */
        0xce236766u, /* 0x86000 */
        0x8c6e04beu, /* 0x87000 */
        0xac444c8bu, /* 0x88000 */
        0xee092f53u, /* 0x89000 */
        0x095a3c03u, /* 0x8a000 */
        0x4b175fdbu, /* 0x8b000 */
        0x614be771u, /* 0x8c000 */
        0x230684a9u, /* 0x8d000 */
        0xc45597f9u, /* 0x8e000 */
        0x8618f421u, /* 0x8f000 */
    };
    return at>=F8_LO && at<F8_HI && !(at&4095u) && expected[(at-F8_LO)/4096u]==crc;
}
