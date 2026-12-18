/* Only the forward R75->76 package carries these records. Each group is
 * published by writing its header last, after checking the whole payload. */
static const uint8_t stock76[]={
#include "mp76.inc"
};
_Static_assert(sizeof stock76==69*452,"incomplete collection");
static int seed76(uint8_t *old,uint8_t *buf){
    static const uint32_t padding[]={
#include "../src/amber_padding.h"
    };
    unsigned page[16]={0},generation[16]={0},free_map=0,serial=0,found=0;
    for(unsigned i=0;i<19;i++){
        if(ldr_fread(AM_FIRST+4096*i,old,4096))return -8;
        if(am_page(old)){
            unsigned g=old[20],v=am_u32(old+16);
            if(g>=16)continue;
            if(!found||(int32_t)(v-serial)>0){found=1;serial=v;}
            if(!page[g]||(int32_t)(v-generation[g])>0){
                if(page[g])free_map|=1u<<(page[g]-1);
                page[g]=i+1;generation[g]=v;
            }else free_map|=1u<<i;
        }else if(am_blank(old)||am_crc(old,4096)==padding[i+AM_SHIFT])free_map|=1u<<i;
    }
    for(unsigned g=4;g<=12;g++){
        unsigned count=g==12?5:8;
        const uint8_t *bank=stock76+(g-4)*8*452;
        for(unsigned k=0;k<4096;k++)buf[k]=255;
        if(page[g]){
            if(ldr_fread(AM_FIRST+(page[g]-1)*4096,old,4096)||!am_page(old)||old[20]!=g||am_u32(old+16)!=generation[g])return -8;
            if((old[21]&((1u<<count)-1))==((1u<<count)-1) && ota_memeq(old+24,bank,count*452))continue;
            for(unsigned k=12;k<3640;k++)buf[k]=old[k];
            if(am_moved(g,old[21],old[23])<g*8+count)buf[23]=AM_REPLACED;
        }else{
            for(unsigned k=12;k<3640;k++)buf[k]=0;
            ota_wr32(buf+12,AM_MAGIC);buf[20]=g;buf[22]=1;
        }
        ota_wr32(buf+16,++serial);buf[21]|=(1u<<count)-1;
        for(unsigned k=0;k<count*452;k++)buf[24+k]=bank[k];
        ota_wr32(buf,0x59474e44u);ota_wr32(buf+4,3628);
        ota_wr32(buf+8,am_crc(buf+12,3628));
        if(!free_map)return -21;
        unsigned i=0;while(!(free_map&(1u<<i)))i++;
        unsigned at=AM_FIRST+i*4096;
        if(ldr_erase(at))return -9;
        /* No page crosses the 256-byte boundary. */
        if(ldr_prog(at+12,buf+12,244))return -10;
        for(unsigned k=256;k<3640;k+=256)
            if(ldr_prog(at+k,buf+k,256))return -10;
        if(ldr_fread(at,old,4096)||!ota_memeq(old+12,buf+12,3628))return -11;
        if(ldr_prog(at,buf,12))return -10;
        if(ldr_fread(at,old,4096)||!ota_memeq(old,buf,3640))return -11;
        free_map&=~(1u<<i);
        if(page[g])free_map|=1u<<(page[g]-1);
    }
    return 0;
}
