/* SPDX-License-Identifier: GPL-3.0-only
 * Amber mono echo. One full-rate delay line occupies the two ping-pong
 * lines. Q14 read position, Q12 modulation, two-pole loss per repeat.
 * Only the audio interrupt touches this state. */
_Static_assert(DLY_MAX==32768u, "mono echo uses the two contiguous 32k taps");
static kf_echo_t echo_cfg;
static unsigned echo_mode,echo_written=65536u;
static uint32_t echo_head,echo_phase,echo_inc,echo_random=0xa12534b9u;
static int32_t echo_manual,echo_speed;
static int32_t echo_time,echo_base,echo_delta,echo_amount,echo_color,echo_low,echo_low2;
static void echo_reset(void){
    echo_head=echo_written=echo_phase=0;
    echo_time=echo_delta=echo_low=echo_low2=0;
    dl.w=dr.w=0;
    dly_lpl=dly_lpr=0;
}
static void echo_block(unsigned div,uint32_t quarter,unsigned tone){
    /* Ramp down the old type before reassigning the line. No bulk IRQ clear. */
    if(echo_mode!=echo_cfg.analog){
        if(smooth_d)dly_mix=0;
        else {
            echo_reset();echo_mode=echo_cfg.analog;
            dly_cur=dly_time;
        }
    }
    if(!echo_mode)return;
    unsigned frames=echo_cfg.free_time?(kf_echo_ms(echo_cfg.time)*441u+5u)/10u:
        quarter*DDIV_NUM[div]/DDIV_DEN[div];
    if(frames>61740u)frames=61740u;
    if(frames<882u)frames=882u;
    echo_base=(int32_t)(frames<<14);
    echo_inc=kf_echo_hz100(echo_cfg.rate)*974u;
    echo_amount=(int32_t)(echo_cfg.depth*echo_cfg.depth*560u/16129u);
    /* The longest settings pass less treble, even at the same tone. */
    echo_color=(int32_t)((33u+tone*tone*129u/16129u)*65536u/(65536u+frames));
    if(!echo_time || !echo_cfg.free_time || (!dly_active && !smooth_d)){
        if(!echo_time || (echo_cfg.free_time && !dly_active && !smooth_d))echo_time=echo_base;
        echo_manual=echo_base;echo_speed=0;
    }
}
static inline void echo_segment(unsigned n){
    if(!echo_mode || !n)return;
    uint32_t prev=echo_phase;
    echo_phase+=echo_inc*n;
    if(echo_phase<prev)echo_random=echo_random*1664525u+1013904223u;
    int32_t t=tri_q(echo_phase)*2;
    switch(echo_cfg.shape){
    case 0:t=(t*(8192-(t<0?-t:t)))>>12;break; /* rounded triangle */
    case 1:break;
    case 2:t=(int32_t)(echo_phase>>19)-4096;break;
    case 3:t=4095-(int32_t)(echo_phase>>19);break;
    case 4:t=echo_phase>>31?4095:-4096;break;
    default:t=(int32_t)(echo_random>>19)-4096;break;
    }
    /* FREE: move the read head continuously. Ease into and out of the
     * pitch excursion separately from the LFO, without a second tap.
     * Q14 position. Per-segment control, max 0.42 samples/sample. */
    if(echo_cfg.free_time && (echo_manual!=echo_base || echo_speed)){
        int32_t err=echo_base-echo_manual;
        int32_t want=err/1536;
        if(want>6881)want=6881;
        if(want< -6881)want= -6881;
        int32_t diff=want-echo_speed;
        int32_t dv=diff*(int32_t)n/256;
        echo_speed+=dv?dv:(diff>0)-(diff<0);
        int32_t move=echo_speed*(int32_t)n;
        if((err>=0 && move>=err) || (err<=0 && move<=err) ||
           (!want && !echo_speed)){
            echo_manual=echo_base;echo_speed=0;
        }else echo_manual+=move;
    }
    int32_t delta=echo_manual+t*echo_amount*4-echo_time;
    /* Limit pitch excursion during jumps, with no hard read-head reset. */
    int32_t bound=(int32_t)n*8192;
    delta=delta>bound?bound:delta< -bound?-bound:delta;
    echo_delta=n==64?delta/64:n==16?delta/16:delta/(int32_t)n;
}
static inline int32_t echo_sample(int32_t input){
    int16_t *ring=fx_mem+CHO_N;
    echo_time+=echo_delta;
    uint32_t back=(unsigned)echo_time>>14;
    unsigned ix=(echo_head-back)&65535u;
    int32_t a=ring[ix],b=ring[(ix-1u)&65535u];
    int32_t tap=a+(((b-a)*(echo_time&16383)+8192)>>14);
    if(echo_written<65536u){
        if(echo_written<back)tap=0;
        else if(echo_written==back)tap=a+(((-a)*(echo_time&16383)+8192)>>14);
        echo_written++;
    }
    /* Keep fractional bits across the two IIR poles. Truncate feedback
       toward zero so a negative one-LSB tail cannot recirculate forever. */
    echo_low+=((tap*64-echo_low)*echo_color)>>8;
    echo_low2+=((echo_low-echo_low2)*echo_color)>>8;
    int32_t wet=echo_low2/64;
    int32_t x=input+(wet*dly_fb)/32768;
    /* Unity through the centre, bounded smooth knee. */
    int32_t mag=x<0?-x:x;
    if(mag>10000){
        int32_t d=mag-10000;
        mag=d>=24576?22288:mag-((d*d)/49152);
        x=x<0?-mag:mag;
    }
    ring[echo_head]=(int16_t)x;
    echo_head=(echo_head+1u)&65535u;
    return wet;
}
