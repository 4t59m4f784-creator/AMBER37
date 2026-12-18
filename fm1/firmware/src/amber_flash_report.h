/* SPDX-License-Identifier: GPL-3.0-only
 * F8 FM-1. Boot inventory of the Amber window ONLY. No raw patch data.
 * Boot observations never authorize an erase. USB reads this RAM cache. */
enum { FR_OLD=PR_LEGACY+2, FR_CFG=PR_SECTORS+2, FR_COUNT=FR_CFG+(F8_BANK-F8_LO)/4096u };
_Static_assert(FR_OLD==38 && FR_COUNT==62 && AMBER_BANK_LO==KONSEQUENT_STORE_AT+8192u,"FM-1 sectors");
enum { FR_NONE=0,FR_BLANK,FR_ZERO,FR_OTHER,FR_SETTING,FR_PROGRAM,
       FR_BAD_SETTING,FR_BAD_PROGRAM,FR_IO,FR_UNKNOWN_FORMAT,FR_PADDING };
enum { FR_IDLE,FR_OK,FR_RESERVE,FR_NO_COPY,FR_ERROR,FR_WRITE_FAIL };
typedef struct {
    uint32_t crc,serial;
    uint16_t ff,zero,first,last;
    uint8_t kind,group,mask,flags;
} fr_page_t;
static fr_page_t fr_pages[FR_COUNT];
static unsigned fr_scan_error,fr_free,fr_missing,fr_result,fr_dirty;
static uint32_t fr_addr(unsigned i){
    return i<FR_OLD?KONSEQUENT_STORE_AT+i*4096u:
           i<FR_CFG?pr_addr(i-2u):F8_LO+(i-FR_CFG)*4096u;
}
static unsigned fr_slot(unsigned at){
    if(at>=F8_LO && at<F8_BANK)return 1u+FR_CFG+(at-F8_LO)/4096u;
    return at?1u+(at-KONSEQUENT_STORE_AT)/4096u:0u;
}
static void fr_raw(unsigned index,const uint8_t *p){
    fr_page_t *r=fr_pages+index;
    uint32_t h[2];
    memcpy(h,p,sizeof h);
    r->first=4096;
    for(unsigned j=0;j<4096;j++){
        if(p[j]==255u){r->ff++;continue;}
        if(p[j]==0)r->zero++;
        if(j<r->first)r->first=j;
        r->last=j+1;
    }
    if(r->ff==4096){r->kind=FR_BLANK;return;}
    r->crc=crc32(p,4096);
    if(f8_padding(fr_addr(index),r->crc)){r->kind=FR_PADDING;return;}
    r->kind=r->zero==4096?FR_ZERO:FR_OTHER;
    if(h[0]==SETTINGS_MAGIC)r->kind=h[1]==sizeof(storage_t)?FR_BAD_SETTING:
        h[1]==sizeof(program_page_t)?FR_BAD_PROGRAM:FR_UNKNOWN_FORMAT;
}
static void fr_finish(void){
    fr_free=fr_missing=0;
    for(unsigned g=0;g<PR_GROUPS;g++)fr_missing+=pr_index[g].sector<PR_LEGACY;
    for(unsigned i=0;i<PR_SECTORS;i++){
        fr_page_t *r=fr_pages+i+2;
        if(pr_free[i]){fr_free++;r->flags|=1;}
        if(r->kind!=FR_PROGRAM)continue;
        const program_ref_t *ref=&pr_index[r->group];
        if(!ref->mask)continue;
        if(ref->sector==i)r->flags|=2;
        else if(pr_free[i] && (ref->mask&r->mask)==r->mask &&
            (int32_t)(ref->generation-r->serial)>0)r->flags|=4;
    }
}
