/* SPDX-License-Identifier: GPL-3.0-only
 * Physical SMK data window. Program addresses are always A01..H16. */
#pragma once
#define AM_SHIFT 17u
#define AM_FIRST (0x30000u+AM_SHIFT*4096u)
#define AM_END 0x54000u
_Static_assert(36-AM_SHIFT>=18,"need spare pages");
