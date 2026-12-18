// SPDX-License-Identifier: GPL-3.0-only
/* R67: the lower eight pads only own temporary modulation. Never change
 * panel.p, sound_epoch or MIDI OUT per pressure sample. */
static unsigned xp_pending, xp_chord;
static volatile unsigned xp_down;
static float xp_level[8], xp_at, xp_pitch;
static volatile float xp_mod;
static float mw_base,mw_stage,mw_prev;
static unsigned xp_tail,xp_last,xp_notice,xp_release;
static volatile unsigned xp_reading[8];
/* Two moving averages, lengths 8 and 5. Equivalent finite impulse
 * response in 12 blocks; no coefficient divisions in the hot loop. */
static float xp_history[8][12], xp_prev[2];
static unsigned xp_interp;

static const char *const xp_label[]={
    "AFTERTOUCH","MOD WHEEL","PITCH DOWN","PITCH UP","CUTOFF","RESONANCE","MULTIDRIVE","FEEDBACK"
};
static int xp_available(void)
{
    return !seq_grid_active() && page!=PG_PRESET && page!=PG_SAVE &&
           page!=PG_DIAG && page!=PG_CAL && page!=PG_GLOBAL && !fault_muted;
}
static int xp_live(void) { return xp_view && xp_available(); }
static void xp_buttons(unsigned *pressed,unsigned released)
{
    const unsigned pair=(1u<<BTN_KNOB_BANK)|(1u<<BTN_FADER_BANK);
    unsigned start=*pressed & pair;
    *pressed &= ~pair;
    if(xp_chord){
        if(!(fm1_in.buttons & pair)) xp_chord=0;
        return;
    }
    xp_pending|=start;
    if(start && xp_pending==pair && ((fm1_in.buttons | start)&pair)==pair){
        xp_pending=0; xp_chord=1;
        if(xp_available()){
            xp_notice=xp_down=0; xp_bank^=1u; xp_view=xp_bank; perf_active=0;
            say(xp_bank?"XP ON":"XP OFF");
        }
        return;
    }
    *pressed |= xp_pending & released;
    xp_pending &= ~released;
}
static void xp_pad(unsigned idx,int pressed)
{
    if(!pressed){
        if(xp_down&(1u<<idx)){
            xp_down &= ~(1u<<idx);
            if(idx==xp_last && xp_down){
                for(unsigned j=0;j<8;j++)if(xp_down&(1u<<j)){xp_last=j;break;}
            }
            xp_release=fm1_ms;ui_dirty=1;
        }
        return;
    }
    xp_last=idx;
    xp_down |= 1u<<idx;
    message=0;perf_active=0;xp_notice=ui_dirty=1;
}
/* All functions below run in the audio context. Preserve the last physical
 * or external value even if it changes while the pad is held. */
static void xp_controls(unsigned mask)
{
    if(mask&1u)ks_pressure(engine,xp_at+(1.f-xp_at)*xp_level[0]);
    if(mask&2u)ks_modwheel(engine,mw_base+(1.f-mw_base)*xp_level[1]);
    if(mask&12u)ks_bend(engine,xp_pitch+xp_level[3]-xp_level[2]);
}
static void xp_restore(void)
{
    for(unsigned i=0;i<8;i++) xp_level[i]=0.f;
    memset(xp_history,0,sizeof xp_history);
    for(unsigned i=0;i<8;i++)xp_reading[i]=0;
    mw_prev=mw_stage=mw_base=xp_mod;
    xp_tail=xp_interp=0;
    xp_controls(15u);
}
/* R69. SMK sensor range from pads 9 and 16. Preserve the full ADC
 * resolution until after modulation. MIDI channel pressure stays linear. */
static inline float xp_pressure(unsigned raw)
{
    if(raw<=64u)return 0.f;
    if(raw>=964u)return 1.f;
    float x=(float)(raw-64u)*(1.f/900.f);
    float x2=x*x;
    return .075f*x+.925f*x2*x2;
}
static float xp_smooth(unsigned i,float target)
{
    float *h=xp_history[i];
    for(unsigned j=11;j>0;j--)h[j]=h[j-1];
    h[0]=target;
    float y=(h[0]+h[11])+2.f*(h[1]+h[10])+3.f*(h[2]+h[9])+4.f*(h[3]+h[8])
            +5.f*(h[4]+h[5]+h[6]+h[7]);
    return y*(1.f/40.f);
}
static void xp_block(void)
{
    static const uint8_t id[4]={P_CUTOFF,P_RES,P_DRIVE,P_MX_FB};
    unsigned down=xp_down, active=down|xp_tail;
    xp_interp=0;
    /* Two cascaded one-poles at block rate. Snap to stop splitting the
     * render when settled. Pad 10 retains its own trajectory. */
    mw_prev=mw_base;
    float goal=xp_mod;
    if(mw_base!=goal || mw_stage!=goal){
        mw_stage+=.4f*(goal-mw_stage);
        mw_base+=.4f*(mw_stage-mw_base);
        float d=goal-mw_base;
        if(d<.0001f && d>-.0001f)mw_base=mw_stage=goal;
        /* A stationary wheel can flicker across one ADC step. Keep the
         * filtered value, but only subdivide larger motion. */
        float move=mw_base-mw_prev;
        if(move>.002f || move<-.002f)xp_interp=2u;
        if(!xp_interp)xp_controls(2u);
    }
    if(!active && !xp_interp)return;
    xp_prev[0]=xp_level[0];xp_prev[1]=xp_level[1];
    unsigned next=0;
    for(unsigned i=0;i<8;i++){
        unsigned bit=1u<<i;
        if(!(active&bit))continue;
        unsigned held=(down&bit) && fm1_in.pad_st[i+8]==0x80u;
        float aim=held ? xp_pressure(fm1_in.pad_raw[i+8]) : 0.f;
        float u=xp_smooth(i,aim);
        xp_reading[i]=(unsigned)(127.f*u+.5f);
        if(i<2 && u!=xp_level[i])xp_interp|=bit;
        xp_level[i]=u;
        if(u>0.f)next|=bit;
        if(i>=4){
            unsigned k=id[i-4];
            float base=audio.p[k];
            /* An existing feedback switch remains authoritative. Limit
             * the additional feedback to 20% of the remaining travel. */
            if(i==7)u*=.20f;
            ks_param(engine,k,base+(1.f-base)*u);
        }
    }
    xp_tail=next;
    xp_controls(active|xp_interp);
}

/* Only split the dry render when AT or MW is actually travelling.
 * Keep FX windows, clock edges and the outer scheduling quantum intact. */
static inline void xp_ramp(unsigned end,unsigned n)
{
    float t=(float)end/(float)n;
    if(xp_interp&1u){
        float x=end==n ? xp_level[0] : xp_prev[0]+(xp_level[0]-xp_prev[0])*t;
        ks_pressure(engine,xp_at+(1.f-xp_at)*x);
    }
    if(xp_interp&2u){
        float x=end==n ? xp_level[1] : xp_prev[1]+(xp_level[1]-xp_prev[1])*t;
        float v=end==n ? mw_base : mw_prev+(mw_base-mw_prev)*t;
        ks_modwheel(engine,v+(1.f-v)*x);
    }
}
static void xp_render(float *out,unsigned count,unsigned base,unsigned n)
{
    for(unsigned j=0;j<count;j+=16u){
        unsigned span=count-j<16u?count-j:16u;
        xp_ramp(base+j+span,n);
        ks_render(engine,out+j,0,(int)span);
    }
}
