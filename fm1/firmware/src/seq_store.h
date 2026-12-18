/* SPDX-License-Identifier: GPL-3.0-only
 * The sector starts with the R43 header and its exact 2428-byte payload.
 * Nine patterns fit in its unused tail. Six reserved bytes of the first
 * payload hold the extension version and CRC, covered by the existing CRC. */
typedef struct { uint8_t bytes[184]; } seq_image_t;
typedef struct { seq_image_t slot[9]; } seq_bank_t;
_Static_assert(sizeof(storage_t)==2428 && KS_SEQ_MAX==64,"R43 storage layout");
_Static_assert(12+sizeof(storage_t)+sizeof(seq_bank_t)==4096,"sequence bank must fit");
static seq_bank_t songs;
static unsigned recall_song=9;
static unsigned active_recall=9;
static seq_image_t staged_song,program_song; /* RAM only, published with the sound */
static void song_pack(seq_image_t *out,const ks_t *k)
{
    memset(out,0,sizeof *out);
    const ks_step_t *p=ks_seq_steps(k);
    for (unsigned i=0;i<(unsigned)ks_seq_length(k);i++) {
        const ks_step_t *s=p+i;
        /* 23 bits: pitch, secondary (equal means mono), velocity, mute, link.
           Velocity 0 is reserved: empty, rest, continuation. */
        unsigned z=s->kind==ST_REST ? 1u : s->kind==ST_TIE ? 2u :
            (unsigned)s->note | ((unsigned)(s->note2<0?s->note:s->note2)<<7) |
            ((unsigned)(s->velocity?s->velocity:100)<<14);
        if(s->kind!=ST_REST && !ks_seq_enabled(k,i))z|=1u<<21;
        if(s->link)z|=1u<<22;
        unsigned bit=i*23u;
        for(unsigned j=0;j<23;j++,bit++)out->bytes[bit>>3]|=((z>>j)&1u)<<(bit&7);
    }
}
static void song_recall(ks_t *k,unsigned slot)
{
    static ks_step_t tmp[KS_SEQ_MAX];
    unsigned n=0;
    uint8_t muted[8]={0};
    if(slot<9 || slot==10)for(;n<KS_SEQ_MAX;n++){
        unsigned bit=n*23u;
        const uint8_t *b=(slot==10?program_song.bytes:songs.slot[slot].bytes)+(bit>>3);
        unsigned w=(unsigned)b[0]|((unsigned)b[1]<<8)|((unsigned)b[2]<<16);
        if((bit&7)>1)w|=(unsigned)b[3]<<24;
        w=(w>>(bit&7))&0x7fffffu;
        if(!w)break;
        int a=w&127u,d=(w>>7)&127u,v=(w>>14)&127u;
        tmp[n]=(ks_step_t){v?a:-1,v && d!=a?d:-1,v?ST_NOTE:a==2?ST_TIE:ST_REST,v,(w>>22)&1};
        if((w>>21)&1)muted[n>>3]|=1u<<(n&7);
    }
    ks_seq_set(k,tmp,(int)n);
    for(unsigned i=0;i<n;i++)
        if(muted[i>>3]&(1u<<(i&7)) && tmp[i].kind!=ST_REST)ks_seq_edit(k,i,0,1);
}
static int song_read(uint32_t at,storage_t *s,seq_bank_t *bank)
{
    /* Scratch arguments only. Distinguish transport errors from unrelated
       data, so an unreadable generation can never be replaced by defaults. */
    uint32_t h[3];
    if(st_read(at,h,sizeof h))return -2;
    if(h[0]!=SETTINGS_MAGIC || h[1]!=sizeof *s)return -1;
    if(st_read(at+12u,s,sizeof *s))return -2;
    if(s->magic!=SAVE_TAG || crc32((const uint8_t *)s,sizeof *s)!=h[2])return -1;
    memset(bank,0,sizeof *bank);
    if(s->favorites[2].arc_byte!=0x53 || s->favorites[3].arc_byte!=0x44)return 0;
    if(st_read(at+12u+sizeof *s,bank,sizeof *bank))return -2;
    uint32_t wanted=0;
    for(unsigned i=0;i<4;i++) wanted|=(uint32_t)s->favorites[i+4].arc_byte<<(8*i);
    if(crc32((const uint8_t *)bank,sizeof *bank)==wanted)return 0;
    /* R43 re-saves preserve padding but erase the entire tail. Never attach
       stale notes to a legacy preset that may have been overwritten. */
    const uint8_t *bytes=(const uint8_t *)bank;
    for(unsigned i=0;i<sizeof *bank;i++)if(bytes[i]!=255u)return -1;
    memset(bank,0,sizeof *bank);
    return 0;
}
/* Only a verified reusable sector, selected on an explicit save. */
#include "f8_store.h"
static uint32_t store_target, store_active;
static int song_commit(uint32_t at,storage_t *s,const seq_bank_t *bank)
{
    uint32_t crc=crc32((const uint8_t *)bank,sizeof *bank);
    s->favorites[2].arc_byte=0x53;
    s->favorites[3].arc_byte=0x44;
    for(unsigned i=0;i<4;i++)s->favorites[i+4].arc_byte=(uint8_t)(crc>>(i*8));
    uint32_t header[]={SETTINGS_MAGIC,sizeof *s,crc32((const uint8_t *)s,sizeof *s)},took;
    if(!flash_ok || !store_target || at!=store_target || at==store_active ||
       (at&4095u) || at<F8_LO || at>=F8_BANK)return -1;
    if(fl_erase4k(at,&took) || fl_write(at+12u,(const uint8_t *)s,sizeof *s) ||
       fl_write(at+12u+sizeof *s,(const uint8_t *)bank,sizeof *bank))return -1;
    /* Verify both payloads before committing the R43 header. */
    uint8_t check[64];
    for(unsigned part=0;part<2;part++){
        unsigned len=part?sizeof *bank:sizeof *s;
        unsigned base=at+12u+(part?sizeof *s:0u);
        const uint8_t *src=part?(const uint8_t *)bank:(const uint8_t *)s;
        for(unsigned pos=0;pos<len;pos+=sizeof check){
            unsigned count=len-pos<sizeof check?len-pos:sizeof check;
            if(st_read(base+pos,check,count)||memcmp(check,src+pos,count))return -1;
        }
    }
    return fl_write(at,(const uint8_t *)header,sizeof header) ||
           st_read(at,check,sizeof header) || memcmp(check,header,sizeof header);
}
