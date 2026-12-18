/* SPDX-License-Identifier: MPL-2.0 */
#include "konsequent.h"

float ks_param_max(int p)
{
    if (p < 0 || p >= KS_NPARAM) return 1.0f;
    return KS_PARAMS[p].kind == PK_CHOICE ? KS_PARAMS[p].count - 1.0f : 1.0f;
}
