/* SPDX-License-Identifier: GPL-3.0-only
 * 16 writable groups of 8, contiguous A01 through H16. Main loop only.
 * Newest valid generation wins. No implicit format. Each commit writes a
 * different sector and checks it before releasing the previous generation. */
enum { PR_GROUPS=AM_GROUPS, PR_LEGACY=(AMBER_BANK_HI-AMBER_BANK_LO)/4096u, PR_SECTORS=PR_LEGACY+(F8_HI-F8_BANK)/4096u, PR_MAGIC=AM_MAGIC };
typedef struct { saved_sound_t sound; seq_image_t seq; } program_t;
typedef struct {
    uint32_t magic, generation;
    uint8_t group, mask, version, reserved;
    program_t patch[8];
} program_page_t;
typedef struct {uint32_t generation; uint8_t sector, mask, tag;} program_ref_t;
static union { program_page_t data; uint8_t raw[4096]; } pr_buf;
static program_ref_t pr_index[PR_GROUPS];
/* Only overridden names need RAM. Keep redraws off the flash bus. */
static char browser_names[PR_NONE][17];
static uint8_t pr_free[PR_SECTORS];
static unsigned pr_cursor, pr_current=PR_NONE, pr_pos, pr_save, replace_armed;
static uint32_t pr_serial;
static unsigned pr_bench=PR_NONE;
#if BOARD_SMK37
static const uint32_t pr_padding[]={
#include "amber_padding.h"
};
#endif
_Static_assert(sizeof(program_t)==AM_PROGRAM_BYTES && sizeof(program_page_t)==AM_PAGE_BYTES,"Amber bank v1");
_Static_assert(AMBER_BANK_HI-AMBER_BANK_LO==PR_LEGACY*4096u &&
               PR_SECTORS-PR_LEGACY>=AM_GROUPS+4u,"Amber bank size");

