/* SPDX-License-Identifier: GPL-3.0-only
 * CPU1 keeps 'done' privately. CPU0 may not publish again before completion.
 * Never dispatch from an inconsistent read, and never replay a rejected job.
 * The fault record is CPU1-owned BSS, valid only until the next boot. */
#pragma once
#include <stdint.h>
#define FM1_MC_GUARD 1
typedef struct { uint32_t job,fn,arg,check; } fm1_view_t;
typedef struct {
    uint32_t reason,expected;
    fm1_view_t first,second;
} fm1_reject_t;
static volatile fm1_reject_t fm1_reject __attribute__((aligned(64)));
#define MC_INLINE static inline __attribute__((always_inline))
MC_INLINE unsigned fm1_validate(uint32_t expected, fm1_view_t a, fm1_view_t b)
{
    if (a.job != expected) return 1;
    if (!a.fn) return 2;
    if (a.check != FM1_C1_CHECK(a.fn,a.arg,a.job)) return 3;
    if (a.job!=b.job || a.fn!=b.fn || a.arg!=b.arg || a.check!=b.check) return 4;
    return 0;
}
MC_INLINE unsigned fm1_verify_pair(uint32_t expected, fm1_view_t a, fm1_view_t b)
{
    unsigned reason=fm1_validate(expected,a,b);
    if (!reason) return 1;
    fm1_reject.expected=expected;
    fm1_reject.first.job=a.job;fm1_reject.first.fn=a.fn;
    fm1_reject.first.arg=a.arg;fm1_reject.first.check=a.check;
    fm1_reject.second.job=b.job;fm1_reject.second.fn=b.fn;
    fm1_reject.second.arg=b.arg;fm1_reject.second.check=b.check;
    FM1_C1_SYNC();
    fm1_reject.reason=reason;
    FM1_C1_SYNC();
    return 0;
}
#undef MC_INLINE
