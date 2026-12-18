/* SPDX-License-Identifier: GPL-3.0-only
 * R65: retained across a warm reset if the board retains RAM. Read-only
 * diagnostic view. No flash, no pointer supplied by the host, no reset command.
 * Record only CPU0 progress, keeping the CPU1 job independent of tracing. */
#pragma once
#define AMBER_TRACE_MAGIC 0x41363554u
typedef struct {
    unsigned magic,base,phase,ms,sent,checked,faults,job;
} amber_trace_t;
volatile amber_trace_t amber_trace __attribute__((section(".noinit.amber")));
static unsigned amber_rst_src;
static unsigned amber_crashes(void)
{
    return fm1_crash.magic==FM1_CRASH_MAGIC?fm1_crash.count:0;
}
static void amber_begin_trace(void)
{
    amber_trace.magic=0;
    amber_trace.base=amber_crashes();
    amber_trace.phase=1;
    amber_trace.ms=amber_trace.sent=amber_trace.checked=amber_trace.faults=amber_trace.job=0;
    fm1_mc_sync();
    amber_trace.magic=AMBER_TRACE_MAGIC;
}
static inline void amber_mark(unsigned phase,unsigned sent,unsigned checked)
{
    amber_trace.ms=fm1_ms;
    amber_trace.sent=sent;
    amber_trace.checked=checked;
    amber_trace.faults=fm1_core1_fault.count;
    amber_trace.job=fm1_mc_box.job;
    amber_trace.phase=phase;
}
static void amber_report(unsigned *v)
{
    unsigned valid=fm1_crash.magic==FM1_CRASH_MAGIC;
    unsigned recent=amber_trace.magic==AMBER_TRACE_MAGIC;
    v[0]=fm1_ms;v[1]=fm1_boot.p3_rst;v[2]=amber_rst_src;v[3]=valid;
    for(unsigned i=4;i<26;i++)v[i]=0;
    if(valid){
        v[4]=fm1_crash.count;v[5]=fm1_crash.vec;v[6]=fm1_crash.pc;v[7]=fm1_crash.rets;
        v[8]=fm1_crash.emu;v[9]=fm1_crash.dbg;v[10]=fm1_crash.sp;v[11]=fm1_crash.psr;
        v[12]=fm1_crash.icfg;v[13]=fm1_crash.uptime_ms;
        for(unsigned i=0;i<4;i++)v[14+i]=fm1_crash.etm[i];
    }
    if(recent){
        v[18]=1;v[19]=amber_trace.base;v[20]=amber_trace.phase;v[21]=amber_trace.ms;
        v[22]=amber_trace.sent;v[23]=amber_trace.checked;v[24]=amber_trace.faults;
        v[25]=amber_trace.job;
    }
}
