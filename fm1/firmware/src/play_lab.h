/* SPDX-License-Identifier: GPL-3.0-only
 * FM-1 lab: compare PLAY only. All state below belongs to the foreground.
 * The existing audio callback and 64-sample capture remain untouched. */
typedef struct {
    unsigned slot, fav, modified, duo, mask, dry, seq, external, tempo;
    int oct;
    char name[17];
} play_title_t;
typedef struct {
    unsigned fault, bypass, seq, midi, master, input, tempo, external, perf;
    int battery;
    const char *notice;
} play_status_t;
static play_title_t old_title;
static play_status_t old_status;
static unsigned play_valid, scope_stamp;
static int changed_bytes(const void *a,const void *b,unsigned n){
    const unsigned char *p=a,*q=b;
    while(n--) if(*p++!=*q++)return 1;
    return 0;
}
#include "bronze_art.h"
static void plate(void){
    for(unsigned y=0;y<18;y++)for(unsigned x=0;x<106;x++)
        cv_pset(x+6,y+5,art_badge[y*106+x]);
}
static void bronze_head(const play_title_t *s){
    char v[12];
    cv_begin(240,56,KC_BG);
    plate();
    char oct[3]={s->oct<0?'-':'+',(char)('0'+(s->oct<0?-s->oct:s->oct)),0};
    cv_label(118,6,oct,KC_DIM);
    cv_label(142,6,s->duo?"DUO":"MONO",KC_INK);
    if(s->dry)cv_label(185,6,"FX DRY",KC_ALERT);
    else {
        cv_label(184,6,"CH",s->mask&KF_CHORUS?KC_ACCENT:KC_LINE);
        cv_label(202,6,"DL",s->mask&KF_DELAY?KC_ACCENT:KC_LINE);
        cv_label(220,6,"RV",s->mask&KF_REVERB?KC_ACCENT:KC_LINE);
    }
    cv_rect(6,27,228,1,KC_LINE);
    if(s->slot<PR_NONE)pr_label(v,s->slot);
    else if(s->fav<8){memcpy(v,"FAV1",5);v[3]+=(char)s->fav;}
    else memcpy(v,"---",4);
    cv_rect(6,32,42,21,KC_ACCENT);
    cv_rect(7,32,40,1,0xff32);
    if(s->slot>=PR_NONE && s->fav<8)cv_lcd_text_on(11,35,v,KC_BG,KC_ACCENT);
    else stage_text(10,36,v,2,2,KC_BG);
    if(lcd_text_width(s->name)<=14*8)stage_text(55,35,s->name,2,2,KC_INK);
    else cv_label(55,34,s->name,KC_INK);
    if(s->modified)stage_text(222,35,"*",2,2,KC_ACCENT);
    panel_blit(0);
}
static void bronze_face(unsigned i,int off,int dx,int dy){
        for(unsigned y=0;y<48;y++)for(unsigned x=0;x<48;x++)
            cv_pset(dx+x+6,dy+y,art_face[48*y+x]);
        if(!off){
            for(unsigned j=0;j<=i;j+=2)
                cv_rect(dx+29+arc[j][0],dy+23+arc[j][1],2,2,KC_ACCENT);
            const int8_t *p=arc[i];
            for(int j=0;j<2;j++)cv_line(dx+30+j+p[2],dy+24+p[3],dx+30+j+p[4],dy+24+p[5],0x1900);
        }
}
#include "bronze_edit.h"
static unsigned dial_cache[4];
static void bronze_dials(int all){
    static const char *const label[4]={"CUTOFF","RESO","DRIVE","GLIDE"};
    for(unsigned k=0;k<4;k++){
        int off=k==3 && panel.p[P_GL_ON]<.5f;
        unsigned i=off?0:limitu((int)(panel.p[fast[k]]*48.f+.5f),48);
        unsigned value=i+64u*off;
        if(!all && value==dial_cache[k])continue;
        dial_cache[k]=value;
        cv_begin(60,68,KC_BG);
        bronze_face(i,off,0,0);
        const char *t=off?"GL OFF":label[k];
        cv_label(30-lcd_text_width(t)/2,49,t,off?KC_DIM:KC_INK);
        panel_region(60*k,108);
    }
}

static void play_trace(void){
    if(bronze){
    cv_begin(228,52,0x0841);
    for(int x=1;x<8;x++)cv_rect(x*228/8,1,1,50,0x20e2);
    for(int y=13;y<52;y+=13)cv_rect(1,y,226,1,0x3123);
    cv_rect(0,0,228,1,KC_LINE);cv_rect(0,51,228,1,KC_LINE);
    cv_rect(0,0,1,52,KC_LINE);cv_rect(227,0,1,52,KC_LINE);
    draw_scope(8,26,44);
    if(seq_strip_active()){
        char tempo[12];tempo_label(tempo);
        cv_rect(2,2,58,16,0x0841);
        cv_label(4,2,"BPM",KC_DIM);
        cv_label(31,2,tempo,ext_clock?KC_ACCENT:KC_INK);
    }
    panel_region(6,56);
    }else{
    /* Exact inclusive y extent of F19: 63 +/- 32 relative to row 56. */
    cv_begin(212,65,KC_BG);
    draw_scope(0,32,64);
    panel_region(14,87);
    }
}

static void draw_ui(void){
    static unsigned last_theme;
    if(last_theme!=bronze){play_valid=0;last_theme=bronze;}
    if(bronze && edit_active() && !(page==PG_GLOBAL && host_page)){ play_valid=0;bronze_edit();return; }
    edit_valid=0;
    if(page!=PG_PLAY){
        play_valid=0;
        draw_top();draw_body();draw_footer();
        return;
    }
    unsigned now=fm1_ms,seq=seq_strip_active();
    play_title_t a={pr_current,favorite,edited(),panel.p[P_DUO]>.5f,panel.mask,fx_dry,
        seq,seq?ext_clock:0,seq&&!ext_clock?bpm:0,local_octave,{0}};
    memcpy(a.name,panel.name,sizeof a.name);
    play_status_t b={fault_muted,load_guard==2u,seq,midi_ch,fm_master,
        fm_received && now-fm_activity<180u,ext_clock?0:bpm,ext_clock,
        perf_visible(),bat_level,message && now-notice_start<2000u?message:0};
    int title=!play_valid || changed_bytes(&a,&old_title,sizeof a);
    int status=!play_valid || b.perf || changed_bytes(&b,&old_status,sizeof b);
    int trace=!play_valid || now-scope_stamp>=100u;
    if(bronze){
    if(title)bronze_head(&a);
    if(!play_valid){
        /* Scope updates cover x=6..233. Clear any old header/body at the
         * edges once on entry, never on the recurring trace refresh. */
        cv_begin(6,52,KC_BG);panel_region(0,56);panel_region(234,56);
    }
    if(trace || (title && (seq || old_title.seq))){scope_stamp=now;play_trace();}
    bronze_dials(!play_valid);
    }else{
    if(title){
        draw_top();draw_body();scope_stamp=now;
    }else if(trace){scope_stamp=now;play_trace();}
    }
    if(status)draw_footer();
    else if(seq && now-strip_draw_time>=8u)seq_strip_update();
    old_status=b;old_title=a;play_valid=1;
}
