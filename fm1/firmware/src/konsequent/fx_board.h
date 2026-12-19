/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

enum { KF_CHO_RATE, KF_CHO_DEPTH, KF_CHO_MIX, KF_DLY_TIME, KF_DLY_FB, KF_DLY_TONE, KF_DLY_MIX,
       KF_REV_SIZE, KF_REV_DAMP, KF_REV_PRE, KF_REV_MIX, KF_COUNT };
enum { KF_CHORUS = 1, KF_DELAY = 2, KF_REVERB = 4 };
typedef struct {uint8_t analog,free_time,time,rate,depth,shape;} kf_echo_t;
#define KF_ECHO_DEFAULT ((kf_echo_t){0,0,64,36,28,0})
static inline unsigned kf_echo_ms(unsigned v){return 20u+(v*v*1180u+8064u)/16129u;}
static inline unsigned kf_delay_ms(kf_echo_t a){
    unsigned v=a.time;
    return a.analog?kf_echo_ms(v):20u+(v*v*720u+8064u)/16129u;
}
/* Foreground only. Preserve the effective time when changing topology. */
static inline unsigned kf_nearest_time(kf_echo_t a,unsigned ms){
    unsigned best=0,diff=~0u;
    for(unsigned i=0;i<128;i++){
        a.time=i;
        unsigned x=kf_delay_ms(a),d=x>ms?x-ms:ms-x;
        if(d<diff){diff=d;best=i;}
    }
    return best;
}
static inline unsigned kf_echo_hz100(unsigned v){return 5u+(v*v*795u+8064u)/16129u;}
void kf_select_echo(kf_echo_t cfg);
extern const uint8_t kf_max[KF_COUNT];
void kf_init(void);
void kf_begin_block(const uint8_t *values, unsigned mask, unsigned bpm);
void kf_bypass_block(const uint8_t *values, unsigned bpm);
/* Must reflect the actual delay owner, including the old type's fade. */
int kf_analog_windows(void);
void kf_mix(int32_t *out, const int32_t *dry, unsigned frames);

void kf_flush_start(void);
int kf_flush_step(void);

int kf_recall_step(void);
