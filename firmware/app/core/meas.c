/* Port of opendps150 v0.2.1 (MIT OR Apache-2.0) to C, with additions: see THIRD_PARTY.md. */
#include "meas.h"

#if HAS_RANGES
static float low_range(const linear_t *l, float pin_v) { float a = pin_v * l->k + l->d; return a > 0.0f ? a : 0.0f; }
#endif

measurements_t meas_convert(const float pin[PIN_COUNT], const calibration_t *cal, float v_setpoint)
{
    measurements_t m = { .v_in = cal_input_voltage(pin[PIN_VIN]), .temp_pin = pin[PIN_TEMP], .status_pin = pin[PIN_STATUS] };
    if (cal) {
        float v = cal_output_voltage(cal, pin[PIN_VOUT], v_setpoint);
        m.has_out = true;
        m.v_out = v > 0.0f ? v : 0.0f;
#if HAS_RANGES
        m.i_out = 0.0f;
        if (pin[PIN_W_A] > 0.0f) m.i_out += pin[PIN_W_A] * cal_output_current(cal, pin[PIN_IOUT]);
        if (pin[PIN_W_MA] > 0.0f) m.i_out += pin[PIN_W_MA] * low_range(&cal->i_ma, pin[PIN_MA]);
        if (pin[PIN_W_UA] > 0.0f) m.i_out += pin[PIN_W_UA] * low_range(&cal->i_ua, pin[PIN_UA]);
#else
        m.i_out = cal_output_current(cal, pin[PIN_IOUT]);
#endif
    }
    return m;
}

float smooth_update(smooth_t *s, float x, float alpha, float jump)
{
    float d = x - s->y;
    s->y = s->valid && d <= jump && d >= -jump ? s->y + alpha * d : x;
    s->valid = true;
    return s->y;
}
