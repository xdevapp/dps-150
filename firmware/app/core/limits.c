/* Port of opendps150 v0.2.1 (MIT OR Apache-2.0) to C, with additions: see THIRD_PARTY.md. */
#include "limits.h"

const num_format_t limit_format[LIM_COUNT] = {
    [LIM_OVP] = { 2, 2, 3000 }, [LIM_OCP] = { 1, 3, 5100 }, [LIM_OPP] = { 3, 2, 15000 },
    [LIM_OTP] = { 2, 0, 99 },   [LIM_LVP] = { 2, 2, 3000 },
};
static const uint32_t pow10_tab[6] = { 1, 10, 100, 1000, 10000, 100000 };

static float *field(limit_item_t it, limits_t *l)
{
    switch (it) {
    case LIM_OVP: return &l->ovp_v;
    case LIM_OCP: return &l->ocp_a;
    case LIM_OPP: return &l->opp_w;
    case LIM_OTP: return &l->otp_c;
    default: return &l->lvp_v;
    }
}

static float scale(limit_item_t it) { return (float)pow10_tab[limit_format[it].frac_digits]; }

float limit_get(limit_item_t it, const limits_t *l) { return *field(it, (limits_t *)l); }

void limit_set(limit_item_t it, limits_t *l, float v)
{
    float max = (float)limit_format[it].max / scale(it);
    if (v != v) return;             /* reject NaN: a NaN limit would never trip */
    *field(it, l) = v < 0.0f ? 0.0f : v > max ? max : v;
}

uint32_t limit_units(limit_item_t it, const limits_t *l)
{
    float v = limit_get(it, l) * scale(it);
    uint32_t max = limit_format[it].max;
    if (!(v > 0.0f)) return 0;
    if (v >= (float)max) return max;
    return (uint32_t)(v + 0.5f);
}

void limit_set_units(limit_item_t it, limits_t *l, uint32_t u)
{
    if (u > limit_format[it].max) u = limit_format[it].max;
    limit_set(it, l, (float)u / scale(it));
}

int limit_digits(limit_item_t it) { return limit_format[it].int_digits + limit_format[it].frac_digits; }

void limit_step(limit_item_t it, limits_t *l, int digit, int32_t steps)
{
    int n = limit_digits(it);
    if (digit < 0) digit = 0;
    if (digit > n - 1) digit = n - 1;
    int64_t u = (int64_t)limit_units(it, l) + (int64_t)steps * pow10_tab[n - 1 - digit];
    if (u < 0) u = 0;
    if (u > limit_format[it].max) u = limit_format[it].max;
    limit_set_units(it, l, (uint32_t)u);
}

int limit_text(limit_item_t it, const limits_t *l, char out[8], uint8_t pos[6])
{
    int n = limit_digits(it), k = 0;
    uint32_t u = limit_units(it, l);
    for (int d = 0; d < n; d++) {
        if (d == limit_format[it].int_digits) out[k++] = '.';
        pos[d] = (uint8_t)k;
        out[k++] = (char)('0' + u / pow10_tab[n - 1 - d] % 10);
    }
    return k;
}
