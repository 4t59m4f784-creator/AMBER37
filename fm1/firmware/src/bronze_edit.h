/* SPDX-License-Identifier: GPL-3.0-only
 * FM-1 foreground renderer. Same panel values and page indexing as turn().
 * No new bitmap, LCD buffer, timer, audio callback or persistent state. */
typedef struct {
    const char *name;
    char text[16];
    unsigned pos;
} edit_cell_t;
static edit_cell_t edit_old[4];
static unsigned edit_valid;
static play_title_t edit_last;
static const char *const edit_labels[KS_NPARAM]={
    [P_O1_OCT]="O1 OCT","O1 WAVE","O2 OCT","O2 WAVE","O2 CENT","BEAT","SYNC","KEY RST","DUO","KB CTRL",
    [P_MX_O1]="OSC 1",[P_MX_O2]="OSC 2",[P_MX_SUB]="SUB",[P_MX_NOISE]="NOISE",[P_MX_FB]="FDBK",
    [P_ON_O1]="OSC1 ON",[P_ON_O2]="OSC2 ON",[P_ON_SUB]="SUB ON",[P_ON_NOISE]="NOIS ON",[P_ON_FB]="FDBK ON",
    [P_CUTOFF]="CUTOFF","RESO","DRIVE","SLOPE","EG AMT","KB TRK",
    [P_GL_TIME]="GLIDE","GL OSC","GL TYPE","GATED","LEGATO","GL ON",
    [P_AR_RATE]="RATE","SYNC","RANGE","BK/FWD","INVERT","PATTERN","ARP ON","LATCH","GATE","DIV","SWING",
    [P_VOLUME]="VOICE V","FINE","KB OCT","PRIOR.","BEND UP","BEND DN","BEND TO"
};
static const char *edit_label(unsigned id){
    static const char *const mod[M_COUNT]={"RATE","SOURCE","HI RNG","SYNC","KEY RST","PITCH","TO OSC","FILTER",
        "DEST","AMOUNT","PGM SRC","PGM DST","WHEEL","VEL","AFT","KB TRK"};
    static const char *const env[E_COUNT]={"ATTACK","DECAY","SUST","REL","DELAY","HOLD","VEL","KB TRK","MULTI","RESET","SYNC","LOOP","LATCH","EXP ATK","DIV"};
    if(id<P_FEG)return mod[id>=P_MOD2?id-P_MOD2:id];
    if(id<P_O1_OCT)return env[id>=P_AEG?id-P_AEG:id-P_FEG];
    return edit_labels[id];
}
static void edit_set(edit_cell_t *c,const char *name,unsigned n,unsigned hi,const char *word){
    c->name=name;
    c->pos=limitu((n*48u+hi/2u)/hi,48);
    if(word){
        unsigned j=0;
        while(word[j] && j+1<sizeof c->text){c->text[j]=word[j];j++;}
    }else numeric(c->text,n);
}
static void edit_on(edit_cell_t *c,const char *name,unsigned active){
    edit_set(c,name,!!active,1,active?"ON":"OFF");
}
static void edit_param(edit_cell_t *c,unsigned id){
    if(id==KS_NPARAM){
        if(page==PG_OSC)edit_set(c,"DRIFT %",100u-panel.drift_cut,100,0);
        return;
    }
    const ks_param_t *p=&KS_PARAMS[id];
    const char *name=edit_label(id);
    float u=panel.p[id];
    if(id==P_AR_ON && panel.p[P_AR_PATTERN]>=AP_REC)
        edit_set(c,name,0,1,seq_record?"REC":"OFF");
    else if(p->kind==PK_CHOICE){
        unsigned i=limitu((int)u,p->count-1);
        edit_set(c,name,i,p->count-1,p->choice[i]);
    }else if(p->kind==PK_SWITCH)edit_on(c,name,u>.5f);
    else{
        c->name=name;
        c->pos=limitu((int)(u*48.f+.5f),48);
        if(id==P_O2_FREQ){
            int cents=tune_cents(); c->text[0]=cents<0?'-':'+';
            numeric(c->text+1,(unsigned)(cents<0?-cents:cents));
        }else numeric(c->text,(unsigned)(u*100.f+.5f));
    }
}
static void edit_fx(edit_cell_t *c,unsigned k){
    static const char *const shapes[]={"SINE","TRI","SAW UP","SAW DOWN","SQUARE","RANDOM"};
    const kf_echo_t *a=&panel.echo;
    unsigned g=fx_group();
    if(page==PG_DELAY && a->analog && row){
        if(!k){
            edit_set(c,"RATE HZ",a->rate,127,0);
            fmt_fix(c->text,(int32_t)kf_echo_hz100(a->rate),2);
        }else if(k==1)edit_set(c,"DEPTH",a->depth,127,0);
        else if(k==2)edit_set(c,"WAVE",a->shape,5,shapes[a->shape]);
        else edit_set(c,"TIME",a->free_time,1,a->free_time?"FREE":"SYNC");
    }else if(!k)edit_on(c,"EFFECT",panel.mask&(1u<<g));
    else if(page==PG_DELAY && k==1 && a->free_time){
        edit_set(c,"TIME MS",a->time,127,0); numeric(c->text,kf_delay_ms(*a));
    }else{
        unsigned i=fx_first(g)+k-1;
        edit_set(c,i==KF_DLY_FB?"FDBK":(page==PG_REVERB && k==3)?"PRE DLY":fx_names[i],
                 panel.fx[i],kf_max[i],i==KF_DLY_TIME?delay_names[panel.fx[i]]:0);
    }
}
static void edit_cell(edit_cell_t *c,unsigned k,const uint8_t *ids,unsigned count){
    if(page==PG_GLOBAL){
        if(!k){
            unsigned t=ext_clock?ext_bpm:bpm;
            edit_set(c,ext_clock?"EXT BPM":"BPM",limitu((int)t-40,200),200,0); numeric(c->text,t);
        }else if(k==1)edit_set(c,"USB CLK",am_send_clock,2,!am_send_clock?"OFF":ext_clock?"EXT HOLD":am_send_clock==2?"CLK+ST":"ARP+SEQ");
        else if(k==2)edit_set(c,"MIDI",midi_ch,16,midi_ch?0:"OMNI");
        else edit_on(c,"LED",pad_level);
    }else if(page==PG_CAL){
        if(!k){
            unsigned n=learning?(unsigned)(travel_count<0?-travel_count:travel_count):arc_edit;
            edit_set(c,learning?"LEARN":arc_edit==travel?"ARC":"ARC *",limitu((int)n-12,244),244,0);
            numeric(c->text,n);
        }
    }else if(page>=PG_CHORUS && page<=PG_REVERB)edit_fx(c,k);
    else if(row+k<count)edit_param(c,ids[row+k]);
}
static int edit_amp(void){return row==0 || (row>=8 && row<20);}
static void edit_header(unsigned count){
    play_title_t s={0};
    s.slot=pr_current;s.fav=favorite;s.modified=edited();s.dry=fx_dry;
    s.seq=page;s.tempo=row;s.mask=count;
    if(page==PG_DELAY || page==PG_REVERB)s.external=panel.fx[page==PG_DELAY?KF_DLY_MIX:KF_REV_MIX];
    memcpy(s.name,panel.name,sizeof s.name);
    if(edit_valid && !changed_bytes(&s,&edit_last,sizeof s))return;
    edit_last=s;
    cv_begin(240,56,KC_BG);plate();
    char v[18];
    if(s.slot<PR_NONE)pr_label(v,s.slot);
    else if(s.fav<8){memcpy(v,"FAV1",5);v[3]+=(char)s.fav;}
    else memcpy(v,"---",4);
    cv_label(119,6,v,KC_ACCENT);
    memcpy(v,s.name,8);v[8]=0;
    cv_label(155,6,s.dry?"FX DRY":v,s.dry?KC_ALERT:KC_DIM);
    if(s.modified)cv_label(224,6,"*",KC_ACCENT);
    cv_rect(6,27,228,1,KC_LINE);
    const char *title=page_name[page];
    if(page==PG_ENV)title=edit_amp()?"AMP ENV":"FILTER ENV";
    if(page==PG_ARP)title="ARPEGGIATOR";
    if(page==PG_DELAY && row)title="DELAY MOD";
    stage_text(7,35,title,2,2,KC_INK);
    if(count){
        char pages[]="SEL 1/1";pages[4]+=row/4;pages[6]+=(count-1)/4;
        cv_label(176,35,pages,KC_ACCENT);
    }else if(page==PG_GLOBAL)cv_label(184,35,"SETUP",KC_DIM);
    else if(page==PG_CAL)cv_label(158,35,"< BACK",KC_ACCENT);
    else if(page==PG_REVERB || page==PG_DELAY){
        numeric(v,panel.fx[page==PG_REVERB?KF_REV_MIX:KF_DLY_MIX]);
        cv_label(142,35,"SEL MIX",KC_DIM);
        cv_label(233-lcd_text_width(v),35,v,KC_ACCENT);
    }
    panel_blit(0);
}
static void edit_value(int x,const char *v){
    unsigned n=lcd_text_width(v)/8;
    if(n<=4)stage_text(x+31-(int)n*6,96,v,2,2,KC_ACCENT);
    else if(n<=7)cv_label(x+30-(int)n*4,95,v,KC_ACCENT);
    else{
        /* Preserve names such as OSC 1 PITCH on a 60 px tile. */
        if(n==10 && v[0]=='A' && v[1]=='F'){cv_label(x+10,88,"AFTER",KC_ACCENT);cv_label(x+10,103,"TOUCH",KC_ACCENT);return;}
        if(n==10 && v[0]=='M' && v[1]=='U'){cv_label(x+10,88,"MULTI",KC_ACCENT);cv_label(x+10,103,"DRIVE",KC_ACCENT);return;}
        if(n==9 && v[0]=='R'){cv_label(x+14,96,"RESO",KC_ACCENT);return;}
        unsigned split=0;
        for(unsigned j=1;j<=7;j++)if((v[j]==' '||v[j]=='/') && n-j<=8)split=j;
        if(!split)split=n/2;
        char line[8];memcpy(line,v,split);line[split]=0;
        cv_label(x+30-(int)split*4,88,line,KC_ACCENT);
        v+=split;if(*v==' '||*v=='/')v++;
        cv_label(x+30-lcd_text_width(v)/2,103,v,KC_ACCENT);
    }
}
static void edit_tile(int x,unsigned k,const edit_cell_t *c){
    if(c->name){
        char key[]="K1";key[1]+=k;
        cv_label(x+22,3,key,KC_DIM);
        bronze_face(c->pos,0,x,21);
        cv_label(x+30-lcd_text_width(c->name)/2,71,c->name,KC_INK);
        edit_value(x,c->text);
    }else if(page==PG_CAL){
        char v[8];numeric(v,travel);
        if(k==1){cv_label(x+6,31,"ACTIVE",KC_DIM);cv_label(x+30-lcd_text_width(v)/2,56,v,KC_ACCENT);}
        if(k==2){cv_label(x+18,31,"SEL",KC_DIM);cv_label(x+10,56,learning?"SET":"LEARN",KC_INK);}
        if(k==3){cv_label(x+14,31,"PLAY",KC_DIM);cv_label(x+14,56,"SAVE",KC_INK);}
    }
}
/* The footer can change independently of the four visible controls.
 * Keep the exact relevant values, never a lossy hash. Always pass notices. */
