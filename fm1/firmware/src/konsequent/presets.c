/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (KONSEQUENT 37) */
/* Amber R44: factory INIT only. User sounds remain in the A/B store. */
#include "presets.h"
#define E { -1, 0 }
static const ks_set_t S_INIT[] = { { P_KBTRACK, 0.24f }, { EA(E_VEL), 0.2875f }, E };

const ks_preset_t KS_PRESETS[] = { { "INIT", "INIT", S_INIT } };
const int KS_NPRESETS = (int)(sizeof KS_PRESETS / sizeof KS_PRESETS[0]);

void ks_preset_values(int i, float *out)
{
    for (int p = 0; p < KS_NPARAM; p++) out[p] = KS_PARAMS[p].def;
    if (i < 0 || i >= KS_NPRESETS) return;
    for (const ks_set_t *s = KS_PRESETS[i].set; s->p >= 0; s++) out[s->p] = s->v;
}
