/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of the Felucca update loader (firmware/loader/ldr_core.c): a fake
 * host serves a package over the SysEx protocol, the "device" flash starts as
 * another package's flash.bin (as if that firmware were installed).
 *   ldr_test OLD.fwsc NEW.fwsc
 * With -DBOARD_SMK37=1 (packages from fm1pkg_make.py --board smk37): the SMK-37 Pro windows (app area
 * up to 0x9D000, records 0x9D000..0xBFFFF) and the protected ranges BTIF / USRTRIM 0xC0000..0xC1FFF,
 * USR 0xF4000..0xFDFFF and key_mac 0xFF000 never touched, even with a valid-looking record in them. */
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FELUCCA_OTA_DRYRUN 0
#if BOARD_SMK37
#ifndef FELUCCA_ID
#define FELUCCA_ID "ota-SMK-37 Pro_900"
#endif
#define T_APP_HI 0x9D000u                   /* end of the app area the loader writes */
#define T_REC 0xBFF00u                      /* the update record (ota.c OTA_RES) */
#define T_ERASE_HI 0xC0000u                 /* nothing erased at or above (BTIF, USRTRIM, ...) */
#else
#define FELUCCA_ID "ota-FM-1_900"
#define T_APP_HI 0x93000u
#define T_REC 0xE4F00u
#define T_ERASE_HI 0xFC000u
#endif

static uint8_t nor[0x100000], *logical;
static size_t logical_len;
static uint8_t rx[1024];
static uint32_t rx_len, rx_full, now_ms, requests, erases, bad_range, record_cleared, f0_asked;
static uint32_t corrupt_at, corrupt_once, no_finish;   /* the host serves a damaged byte / never says "success" */

static uint32_t pack7(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t acc = 0, nb = 0, o = 0;
    while (n--) {
        acc |= (uint32_t)*in++ << nb;
        nb += 8;
        while (nb >= 7) { out[o++] = acc & 0x7F; acc >>= 7; nb -= 7; }
    }
    if (nb) out[o++] = acc & 0x7F;
    return o;
}
static uint32_t unpack7h(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t acc = 0, nb = 0, o = 0;
    while (n--) {
        acc |= (uint32_t)*in++ << nb;
        nb += 7;
        if (nb >= 8) { out[o++] = (uint8_t)acc; acc >>= 8; nb -= 8; }
    }
    return o;
}

