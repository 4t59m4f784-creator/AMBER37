/* SPDX-License-Identifier: GPL-3.0-only
 * Never seed or erase flash. A saved version wins over each XIP fallback. */
static const union { unsigned char raw[AM_PROGRAM_BYTES]; program_t p; } f3_library[69] = {
#include "f3_collection.inc"
};
static const char *const f3_test_names[]={
    "INIT","ARP PP 170","ARP DARK 170","SEQ PP 190","SEQ DARK 190","3D SPACE FX"
};
static const char *f3_default_name(unsigned id){
    if(id<6)return f3_test_names[id];
    if(am_pilot(id))return mp_pilots[id-16].s.name;
    if(id>=32 && id<=100)return f3_library[id-32].p.sound.name;
    return 0;
}
static int f3_present(unsigned id){
    return id<PR_NONE && (pr_used(id) || f3_default_name(id));
}
static void f3_load_test(unsigned id){
    if(!id){factory_load(0);return;}
    unsigned seq=(id==3 || id==4);
    unsigned base=id==5?3:seq?4:0;
    panel=mp_pilots[base].s;
    staged_song=mp_pilots[base].seq;
    mp_wheel=mp_pilots[base].wheel;
    if(id!=5){
        /* Approximate H16 workload from Perf75, not a dump of user flash.
           Keep the six-step song for the sequencer variants. */
        ks_preset_values(0,panel.p);
        panel.p[P_AR_PATTERN]=seq?AP_SEQ:AP_UP;
        panel.p[P_AR_ON]=panel.p[P_AR_SYNC]=1;
        panel.p[P_AR_DIV]=DV_16; panel.p[P_AR_RANGE]=seq?2:4;
        panel.p[P_AR_GATE]=panel.p[P_AR_SWING]=.5f;
        panel.p[P_ON_O1]=panel.p[P_ON_O2]=panel.p[P_ON_SUB]=1;
        panel.p[P_O1_WAVE]=.304875f;panel.p[P_O2_WAVE]=.369924f;
        panel.p[P_MX_O1]=.614176f;panel.p[P_MX_O2]=.598428f;panel.p[P_MX_SUB]=.858274f;
        panel.p[P_EGAMT]=.6f;panel.p[EF(E_A)]=0;panel.p[EF(E_D)]=.45f;
        panel.p[EF(E_S)]=.6f;panel.p[EF(E_R)]=.349996f;panel.p[EF(E_VEL)]=.5f;panel.p[EF(E_KB)]=0;
        panel.p[EF(E_MULTI)]=panel.p[EA(E_MULTI)]=1;
        panel.p[P_CUTOFF]=.402441f;panel.p[P_RES]=.914641f;panel.p[P_KBTRACK]=.239994f;panel.p[P_DRIVE]=.36585f;
        panel.p[M1(M_FILTER)]=panel.p[M1(M_AMT)]=panel.p[M2(M_AMT)]=.5f;
        mp_wheel=0; bpm=seq?190:170;
    } else bpm=120;
    panel.p[P_AR_LATCH]=0;
    panel.mask=7;
    panel.echo=KF_ECHO_DEFAULT;
    panel.echo.analog=id==2 || id==4 || id==5;
    panel.echo.depth=54;panel.echo.rate=48;
    panel.fx[KF_REV_MIX]=42;
    copy_name(panel.name,f3_test_names[id]);
    mp_finish();
}
