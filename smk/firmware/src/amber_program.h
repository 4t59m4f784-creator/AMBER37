/* SPDX-License-Identifier: GPL-3.0-only
 * Canonical v1 program format, common to both targets and the SMK loader. */
#pragma once
enum { PR_NONE=128, AM_GROUPS=16, AM_PROGRAM_BYTES=452, AM_PAGE_BYTES=3628,
       AM_MAGIC=0x31375041u, AM_MOVED=0xd0, AM_REPLACED=0xd8 };
/* The page's reserved byte identifies the local offset of the migrated patch.
 * It is outside the sound and sequence. Never assume an occupied H16 is it. */
static inline unsigned am_moved(unsigned group,unsigned mask,unsigned tag){
    unsigned i=tag&7u;
    return group<AM_GROUPS && (tag&0xf8u)==AM_MOVED && (mask&(1u<<i))
        ? group*8u+i : PR_NONE;
}
static inline int am_pilot(unsigned id){return id>=16u && id<21u;}