static uint32_t pr_addr(unsigned sector){return sector<PR_LEGACY?AMBER_BANK_LO+sector*4096u:F8_BANK+(sector-PR_LEGACY)*4096u;}
static int pr_used(unsigned id){
    return id<PR_NONE && (pr_index[id/8u].mask & (1u<<(id%8u)));
}
static int pr_valid(void){
    const program_page_t *p=&pr_buf.data;
    return p->magic==PR_MAGIC && p->version==1 && p->group<PR_GROUPS && p->mask;
}
#include "amber_flash_report.h"
static void pr_scan(void){
    memset(fr_pages,0,sizeof fr_pages);
    fr_scan_error=fr_result=fr_dirty=0;
    memset(pr_index,0,sizeof pr_index);
    memset(pr_free,0,sizeof pr_free);
    pr_cursor=pr_serial=0;pr_bench=PR_NONE;
    if(!flash_ok)return;
    unsigned found=0;
    for(unsigned i=0;i<PR_SECTORS;i++){
        fm1_wdt_feed();
        uint32_t at=pr_addr(i),h[3];
        fr_scan_error=i+3u;
        if(st_read(at,h,sizeof h))goto failed;
        if(h[0]==SETTINGS_MAGIC && h[1]==sizeof(program_page_t)){
            if(st_read(at+12u,&pr_buf.data,sizeof(program_page_t)))goto failed;
            fr_pages[2+i].kind=FR_BAD_PROGRAM;
            if(!pr_valid() || h[2]!=crc32(pr_buf.raw,sizeof(program_page_t)))continue;
            fr_pages[2+i].kind=FR_PROGRAM;
            fr_pages[2+i].group=pr_buf.data.group;
            fr_pages[2+i].mask=pr_buf.data.mask;
            fr_pages[2+i].serial=pr_buf.data.generation;
            program_ref_t *r=&pr_index[pr_buf.data.group];
            uint32_t gen=pr_buf.data.generation;
            if(!found || (int32_t)(gen-pr_serial)>0){
                pr_serial=gen;pr_cursor=(i+1u)%PR_SECTORS;found=1;
            }
            int newer=(int32_t)(gen-r->generation)>0;
            if(!r->mask || (i>=PR_LEGACY && r->sector<PR_LEGACY) || newer){
                if(r->mask && r->sector>=PR_LEGACY && newer &&
                   (r->mask&pr_buf.data.mask)==r->mask)pr_free[r->sector]=1;
                *r=(program_ref_t){gen,i,pr_buf.data.mask,pr_buf.data.reserved};
                for(unsigned j=0;j<8;j++)if(r->mask & (1u<<j))
                    copy_name(browser_names[8u*pr_buf.data.group+j],pr_buf.data.patch[j].sound.name);
            }else if(i>=PR_LEGACY && (int32_t)(r->generation-gen)>0 &&
                     (r->mask&pr_buf.data.mask)==pr_buf.data.mask)pr_free[i]=1;
        }else{
            if(st_read(at,pr_buf.raw,4096))goto failed;
            fr_raw(i+2u,pr_buf.raw);
            unsigned k=0;
            while(k<4096 && pr_buf.raw[k]==255u)k++;
            pr_free[i]=i>=PR_LEGACY && (k==4096 || fr_pages[i+2].kind==FR_PADDING);
#if BOARD_SMK37
            if(!pr_free[i])pr_free[i]=crc32(pr_buf.raw,4096)==pr_padding[i+AM_SHIFT];
#endif
        }
    }
    for(unsigned g=0;g<PR_GROUPS;g++){
        unsigned id=am_moved(g,pr_index[g].mask,pr_index[g].tag);
        if(id<PR_NONE)pr_bench=id;
    }
    fr_scan_error=0;
    return;
failed:
    fr_pages[fr_scan_error-1].kind=FR_IO;
    /* An unread generation may be newer. Disable all writes until reboot. */
    memset(pr_free,0,sizeof pr_free);
    memset(pr_index,0,sizeof pr_index);
}
static int pr_fetch(unsigned g){
    if(g>=PR_GROUPS)return -1;
    const program_ref_t *r=pr_index+g;
    if(!r->mask){memset(&pr_buf.data,0,sizeof pr_buf.data);return 0;}
    if(sector_load(pr_addr(r->sector),&pr_buf.data,sizeof pr_buf.data))return -1;
    return !pr_valid() || pr_buf.data.group!=g || pr_buf.data.generation!=r->generation ||
           pr_buf.data.mask!=r->mask;
}
#include "f9_defaults.h"
static const char *slot_name(unsigned id){
    return pr_used(id)?browser_names[id]:f3_default_name(id);
}
static void pr_load(unsigned id){
    if(id>=PR_NONE)return;
    if(!pr_used(id)){
        const program_t *p=default9(id);
        staged_song=p->seq;unpack_sound(&p->sound);
        pr_current=pr_pos=id;favorite=8;message=0;return;
    }
    if(pr_fetch(id/8u)){say("PRESET READ ERROR");return;}
    program_t *p=pr_buf.data.patch+id%8u;
    staged_song=p->seq;
    unpack_sound(&p->sound);
    pr_current=pr_pos=id;
    favorite=8;
    message=0;
}
/* One MIDI bank on each instrument. Channel-specific bank state even in Omni. */
static int pr_midi(unsigned st,unsigned a,unsigned b){
    static uint8_t msb[16],lsb[16];
    unsigned ch=st&15u;
    if((st&0xf0u)==0xb0u && (a==0 || a==32)){
        if(a==0)msb[ch]=b;else lsb[ch]=b;
        return 1;
    }
    if((st&0xf0u)!=0xc0u)return 0;
    if(!msb[ch] && !lsb[ch] && !seq_record && page!=PG_SAVE && !save_mute &&
       f3_present(a))pr_load(a);
    return 1;
}
static int pr_store(unsigned id,const program_t *incoming){
    if(!flash_ok || fr_scan_error || id>=PR_NONE)return -1;
    unsigned i=pr_cursor;
    for(unsigned n=0;n<PR_SECTORS && !pr_free[i];n++)i=(i+1u)%PR_SECTORS;
    if(i<PR_LEGACY || !pr_free[i] || pr_fetch(id/8u))return -1;
    if(pr_index[id/8u].sector<PR_LEGACY){
        unsigned spare=0;
        for(unsigned j=PR_LEGACY;j<PR_SECTORS;j++)spare+=pr_free[j];
        if(spare<2)return -1;
    }
    program_page_t *p=&pr_buf.data;
    p->magic=PR_MAGIC;p->generation=pr_serial+1u;p->version=1;
    p->group=id/8u;p->mask|=1u<<(id%8u);
    if(id==pr_bench)p->reserved=AM_REPLACED;
    program_t *dst=p->patch+id%8u;
    if(incoming)*dst=*incoming;
    else {
        pack_sound(&dst->sound);copy_name(dst->sound.name,draft_name);
        song_pack(&dst->seq,engine);
    }
    uint32_t check=crc32(pr_buf.raw,sizeof *p);
    pr_free[i]=0;
    fr_dirty=1;
    if(sector_save(pr_addr(i),p,sizeof *p) || sector_load(pr_addr(i),p,sizeof *p) ||
       crc32(pr_buf.raw,sizeof *p)!=check){
        /* Do not reuse a possibly committed generation on an ambiguous error. */
        memset(pr_free,0,sizeof pr_free);return -1;
    }
    program_ref_t *r=pr_index+id/8u;
    if(r->mask && r->sector>=PR_LEGACY)pr_free[r->sector]=1;
    *r=(program_ref_t){++pr_serial,i,p->mask,p->reserved};
    copy_name(browser_names[id],dst->sound.name);
    if(id==pr_bench)pr_bench=PR_NONE;
    pr_cursor=(i+1u)%PR_SECTORS;
    if(incoming)return 0; /* USB writes leave the live edit and selection alone. */
    pr_current=pr_pos=id;favorite=8;
    copy_name(panel.name,draft_name);
    staged_song=program_song=dst->seq;active_recall=recall_song=10;
    return 0;
}
static int pr_commit(unsigned id){return pr_store(id,0);}
static void pr_label(char *s,unsigned id){
    unsigned n=id%16u+1u;
    s[0]='A'+id/16u;s[1]='0'+n/10u;s[2]='0'+n%10u;s[3]=0;
}
