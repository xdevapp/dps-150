/* Port of opendps150 v0.2.1 (MIT OR Apache-2.0) to C, with additions: see THIRD_PARTY.md. */
#include "calib.h"

static float apply(const linear_t *l, float x) { return x * l->k + l->d; }

static const linear_t *select_seg(const segmented_t *s, float r)
{
    if (r < s->t1) return &s->seg[0];
    if (r < s->t2) return &s->seg[1];
    return &s->seg[2];
}

static uint16_t to_pwm(float v)
{
    if (!(v > 0.0f)) return 0;                      /* also catches NaN */
    if (v >= (float)SET_PWM_MAX) return SET_PWM_MAX;
    return (uint16_t)(v + 0.5f);
}

static uint32_t to_pwm_q8(float v)
{
    const uint32_t max = SET_PWM_MAX << 8;
    if (!(v > 0.0f)) return 0;
    if (v * 256.0f >= (float)max) return max;
    return (uint32_t)(v * 256.0f + 0.5f);
}

int vin_level(float vin)
{
    static const float level[VIN_LEVEL_COUNT] = { PD_LEVELS };
    for (int i = 0; i < VIN_LEVEL_COUNT; i++) {
        float d = vin - level[i];
        if (d < 1.5f && d > -1.5f) return i;
    }
    return -1;
}

float cal_input_voltage(float pin_v) { return pin_v * VIN_DIVIDER; }

float cal_output_voltage(const calibration_t *c, float pin_v, float v_setpoint)
{
    return apply(select_seg(&c->v_meas, v_setpoint), pin_v);
}

float cal_output_current(const calibration_t *c, float pin_v)
{
    float a = apply(&c->i_meas.seg[pin_v < I_MEAS_PIN_THRESHOLD ? 0 : 1], pin_v);
    return a > 0.0f ? a : 0.0f;
}

uint16_t cal_vset_pwm(const calibration_t *c, float v) { return to_pwm(apply(select_seg(&c->v_set, v), v)); }
uint16_t cal_iset_pwm(const calibration_t *c, float a) { return to_pwm(apply(select_seg(&c->i_set, a), a)); }
uint32_t cal_vset_pwm_q8(const calibration_t *c, float v) { return to_pwm_q8(apply(select_seg(&c->v_set, v), v)); }
uint32_t cal_iset_pwm_q8(const calibration_t *c, float a) { return to_pwm_q8(apply(select_seg(&c->i_set, a), a)); }

calibration_t cal_with_volt(const calibration_t *c, const volt_cal_t *v)
{
    calibration_t r = *c;
    for (int i = 0; i < 3; i++) {
        r.v_set.seg[i] = v->v_set[i];
        r.v_meas.seg[i] = v->v_meas[i];
    }
    return r;
}
