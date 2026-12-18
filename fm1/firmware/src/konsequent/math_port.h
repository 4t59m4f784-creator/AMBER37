/* SPDX-License-Identifier: MPL-2.0 */
/* Range-reduced float32 routines for the positive, finite domains of the DSP. */
#pragma once
#include <stdint.h>

static inline float ks_exp2(float x)
{
    int whole = (int)x;
    if ((float)whole > x) whole--;
    if (whole < -126) return 0.0f;
    if (whole > 126) whole = 126;
    float t = x - (float)whole;
    union { uint32_t u; float f; } scale = { .u = (uint32_t)(whole + 127) << 23 };
    return scale.f * (1.0f + t * (0.69314718056f + t * (0.24022650696f +
           t * (0.05550410866f + t * (0.00961812911f + t * (0.00133335581f +
           t * (0.00015403530f + t * (0.00001525273f + t * 0.00000132155f))))))));
}

/* log2(m) via the atanh series after reducing m to [sqrt(.5), sqrt(2)]. */
static inline float ks_pow(float x, float p)
{
    if (!(x > 0.0f)) return 0.0f;
    union { uint32_t u; float f; } v = { .f = x };
    int e = (int)((v.u >> 23) & 255u) - 127;
    if (e == -127) return 0.0f;
    v.u = (v.u & 0x007FFFFFu) | 0x3F800000u;
    if (v.f > 1.41421356237f) { v.f *= 0.5f; e++; }
    float a = (v.f - 1.0f) / (v.f + 1.0f);
    float a2 = a * a;
    float log2_x = (float)e + (2.88539008178f*a) *
                   (1.0f + a2*(0.33333333333f + a2*(0.2f + a2*(0.142857142857f + a2*0.11111111111f))));
    return ks_exp2(p * log2_x);
}