static int ota_wire_send(const uint8_t *p, uint32_t n)
{
    uint8_t u[64], m[600];
    uint32_t addr, len, i, s = 0;
    unpack7h(p + 1, n - 2, u);
    if (u[2] == 0x11) return 0;
    addr = u[7] | u[8] << 8 | u[9] << 16 | (uint32_t)u[10] << 24;
    len = u[11] | u[12] << 8 | u[13] << 16;
    requests++;
    memcpy(m, "\x00\x59\x30", 3);
    m[3] = (uint8_t)(len + 8); m[4] = (uint8_t)((len + 8) >> 8); m[5] = 0; m[6] = 0;
    memcpy(m + 7, &addr, 4);
    m[11] = (uint8_t)len; m[12] = (uint8_t)(len >> 8); m[13] = 0;
    if (addr == 0xF0000000u && no_finish) {
        f0_asked++;
        return 0;                                    /* no reply */
    }
    if (addr >= 0xE0000000u) {
        f0_asked += addr == 0xF0000000u;
        memset(m + 14, 0, len);
        memcpy(m + 14, "success", 8);
    } else {
        if (addr + len > logical_len) { printf("read past the package %#x\n", addr); exit(1); }
        memcpy(m + 14, logical + addr, len);
        if (corrupt_at && addr <= corrupt_at && corrupt_at < addr + len) {
            m[14 + corrupt_at - addr] ^= 0x08;       /* (the frame's own checksum is fine: only the CRC sees it) */
            if (corrupt_once)
                corrupt_at = 0;
        }
    }
    for (i = 6; i < 14 + len; i++) s += m[i];
    m[14 + len] = (uint8_t)~s;
    rx_len = pack7(m, 15 + len, rx);
    rx_full = 1;
    return 0;
}
static int ota_frame_get(const uint8_t **p, uint32_t *n) { if (!rx_full) return 0; *p = rx; *n = rx_len; return 1; }
static void ota_frame_done(void) { rx_full = 0; }
static uint32_t ota_now_ms(void) { return now_ms; }
static void ota_idle(void) { now_ms++; }
static int ota_erase(uint32_t off) { (void)off; return -1; }
static int ota_prog(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int ota_fread(uint32_t off, void *p, uint32_t n) { memcpy(p, nor + off, n); return 0; }
static void ota_show(uint32_t step, int32_t code) { (void)step; (void)code; }
static void ota_commit(const uint8_t *parm) { (void)parm; }
#include "../smk/firmware/src/ota.c"

static int ldr_fread(uint32_t off, void *p, uint32_t n) { memcpy(p, nor + off, n); return 0; }
static uint32_t cut_erase,cut_prog,pg_calls;
static int ldr_erase(uint32_t off)
{
    assert((off>=0x4000u && off<0x41000u) || off==0xbf000u);
    if (off < 0x4000u || off >= T_ERASE_HI || (off & 0xFFFu)) bad_range++;
    if (off < 0x4000u) { printf("ERASE IN THE HEAD %#x\n", off); exit(1); }
    erases++;if(cut_erase&&erases==cut_erase)return -1;
    memset(nor + off, 0xFF, 0x1000);
    return 0;
}
static int ldr_prog(uint32_t off, const void *p, uint32_t n)
{
    const uint8_t *s = p;
    uint32_t i;
    assert((off>=0x4000u && off<0x41000u) || off==0xbf000u);
    if (off < 0x4000u || off + n > T_APP_HI || ((off & 0xFFu) + n) > 256u) bad_range++;
    if(++pg_calls==cut_prog){
        for(i=0;i<n/2;i++)nor[off+i]&=s[i];
        return -1;
    }
    for (i = 0; i < n; i++) nor[off + i] &= s[i];
    return 0;
}
static void ldr_record_clear(void) { record_cleared++; }
static uint32_t flash_unknown;
static int ldr_flash_known(void) { return !flash_unknown; }
static void ldr_progress(uint32_t done, uint32_t total) { (void)done; (void)total; }
#include "../smk/firmware/loader/ldr_core.c"

static uint8_t *load_logical(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    uint8_t *raw = malloc(0x200000), *lg;
    size_t n, i;
    if (!f) { perror(path); exit(2); }
    n = fread(raw, 1, 0x200000, f);
    fclose(f);
    lg = malloc(n);
    for (i = 0; i < 20; i++) memcpy(lg + i * 47, raw + i * 48, 47);
    memcpy(lg + 20 * 47, raw + 20 * 48, n - 20 * 48);
    *len = n - 20;
    free(raw);
    return lg;
}

static uint32_t flash_off(const uint8_t *lg)        /* flash.bin offset in the logical image */
{
    uint8_t h[0x400];
    uint32_t i, n;
    memcpy(h, lg, sizeof h);
    ota_jl_enc(h, 0x40);
    n = ota_rd16(h + 8);
    for (i = 0; i < n; i++) {
        uint8_t *e = h + 0x40 + i * 0x50u;
        ota_jl_enc(e, 0x50);
        if (ota_rd16(e) == 0) return ota_rd32(e + 8);
    }
    return 0;
}

static int check(const char *what, int ok) { printf("%-56s %s\n", what, ok ? "ok" : "FAIL"); return ok ? 0 : 1; }

static void put_record_at(uint32_t at)
{
    uint8_t r[112] = {0};
    r[2] = 0x0D; r[3] = 0x5A; r[4] = 0x01; r[5] = 0x5A; r[6] = 0x41; r[7] = 0x54;
    ota_wr16(r, ota_crc16(r + 2, 78, 0));
    memcpy(nor + at, r, sizeof r);
}
static void put_record(void) { put_record_at(T_REC); }   /* a valid update record (the SPL runs the loader) */

static uint8_t orig[sizeof nor], want[32][4096];
static uint32_t nfo;
static void mk(unsigned sector,unsigned g,unsigned gen,unsigned mask){
    uint8_t *p=nor+am_at(sector);
    for(unsigned j=0;j<4096;j++)p[j]=(j*13u+(j>>8)*17+7*g+gen)&255;
    uint32_t header[]={0x59474e44u,3628,0,0x31375041u,gen};
    memcpy(p,header,20);p[20]=g;p[21]=mask;p[22]=1;p[23]=0;
    uint32_t crc=am_crc(p+12,3628);memcpy(p+8,&crc,4);
    assert(am_page(p));
    if(gen>1)memcpy(want[g],p,4096);
}
static void restore(void){
    memcpy(nor,orig,sizeof nor);put_record();
    erases=pg_calls=record_cleared=cut_erase=cut_prog=no_finish=bad_range=0;
}

static void protected_data(void){
    assert(!bad_range);
    assert(!memcmp(nor,orig,0x4000));
    assert(!memcmp(nor+AM_END,orig+AM_END,0xbf000-AM_END));
    assert(!memcmp(nor+AM_FIRST,orig+AM_FIRST,AM_END-AM_FIRST));
    assert(!memcmp(nor+0xc0000,orig+0xc0000,0x40000));
}
static void check_install(void){
    protected_data();
    assert(record_cleared);
    assert(!memcmp(nor+0x4000,logical+nfo+0x4000,AM_FIRST-0x4000));
}
int main(int argc,char**argv){
    assert(argc==3 || argc==5);
    size_t olen;uint8_t*old=load_logical(argv[1],&olen);
    logical=load_logical(argv[2],&logical_len);
    unsigned ofo=flash_off(old);nfo=flash_off(logical);
    memset(nor,255,sizeof nor);memcpy(nor,old+ofo,T_APP_HI);
    for(unsigned i=0x57000;i<sizeof nor;i++)nor[i]=(uint8_t)(i*13u+11u);
    memcpy(nor+0x57000,"SMK37DATASMK16P1",16);
    put_record_at(0xc0f00);put_record_at(0xc1f00);put_record_at(0xb3f00);
    put_record_at(0xb6f00);put_record_at(0xf4f00);

    for(unsigned i=0;i<16;i++)mk(i+AM_SHIFT,i,2+i,255);
    uint8_t *pg=nor+am_at(AM_SHIFT+15);
    pg[23]=AM_MOVED+7;
    uint32_t crc=am_crc(pg+12,AM_PAGE_BYTES);
    memcpy(pg+8,&crc,4);
    assert(am_page(pg)&&am_moved(15,pg[21],pg[23])==127);
    if(argc==5){
        FILE *f=fopen(argv[3],"rb");assert(f);
        assert(fread(nor+0xb5000,1,8192,f)==8192);
        assert(fread(nor+AM_FIRST,1,AM_END-AM_FIRST,f)==AM_END-AM_FIRST);
        assert(fgetc(f)==EOF);fclose(f);
    }
    if(getenv("SMK_SNAPSHOT")){
        FILE *f=fopen(getenv("SMK_SNAPSHOT"),"rb");assert(f);
        assert(fread(nor,1,sizeof nor,f)==sizeof nor && fgetc(f)==EOF);fclose(f);
        assert(!memcmp(nor+0x4000,old+ofo+0x4000,AM_FIRST-0x4000));
        memcpy(orig,nor,sizeof nor);
        record_cleared=erases=0;
        int status=ldr_session();
        printf("flash snapshot: status %d, erases %u, requests %u\n",status,erases,requests);
        if(status)return 1;
        check_install();
        assert(!memcmp(nor+0xc0000,orig+0xc0000,0x40000));
        return 0;
    }
    for(unsigned i=AM_FIRST;i<T_APP_HI;i++)assert(logical[nfo+i]==255);
    memcpy(orig,nor,sizeof nor);
    restore();int rc=ldr_session();
    if(rc){fprintf(stderr,"install refusal %d\n",rc);return 1;}
    check_install();
    if(argc==5){
        FILE *f=fopen(argv[4],"wb");assert(f);
        assert(fwrite(nor+0xb5000,1,8192,f)==8192);
        assert(fwrite(nor+AM_FIRST,1,AM_END-AM_FIRST,f)==AM_END-AM_FIRST);
        fclose(f);puts("PASS edited snapshot preserved byte for byte");return 0;
    }
    unsigned cuts=erases,write_count=pg_calls;
    erases=0;assert(!ldr_session() && !erases);check_install();
    restore();nor[0x5700f]^=1;assert(ldr_session()==-15 && !erases);
    restore();memcpy(nor+0x55000,"SMKRST2!",8);assert(ldr_session()==-17 && !erases);
    restore();mk(3,7,12,255);assert(ldr_session()==-20 && !erases);
    restore();nor[0x30001]^=1;assert(ldr_session()==-20 && !erases);
    restore();no_finish=1;assert(ldr_session()==-13);protected_data();no_finish=0;
    assert(!ldr_session());check_install();
    for(unsigned i=1;i<=cuts;i++){
        restore();cut_erase=i;int ret=ldr_session();assert(ret!=0 || i==cuts);protected_data();
        cut_erase=0;assert(!ldr_session());check_install();
    }
    for(unsigned i=1;i<=write_count;i++){
        restore();cut_prog=i;int ret=ldr_session();assert(ret!=0);protected_data();
        cut_prog=0;assert(!ldr_session());check_install();
    }
    printf("PASS %u interrupted page writes and recovery\n",write_count);
    printf("PASS %s -> %s, %u simulated erase interruptions, protected programs and favorites intact\n",argv[1],argv[2],cuts);
    return 0;
}
