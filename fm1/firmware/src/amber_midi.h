/* SPDX-License-Identifier: GPL-3.0-only
 * Amber 37 MIDI input. Foreground only. Shared by FM-1 and SMK-37.
 * Render tables with generate.py. Numbers from Sub 37 manual v1.1 pp.52-59.
 * 12000+ is the native Amber v1 order. Never expose packed storage fields. */
enum { AM_WHEEL=200 };
static const uint8_t am_cc[128]={
    [1]=AM_WHEEL+1, /* 1 */
    [3]=M1(M_RATE)+1, /* 3 */
    [4]=M1(M_PITCH)+1, /* 4 */
    [5]=P_GL_TIME+1, /* 5 */
    [7]=P_VOLUME+1, /* 7 */
    [8]=M2(M_RATE)+1, /* 8 */
    [9]=P_O1_WAVE+1, /* 9 */
    [11]=M1(M_FILTER)+1, /* 11 */
    [12]=P_O2_FREQ+1, /* 12 */
    [13]=P_O2_BEAT+1, /* 13 */
    [14]=P_O2_WAVE+1, /* 14 */
    [15]=M2(M_PITCH)+1, /* 15 */
    [16]=M2(M_FILTER)+1, /* 16 */
    [17]=M2(M_AMT)+1, /* 17 */
    [18]=P_DRIVE+1, /* 18 */
    [19]=P_CUTOFF+1, /* 19 */
    [20]=M1(M_AMT)+1, /* 20 */
    [21]=P_RES+1, /* 21 */
    [22]=P_KBTRACK+1, /* 22 */
    [23]=EF(E_A)+1, /* 23 */
    [24]=EF(E_D)+1, /* 24 */
    [25]=EF(E_S)+1, /* 25 */
    [26]=EF(E_R)+1, /* 26 */
    [27]=P_EGAMT+1, /* 27 */
    [28]=EA(E_A)+1, /* 28 */
    [29]=EA(E_D)+1, /* 29 */
    [30]=EA(E_S)+1, /* 30 */
    [31]=EA(E_R)+1, /* 31 */
    [65]=P_GL_ON+1, /* 65 */
    [69]=P_AR_LATCH+1, /* 69 */
    [70]=M1(M_PITCH_OSC)+1, /* 70 */
    [71]=M1(M_SOURCE)+1, /* 71 */
    [72]=M2(M_SOURCE)+1, /* 72 */
    [73]=P_AR_ON+1, /* 73 */
    [74]=P_O1_OCT+1, /* 74 */
    [75]=P_O2_OCT+1, /* 75 */
    [76]=M1(M_HI)+1, /* 76 */
    [77]=P_SYNC+1, /* 77 */
    [78]=M2(M_HI)+1, /* 78 */
    [79]=EF(E_KB)+1, /* 79 */
    [80]=EA(E_KB)+1, /* 80 */
    [81]=P_KBRESET+1, /* 81 */
    [82]=EF(E_RESET)+1, /* 82 */
    [83]=EA(E_RESET)+1, /* 83 */
    [85]=P_GL_TYPE+1, /* 85 */
    [86]=EF(E_VEL)+1, /* 86 */
    [87]=EA(E_VEL)+1, /* 87 */
    [88]=M2(M_PITCH_OSC)+1, /* 88 */
    [89]=P_KB_OCT+1, /* 89 */
    [91]=M1(M_DEST)+1, /* 91 */
    [92]=M2(M_DEST)+1, /* 92 */
    [93]=M1(M_KBRESET)+1, /* 93 */
    [94]=P_GL_LEGATO+1, /* 94 */
    [95]=M2(M_KBRESET)+1, /* 95 */
    [102]=P_GL_OSC+1, /* 102 */
    [103]=EF(E_DELAY)+1, /* 103 */
    [104]=EA(E_DELAY)+1, /* 104 */
    [105]=EF(E_HOLD)+1, /* 105 */
    [106]=EA(E_HOLD)+1, /* 106 */
    [107]=P_BEND_UP+1, /* 107 */
    [108]=P_BEND_DN+1, /* 108 */
    [109]=P_SLOPE+1, /* 109 */
    [110]=P_DUO+1, /* 110 */
    [111]=P_KBCTRL+1, /* 111 */
    [112]=EF(E_MULTI)+1, /* 112 */
    [113]=EA(E_MULTI)+1, /* 113 */
    [114]=P_MX_O1+1, /* 114 */
    [115]=P_MX_SUB+1, /* 115 */
    [116]=P_MX_O2+1, /* 116 */
    [117]=P_MX_NOISE+1, /* 117 */
    [118]=P_MX_FB+1, /* 118 */
};
static const uint8_t am_nr[119]={
    [0]=AM_WHEEL+1, /* 402 */
    [1]=P_AR_RATE+1, /* 403 */
    [2]=P_AR_SYNC+1, /* 404 */
    [3]=P_AR_RANGE+1, /* 405 */
    [4]=P_AR_BF+1, /* 406 */
    [6]=P_AR_INVERT+1, /* 408 */
    [7]=P_AR_PATTERN+1, /* 409 */
    [8]=P_AR_ON+1, /* 410 */
    [9]=P_AR_LATCH+1, /* 411 */
    [10]=P_AR_GATE+1, /* 412 */
    [11]=P_AR_DIV+1, /* 413 */
    [15]=P_GL_TIME+1, /* 417 */
    [16]=P_GL_OSC+1, /* 418 */
    [17]=P_GL_TYPE+1, /* 419 */
    [18]=P_GL_GATED+1, /* 420 */
    [19]=P_GL_LEGATO+1, /* 421 */
    [20]=P_GL_ON+1, /* 422 */
    [21]=M1(M_RATE)+1, /* 423 */
    [22]=M1(M_HI)+1, /* 424 */
    [23]=M1(M_SYNC)+1, /* 425 */
    [24]=M1(M_KBRESET)+1, /* 426 */
    [25]=M1(M_RATE)+1, /* 427 */
    [28]=M1(M_KBTRK)+1, /* 430 */
    [33]=M1(M_MW)+1, /* 435 */
    [34]=M1(M_VEL)+1, /* 436 */
    [35]=M1(M_AT)+1, /* 437 */
    [38]=M1(M_SOURCE)+1, /* 440 */
    [40]=M1(M_DEST)+1, /* 442 */
    [42]=M1(M_AMT)+1, /* 444 */
    [43]=M1(M_PITCH)+1, /* 445 */
    [44]=M1(M_FILTER)+1, /* 446 */
    [45]=M1(M_PITCH_OSC)+1, /* 447 */
    [46]=M2(M_RATE)+1, /* 448 */
    [47]=M2(M_HI)+1, /* 449 */
    [48]=M2(M_SYNC)+1, /* 450 */
    [49]=M2(M_KBRESET)+1, /* 451 */
    [50]=M2(M_RATE)+1, /* 452 */
    [53]=M2(M_KBTRK)+1, /* 455 */
    [58]=M2(M_MW)+1, /* 460 */
    [59]=M2(M_VEL)+1, /* 461 */
    [60]=M2(M_AT)+1, /* 462 */
    [63]=M2(M_SOURCE)+1, /* 465 */
    [65]=M2(M_DEST)+1, /* 467 */
    [67]=M2(M_AMT)+1, /* 469 */
    [68]=M2(M_PITCH)+1, /* 470 */
    [69]=M2(M_FILTER)+1, /* 471 */
    [70]=M2(M_PITCH_OSC)+1, /* 472 */
    [77]=P_O1_OCT+1, /* 479 */
    [78]=P_O1_WAVE+1, /* 480 */
    [79]=P_SYNC+1, /* 481 */
    [80]=P_KBRESET+1, /* 482 */
    [81]=P_O2_OCT+1, /* 483 */
    [82]=P_O2_WAVE+1, /* 484 */
    [83]=P_KBCTRL+1, /* 485 */
    [84]=P_DUO+1, /* 486 */
    [85]=P_O2_FREQ+1, /* 487 */
    [86]=P_O2_BEAT+1, /* 488 */
    [87]=P_MX_O1+1, /* 489 */
    [88]=P_ON_O1+1, /* 490 */
    [89]=P_ON_SUB+1, /* 491 */
    [90]=P_MX_SUB+1, /* 492 */
    [91]=P_MX_O2+1, /* 493 */
    [92]=P_ON_O2+1, /* 494 */
    [93]=P_ON_NOISE+1, /* 495 */
    [94]=P_MX_NOISE+1, /* 496 */
    [95]=P_MX_FB+1, /* 497 */
    [96]=P_ON_FB+1, /* 498 */
    [97]=P_CUTOFF+1, /* 499 */
    [98]=P_RES+1, /* 500 */
    [99]=P_DRIVE+1, /* 501 */
    [100]=P_SLOPE+1, /* 502 */
    [101]=P_EGAMT+1, /* 503 */
    [102]=P_KBTRACK+1, /* 504 */
    [103]=EF(E_A)+1, /* 505 */
    [104]=EF(E_D)+1, /* 506 */
    [105]=EF(E_S)+1, /* 507 */
    [106]=EF(E_R)+1, /* 508 */
    [107]=EF(E_DELAY)+1, /* 509 */
    [108]=EF(E_HOLD)+1, /* 510 */
    [109]=EF(E_VEL)+1, /* 511 */
    [110]=EF(E_KB)+1, /* 512 */
    [111]=EF(E_MULTI)+1, /* 513 */
    [112]=EF(E_RESET)+1, /* 514 */
    [113]=EF(E_SYNC)+1, /* 515 */
    [114]=EF(E_LOOP)+1, /* 516 */
    [115]=EF(E_LATCH)+1, /* 517 */
    [116]=EF(E_DIV)+1, /* 518 */
    [118]=EF(E_EXP)+1, /* 520 */
};

