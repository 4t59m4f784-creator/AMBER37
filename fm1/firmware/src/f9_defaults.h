/* SPDX-License-Identifier: GPL-3.0-only
 * F9 uses its own XIP for presets. F8 sectors stay in place. */
#include "f9_data.inc"
static const program_t *default9(unsigned id){return &factory9[id<64?id:64].p;}
static int f3_present(unsigned id){return id<PR_NONE;}
static const char *f3_default_name(unsigned id){return id<PR_NONE?default9(id)->sound.name:0;}
static void fill_favorites(void){
    for(unsigned j=0;j<8;j++){
        if(storage.used & (1u<<j))continue;
        const program_t *p=default9(fav_ids[j]);
        /* The last byte belongs to calibration/sequence metadata. */
        memcpy(&storage.favorites[j],&p->sound,sizeof(saved_sound_t)-1);
        songs.slot[j]=p->seq;
        storage.used|=(1u<<j);
    }
}
