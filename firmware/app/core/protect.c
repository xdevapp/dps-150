/* Port of opendps150 v0.2.1 (MIT OR Apache-2.0) to C, with additions: see THIRD_PARTY.md. */
#include "protect.h"

fault_t protect_check(const measurements_t *m, bool temp_ok, float temp_c, const limits_t *l)
{
    if (m->has_out) {
        if (m->v_out > l->ovp_v) return FAULT_OVP;
        if (m->i_out > l->ocp_a) return FAULT_OCP;
        if (meas_power(m) > l->opp_w) return FAULT_OPP;
    }
    if (!temp_ok || !(temp_c <= l->otp_c)) return FAULT_OTP;
    if (m->v_in < l->lvp_v) return FAULT_LVP;
    return FAULT_NONE;
}

/* ln(x) = 2 atanh((x-1)/(x+1)) after scaling x into [0.5, 2); no libm. Only for finite x > 0. */
static float ln_f(float x)
{
    int k = 0;
    while (x >= 2.0f) { x *= 0.5f; k++; }
    while (x < 0.5f) { x *= 2.0f; k--; }
    float y = (x - 1.0f) / (x + 1.0f), y2 = y * y, term = y, sum = 0.0f, n = 1.0f;
    for (int i = 0; i < 12; i++) {
        sum += term / n;
        term *= y2;
        n += 2.0f;
    }
    return 2.0f * sum + (float)k * 0.693147180559945309f;
}

bool ntc_celsius(float pin_v, float *temp_c)
{
    const float vref = 3.3f;
    if (!(pin_v >= 0.01f && pin_v < vref - 0.01f)) return false;
    float r = 10000.0f * pin_v / (vref - pin_v);
    float inv_t = ln_f(r / 10000.0f) / 3950.0f + 1.0f / 298.15f;
    float t = 1.0f / inv_t - 273.15f;
    if (!(t >= -40.0f && t < 150.0f)) return false;
    *temp_c = t;
    return true;
}
