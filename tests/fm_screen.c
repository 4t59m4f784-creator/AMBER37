// SPDX-License-Identifier: GPL-3.0-only
// Render the loader with the real pixel routines but no USB or device access.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
static uint8_t panel[240][240][3];
static void lcd_init(void) {}
static void lcd_sync(void) {}
static void lcd_fill(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t c) {
    assert(x+w<=240 && y+h<=240);
    for(unsigned j=y;j<y+h;j++) for(unsigned i=x;i<x+w;i++){
        panel[j][i][0]=(c>>11)*255/31;
        panel[j][i][1]=((c>>5)&63)*255/63;
        panel[j][i][2]=(c&31)*255/31;
    }
}
#if BOARD_SMK37
#include "../smk/firmware/loader/ldr_screen.c"
#else
#include "../fm1/firmware/loader/ldr_screen.c"
#endif
static unsigned ink(unsigned y, unsigned height) {
    unsigned count=0;
    for(unsigned j=y;j<y+height;j++) for(unsigned x=0;x<240;x++)
        count+=panel[j][x][0]==255 && panel[j][x][1]==(44*255/63) && panel[j][x][2]==(7*255/31);
    return count;
}
int main(void) {
    assert(!strcmp(LDR_NAME,"AMBER 37"));
    assert(!strcmp(LDR_AUTHOR,"MARCUS PADRINI"));
    ldr_screen();
    assert(ink(34,28)>0 && ink(212,14)>0);
    static uint8_t footer[14][240][3];
    memcpy(footer,&panel[212],sizeof footer);
    for(unsigned i=0;i<80;i++) ldr_anim(i*60);
    for(unsigned p=0;p<=100;p++) {
        ldr_bar(p,100);
        assert(ldr_pct==p);
        assert(!memcmp(footer,&panel[212],sizeof footer));
        if(p==65){
            printf("P6\n240 240\n255\n");
            assert(fwrite(panel,1,sizeof panel,stdout)==sizeof panel);
        }
    }
    ldr_failed();
    assert(!memcmp(footer,&panel[212],sizeof footer));
    assert(!ldr_missing);
}