static int edit_foot_dirty(void){
    typedef struct {
        unsigned pg,sub,master,ch,signal,clock,tempo,latch,learn,fx;
        float detail[6];
    } foot_key;
    static foot_key previous;
    if(fault_muted || (message && fm1_ms-notice_start<2000u)){previous.pg=0;return 1;}
    foot_key key={page,row,fm_master,midi_ch,fm_received && fm1_ms-fm_activity<180u,
                  ext_clock,ext_clock?ext_bpm:bpm,panel.p[P_AR_LATCH]>.5f,learning,
                  panel.echo.analog*2u+panel.echo.free_time,{0}};
    if(page==PG_ENV)memcpy(key.detail,panel.p+(edit_amp()?P_AEG:P_FEG),4*sizeof(float));
    if(page==PG_FILTER){key.detail[0]=panel.p[P_KBTRACK];key.detail[1]=panel.p[P_SLOPE];}
    if(page==PG_MIX)for(int k=0;k<6;k++)key.detail[k]=panel.p[mix_params[4+k]];
    if(edit_valid && !changed_bytes(&key,&previous,sizeof key))return 0;
    previous=key;return 1;
}
static void edit_foot(void){
    if(fault_muted || (message && fm1_ms-notice_start<2000u) ||
        !(page==PG_ENV || page==PG_MIX || page==PG_FILTER || page==PG_GLOBAL ||
          page==PG_DELAY || (page==PG_OSC && row==4))){
        draw_footer();return;
    }
    char v[14];
    cv_begin(240,64,KC_BG);cv_rect(6,1,228,1,KC_LINE);
    if(page==PG_ENV){
        const float *p=panel.p+(edit_amp()?P_AEG:P_FEG);
        /* No minimum horizontal segment at A=0, D=0 or R=0.
         * The sustain plateau retains at least 39 px at maximum times. */
        int ax=8+(int)(p[E_A]*60.f+.5f),dx=ax+(int)(p[E_D]*66.f+.5f);
        int rx=231-(int)(p[E_R]*58.f+.5f),h=55-(int)(p[E_S]*44.f+.5f);
        cv_rect(8,55,224,1,KC_LINE);
        cv_line(8,55,ax,11,KC_ACCENT);cv_line(ax,11,dx,h,KC_ACCENT);
        cv_line(dx,h,rx,h,KC_ACCENT);cv_line(rx,h,231,55,KC_ACCENT);
    }else if(page==PG_FILTER){
        cv_label(8,11,"SLOPE",KC_DIM);cv_label(155,11,"KEY TRACK",KC_DIM);
        for(int j=0;j<4;j++){
            int active=(int)panel.p[P_SLOPE]==j;numeric(v,(j+1)*6);
            if(active)cv_rect(7+32*j,32,28,22,KC_ACCENT);
            cv_lcd_text_on(21+32*j-lcd_text_width(v)/2,35,v,active?KC_BG:KC_INK,active?KC_ACCENT:KC_BG);
        }
        numeric(v,(unsigned)(panel.p[P_KBTRACK]*100+.5f));
        stage_text(191-6*(lcd_text_width(v)/8),36,v,2,2,KC_INK);
    }else if(page==PG_MIX){
        cv_label(7,11,"FEEDBACK",KC_DIM);
        numeric(v,(unsigned)(panel.p[P_MX_FB]*100+.5f));cv_label(85,11,v,KC_ACCENT);
        static const char *const tags[]={"OSC1","OSC2","SUB","NOISE","FB"};
        for(int k=0;k<5;k++){
            int on=panel.p[mix_params[5+k]]>.5f;
            cv_rect(4+47*k,32,44,22,on?KC_ACCENT:KC_LINE);
            cv_lcd_text_on(26+47*k-lcd_text_width(tags[k])/2,35,tags[k],on?KC_BG:KC_INK,on?KC_ACCENT:KC_LINE);
        }
    }else if(page==PG_GLOBAL){
        cv_label(10,10,"SEL THEME",KC_DIM);cv_label(178,10,"BRONZE",KC_ACCENT);
        cv_label(10,37,"PLAY PREFS   SAVE BOOT",KC_INK);
    }else if(page==PG_DELAY){
        cv_label(10,10,panel.echo.analog?"ALG ANALOG":"ALG PING PONG",KC_INK);
        cv_label(153,10,row?"PRE MOD":panel.echo.free_time?"PRE FREE":"PRE SYNC",KC_ACCENT);
        if(panel.echo.analog)cv_label(10,37,row?"EDIT   DELAY":"EDIT   DELAY MOD",KC_DIM);
    }else{
        cv_label(10,10,"K1 SEMITONES",KC_INK);
        cv_label(10,37,"PRESET CENTS",KC_ACCENT);
    }
    panel_blit(176);
}
static int edit_active(void){
    return (page>=PG_OSC && page<=PG_VOICE) || (page>=PG_CHORUS && page<=PG_GLOBAL && !seq_grid_active()) || page==PG_CAL;
}
static void bronze_edit(void){
    uint8_t ids[32];
    unsigned count=param_ids(page,ids);
    if(edit_last.seq==PG_CAL && page!=PG_CAL)edit_valid=0;
    edit_header(count);
    unsigned dirty=0;
    for(unsigned k=0;k<4;k++){
        edit_cell_t c={0};
        edit_cell(&c,k,ids,count);
        if(!edit_valid || page==PG_CAL || changed_bytes(&c,&edit_old[k],sizeof c)){
            edit_old[k]=c;dirty|=1u<<k;
        }
    }
    /* One LCD window per contiguous run, including the full page case. */
    for(unsigned k=0;k<4;){
        if(!(dirty&(1u<<k))){k++;continue;}
        unsigned start=k;
        while(k<4 && (dirty&(1u<<k)))k++;
        cv_begin(60*(k-start),120,KC_BG);
        for(unsigned j=start;j<k;j++)edit_tile(60*(j-start),j,&edit_old[j]);
        panel_region(60*start,56);
    }
    if(edit_foot_dirty())edit_foot();
    edit_valid=1;
}
