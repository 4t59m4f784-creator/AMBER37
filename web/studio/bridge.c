// SPDX-License-Identifier: GPL-3.0-only
// Amber 37 Web. Browser adapter for the frozen Beta 1 synth and effects.
#include "konsequent.h"
#include "presets.h"
#include "fx_board.h"
#include <stdint.h>
#ifdef __wasm__
#define PUB(n) __attribute__((export_name(#n)))
#else
#define PUB(n)
#endif
static ks_t *engine;
static float params[KS_NPARAM];
static uint8_t fx[KF_COUNT]={48,38,64,3,51,70,57,64,57,18,38};
static unsigned mask, bpm=120, bypass, half, started, volume=72;
static int gain;
static kf_echo_t echo=KF_ECHO_DEFAULT;
static ks_step_t steps[64];
static int32_t out[256], dry[64];
static float mono[64], stereo[256];
PUB(init) void init(void){
    if (!started){kf_init(); started=1;}
    engine=ks_reset(44100);
    ks_preset_values(0,params);params[P_QUALITY]=0;
    ks_load_preset(engine,params);
}
PUB(count) int count(void){return P_QUALITY;}
PUB(label) const char *label(int p){return KS_PARAMS[p].name;}
PUB(choice) const char *choice(int p,int i){return KS_PARAMS[p].choice[i];}
PUB(kind) int kind(int p){return KS_PARAMS[p].kind;}
PUB(limit) float limit(int p){return ks_param_max(p);}
PUB(initial) float initial(int p){return params[p];}
PUB(play) void play(int n,int v){if(v)ks_note_on(engine,n,v/127.f);else ks_note_off(engine,n);}
PUB(control) void control(int p,float v){
    if(p<P_QUALITY&&p>=0){params[p]=v;ks_param(engine,p,v);return;}
    if(p>=130&&p<130+KF_COUNT){fx[p-130]=(uint8_t)v;return;}
    switch(p){
    case 141:echo.analog=v;break; case 142:echo.free_time=v;break; case 143:echo.time=v;break;
    case 144:echo.rate=v;break; case 145:echo.depth=v;break; case 146:echo.shape=v;break;
    case 147:case 148:case 149:{unsigned bit=1u<<(p-147);mask=v?mask|bit:mask&~bit;break;}
    case 150:bpm=(unsigned)v;break;case 151:bypass=v;break;
    case 152:volume=v;break;case 153:ks_bend(engine,v);break;case 154:ks_modwheel(engine,v);break;
    case 155:ks_pressure(engine,v);break;case 157:ks_drift(engine,(unsigned)v);break;case 156:ks_sustain(engine,(int)v);break;
    }
}
PUB(step) void step(int i,int a,int b,int type,int vel,int link){
    if ((unsigned)i<64) steps[i]=(ks_step_t){a,b,type,vel,link};
}
PUB(sequence) void sequence(int n){ks_seq_set(engine,steps,n);}
PUB(mute) void mute(unsigned i){ ks_seq_edit(engine,i,60,1); }
PUB(position) int position(void){return ks_seq_pos(engine);}
PUB(load) void load(void){
    ks_sustain(engine,0);ks_load_preset(engine,params);
    kf_flush_start();while(!kf_flush_step()){}
    half=0;gain=0;
}
PUB(stop) void stop(void){
    ks_sustain(engine,0); ks_all_off(engine);ks_modwheel(engine,0);ks_pressure(engine,0);ks_bend(engine,0);
    kf_flush_start();while(!kf_flush_step()){}
    half=0;gain=0;
}
PUB(render) float *render(void){
    if(!half){
        ks_transport(engine,(float)bpm,0,0);
        kf_select_echo(echo);
        if(bypass)kf_bypass_block(fx,bpm);else kf_begin_block(fx,mask,bpm);
    }
    int timed=params[P_AR_ON]>.5f;
    for(unsigned base=0;base<128;){
        unsigned n=half && base>=64 && (!timed || bypass || !mask)?16:64;
        if(timed && ((base&63u)||!ks_clock_clear(engine,n)))n=16;
        ks_render(engine,mono,0,n);
        for(unsigned i=0;i<n;i++){
            float x=mono[i];
            if(!(x>=-8 && x<=8)){stop();x=0;}
            x*=16000.f;
            out[(base+i)*2]=out[(base+i)*2+1]=dry[i]=x<-25000?-25000:x>25000?25000:(int32_t)x;
        }
        if(timed)for(unsigned j=0;j<n;j+=16)kf_mix(out+2*(base+j),dry+j,16);
        else kf_mix(out+2*base,dry,n);
        base+=n;
    }
    int target=volume*volume*34u/100u;
    for(int i=0;i<128;i++){
        int d=target-gain;gain+=d>8?8:d< -8?-8:d;
        for(int c=0;c<2;c++){
            int x=(out[i*2+c]*gain)>>12;
            stereo[128*c+i]=(x< -29500?-29500:x>29500?29500:x)*(1.f/32768);
        }
    }
    half^=1;
    return stereo;
}
