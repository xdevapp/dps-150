#include "range.h"

range_t range_next(range_t r, float a)
{
    static const float widen[2] = { 0.0006f, 0.06f }, narrow[2] = { 0.0004f, 0.04f };
    if (!(a < (r == RANGE_A ? 1.0e9f : widen[r]))) return RANGE_A;
    if (r != RANGE_UA && a < narrow[r - 1]) return (range_t)(r - 1);
    return r;
}

uint32_t ocp_ref_steps(float ocp)
{
    if (!(ocp < 5.0995f)) return OCP_REF_PERIOD;        /* 5.1 A and above: no hardware threshold */
    return (uint32_t)(((ocp > 0.0f ? ocp : 0.0f) + 0.5f) * 0.0054545f * (float)OCP_REF_PERIOD);
}
