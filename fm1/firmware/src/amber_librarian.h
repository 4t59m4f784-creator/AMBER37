/* SPDX-License-Identifier: GPL-3.0-only
 * FM-1 F18 port of the SMK R86 Librarian. USB synth only. 7D AMB 25 02 op slot token [data] CRC32(5x7 LE).
 * Replies set bit 6 of op, append status. Sequential requests, one in flight.
 * Stored records are the canonical 452-byte v1, packed 7+1. No flash addresses.
 */
static int lib_busy(void){
    return !initialized || save_mute || fault_muted || seq_record || page==PG_SAVE ||
           ev_r!=ev_w || sound_seen!=sound_epoch || reload_seen!=reload_epoch;
}
static int lib_io(const uint8_t *p,unsigned n){
    static uint8_t out[540];
    static program_t temp;
    if(n<14 || n>531 || !p[8] || p[6]>=64)return 1;
    uint32_t sum=crc32(p,n-5u);
    for(unsigned i=0;i<5;i++,sum>>=7)if(p[n-5u+i]!=(sum&127u))return 1;
    unsigned op=p[6],id=p[7],status=0,j=11;
    out[0]=240;memcpy(out+1,p,9);out[7]|=64;
    uint8_t *raw=(uint8_t *)&temp;
    memset(raw,0,sizeof temp);
    if(id>=128)status=3;
    else if(!op && n==14){out[j++]=76;out[j++]=1;out[j++]=1; /* protocol L1, FM-1 */}
    else if((op==1 || op==2) && n==14){
        if(op==2){
            if(lib_busy())status=4;
            else {pack_sound(&temp.sound);song_pack(&temp.seq,engine);}
        }else if(!flash_ok||fr_scan_error)status=5;
        else if(!pr_used(id))temp=*default9(id);
        else if(pr_fetch(id/8u))status=5;
        else temp=pr_buf.data.patch[id%8u];
        if(!status)for(unsigned i=0;i<sizeof temp;){
            unsigned h=j++;out[h]=0;
            for(unsigned b=0;b<7 && i<sizeof temp;b++,i++){
                out[h]|=(raw[i]>>7)<<b;out[j++]=raw[i]&127;
            }
        }
    }else if(op==3 && n==531){
        unsigned pos=9;
        for(unsigned i=0;i<sizeof temp;){
            unsigned h=p[pos++];
            for(unsigned b=0;b<7 && i<sizeof temp;b++,i++)
                raw[i]=p[pos++]|(((h>>b)&1u)<<7);
        }
        const saved_sound_t *s=&temp.sound;
        if(s->name[16] || (s->mask&0x38u))status=3;
        for(unsigned i=0;i<KF_COUNT;i++)if(s->fx[i]>kf_max[i])status=3;
        for(unsigned i=0;i<16 && s->name[i];i++)if((unsigned char)s->name[i]<32u || (unsigned char)s->name[i]>126u)status=3;
        if(!flash_ok||fr_scan_error)status=5;
        if(lib_busy())status=4;
        if(!status){
            save_mute=1;
            unsigned start=fm1_ms;
            while(!gain_flat && fm1_ms-start<100u)fm1_wdt_feed();
            if(!gain_flat||fault_muted||ev_r!=ev_w||sound_seen!=sound_epoch||reload_seen!=reload_epoch)status=4;
            else if(pr_store(id,&temp))status=5;
            save_mute=0;
        }
    }else status=3;
    out[10]=status;
    sum=crc32(out+1,j-1);
    for(unsigned i=0;i<5;i++,sum>>=7)out[j++]=sum&127u;
    out[j++]=247;
    ota_wire_send(out,j);
    return 1;
}