typedef struct {
    uint32_t stamp,epoch;
    uint8_t cc,high,msb,lsb;
} am_state_t;
static am_state_t am_rx[16];

static unsigned am_div(unsigned v){
    static const uint8_t div[21]={0,1,1,2,2,3,4,5,5,4,6,8,7,9,11,10,12,13,14,15,15};
    return div[v];
}

static void am_fx(unsigned ix,unsigned v){
    if(ix<KF_COUNT){
        if(v>kf_max[ix])return;
        panel.fx[ix]=v;
    }else if(ix<=13){
        if(v>1)return;
        unsigned bit=1u<<(ix-11);
        panel.mask=v?panel.mask|bit:panel.mask&~bit;
    }else if(ix<=19){
        if(v>(ix<=15?1:ix==19?5:127))return;
        uint8_t *p=(uint8_t *)&panel.echo;
        p[ix-14]=v;
    }else if(ix==20 && v<=1)fx_dry=v;
    else if(ix==21 && v>=40 && v<=240)bpm=v;
    else return;
    publish(0);
}

/* CC uses switch thresholds. NRPN uses raw indices, or a full 14-bit knob. */
static void am_set(unsigned id,unsigned v,unsigned scale,unsigned nr){
    if(id==AM_WHEEL){
        if(scale==127)queue_event(0xB0,1,v);
        else queue_detail(0xB0,1,v>>7,1+(v&127));
        return;
    }
    if(id>=P_QUALITY || page==PG_SAVE || save_mute)return;
    unsigned kind=KS_PARAMS[id].kind;
    if(nr<12000){
        if(id==M1(M_RATE) || id==M2(M_RATE)){
            if(nr==427 || nr==452){
                if(v<21)set_param(id,am_div(v)/15.f);
                return;
            }
            if(!nr && panel.p[id+M_SYNC]>.5f){
                unsigned c=scale==127?v:v>>7;
                set_param(id,am_div((c*21u)>>7)/15.f);
                return;
            }
        }
        if(id==M1(M_HI) || id==M2(M_HI)){
            if(nr && v>2)return;
            v=v>=(nr?2:85);
        }else if(kind==PK_SWITCH && !nr)v=v>=64;
        else if(kind==PK_CHOICE){
            if(id==P_AR_RANGE){if(v>6)return;v=v==0?0:v>=5?4:v-1;}
            else if(id==P_AR_DIV || id==EF(E_DIV)){if(v>=21)return;v=am_div(v);}
            else if(id==M1(M_DEST)||id==M2(M_DEST)){
                if(!nr)v=(v>=18)+(v>=37)+(v>=55)+(v>=73)+(v>=91)+(v>=110);
                if(v==3 || v==4)v=7-v;
            }else if(id==P_GL_OSC || id==M1(M_PITCH_OSC) || id==M2(M_PITCH_OSC) || id==P_KBCTRL){
                if(!nr)v=id==P_KBCTRL ? (v>=32)+(v>=64) : (v>=43)+(v>=85);
                if(v<2)v=1-v;
            }else if(!nr){
                if(id==P_GL_TYPE)v=(v>=43)+(v>=85);
                else if(id==P_KB_OCT)v=(v>=26)+(v>=51)+(v>=77)+(v>=102);
                else if(id==M1(M_SOURCE)||id==M2(M_SOURCE))v=(v>=21)+(v>=43)+(v>=64)+(v>=85)+(v>=107);
                else if(id==P_BEND_UP || id==P_BEND_DN)v=v<6?v:v<=9?6:v<=18?7:8;
                else v>>=5;
            }
        }
    }
    if(kind==PK_SWITCH || kind==PK_CHOICE){
        if(v>=(kind==PK_SWITCH?2:KS_PARAMS[id].count))return;
        if(id==P_AR_PATTERN && (v==AP_REC || seq_record))return;
        set_param(id,(float)v);
    }else{
        float x=(float)v/scale;
        if(kind==PK_BIPOLAR && v==(scale+1)/2)x=.5f;
        set_param(id,x);
    }
}

static int am_input(unsigned ch,unsigned a,unsigned b){
    am_state_t *s=&am_rx[ch];
    unsigned prev=s->cc;
    s->cc=0;
    if(a==99 || a==98 || a==100 || a==101){
        if(a==99){s->msb=b+1;s->lsb=0;}
        else if(a==98)s->lsb=b+1;
        else s->msb=s->lsb=0;
        return 1;
    }
    if(a==6 || a==38){
        if(!s->msb || !s->lsb)return 1;
        if(a==38){
            if(prev!=6 || s->epoch!=reload_epoch || fm1_ms-s->stamp>80u)return 1;
            unsigned n=(s->msb-1u)*128u+s->lsb-1u,v=(s->high<<7)|b;
            if(n>=402 && n<=520 && am_nr[n-402])am_set(am_nr[n-402]-1,v,16383,n);
            else if(n>=12000 && n<12000+P_QUALITY)am_set(n-12000,v,16383,n);
            else if(n>=12200 && n<=12221 && page!=PG_SAVE && !save_mute)am_fx(n-12200,v);
            return 1;
        }
    }else if(a>32 && a<64){
        if(prev==a-32 && am_cc[prev] && s->epoch==reload_epoch && fm1_ms-s->stamp<=80u)
            am_set(am_cc[prev]-1,(s->high<<7)|b,16383,0);
        return 1;
    }else if(am_cc[a])am_set(am_cc[a]-1,b,127,0);
    else return 0;
    if(a<32){s->cc=a;s->high=b;s->stamp=fm1_ms;s->epoch=reload_epoch;}
    return 1;
}
