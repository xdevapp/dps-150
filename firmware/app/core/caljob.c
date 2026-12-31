#include "caljob.h"
#include "config.h"
#include <string.h>

const cal_format_t cal_format[4] = {
    { 2, 3, "V", 1e3f, 0.05f }, { 1, 4, "A", 1e4f, 0.02f }, { 2, 3, "mA", 1e6f, 0.5e-3f }, { 3, 2, "\xC2\xB5" "A", 1e8f, 20e-6f } };

#define SETTLE 10                       /* measurements of 0.1 s each: settling time */
#define AVERAGE 10
#define HEADROOM 1.5f                   /* the output must stay this far below the input */

bool caljob_start(caljob_t *j, cal_kind_t kind, float vin, float ovp, float ocp)
{
    static const uint16_t volt[3][2] = { { 300, 4500 }, { 5000, 13500 }, { 15000, 26000 } };
    /* two points for each segment of the setpoint (split at 2 A and 3 A) and of the reading (split at 0.80 A on DPS-150, 1.17 A on DPS-150P) */
    static const uint16_t amp[CALJ_POINTS] = { 100, 700, 1200, 1900, 2100, 2900, 3100, 4800 };
    float top = vin - HEADROOM < ovp * 0.95f ? vin - HEADROOM : ovp * 0.95f;
    memset(j, 0, sizeof *j);
    if (!(vin > 0.0f && ovp > 0.0f && ocp > 0.0f)) return false;        /* also catches NaN */
    j->kind = (uint8_t)kind;
    switch (kind) {
    case CALJ_VOLT:                     /* upwards only: without a load the output falls slowly */
        for (int s = 0; s < 3; s++) {
            float hi = (float)volt[s][1] / 1000.0f < top ? (float)volt[s][1] / 1000.0f : top;
            if (!(hi - (float)volt[s][0] / 1000.0f >= 1.0f)) break;
            j->plan[j->count++] = (setpoints_t){ volt[s][0], 100 };
            j->plan[j->count++] = (setpoints_t){ (uint32_t)(hi * 100.0f) * 10u, 100 };
        }
        break;
    case CALJ_AMP:                      /* the ammeter shorts the output: constant-current mode */
        for (int i = 0; i < CALJ_POINTS; i++) if ((float)amp[i] / 1000.0f < ocp * 0.97f) j->plan[j->count++] = (setpoints_t){ 3000, amp[i] };
        break;
    case CALJ_MA: j->plan[0] = (setpoints_t){ 3000, 5 }; j->plan[1] = (setpoints_t){ 3000, 35 }; j->count = 2; break;
    default: j->plan[0] = (setpoints_t){ 500, 10 }; j->plan[1] = (setpoints_t){ 3500, 10 }; j->count = 2; break;       /* 10 kΩ: 50 µA and 350 µA; from 400 µA the mA range takes over and never hands back */
    }
    if (j->count < 2) return false;
    j->state = CALJ_SETTLE;
    return true;
}

static int channel(const caljob_t *j)
{
#if HAS_RANGES
    if (j->kind == CALJ_MA) return PIN_MA;
    if (j->kind == CALJ_UA) return PIN_UA;
#endif
    return j->kind == CALJ_VOLT ? PIN_VOUT : PIN_IOUT;
}
static bool valid(const caljob_t *j, const float pin[PIN_COUNT], bool cc)
{
    if (cc != (j->kind == CALJ_AMP || j->kind == CALJ_MA)) return false;
#if HAS_RANGES
    if (j->kind == CALJ_AMP) return pin[PIN_W_A] > 0.999f;
    if (j->kind == CALJ_MA) return pin[PIN_W_MA] > 0.999f;
    if (j->kind == CALJ_UA) return pin[PIN_W_UA] > 0.999f;
#else
    (void)pin;
#endif
    return true;
}
static float shown(const caljob_t *j, float x, const calibration_t *c)
{
#if HAS_RANGES
    if (j->kind == CALJ_MA) return x * c->i_ma.k + c->i_ma.d;
    if (j->kind == CALJ_UA) return x * c->i_ua.k + c->i_ua.d;
#endif
    return j->kind == CALJ_VOLT ? cal_output_voltage(c, x, setpoint_volts(j->plan[j->step])) : cal_output_current(c, x);
}

void caljob_feed(caljob_t *j, const float pin[PIN_COUNT], bool cc, const calibration_t *cal)
{
    if (!caljob_active(j)) return;
    if (!valid(j, pin, cc)) { j->state = CALJ_SETTLE; j->n = 0; return; }
    float x = pin[channel(j)];
    if (j->state == CALJ_ENTRY) { j->avg += 0.1f * (x - j->avg); return; }     /* during entry: running average */
    if (++j->n <= SETTLE) { j->avg = 0.0f; return; }
    j->avg += x / (float)AVERAGE;
    if (j->n < SETTLE + AVERAGE) return;
    float v = shown(j, j->avg, cal) * cal_format[j->kind].scale;
    j->entry = j->entry0 = v > 0.0f ? (int32_t)(v + 0.5f) : 0;
    j->state = CALJ_ENTRY;
}

void caljob_turn(caljob_t *j, int digit, int32_t n)
{
    const cal_format_t *f = &cal_format[j->kind];
    if (j->state != CALJ_ENTRY) return;
    int32_t w = 1, room = j->entry0 / 20 + (int32_t)(f->near * f->scale);
    for (int i = f->ints + f->frac - 1; i > digit; i--) w *= 10;
    int64_t v = (int64_t)j->entry + (int64_t)n * w, lo = j->entry0 > room ? j->entry0 - room : 0, hi = j->entry0 + room;
    if (hi > 99999) hi = 99999;
    j->entry = (int32_t)(v < lo ? lo : v > hi ? hi : v);
}

/* y = k * x + d over the points with seg[i] == s */
static bool fit(const float *x, const float *y, const uint8_t *seg, int s, int count, linear_t *out)
{
    double mx = 0, my = 0, sxx = 0, sxy = 0;
    int n = 0;
    for (int i = 0; i < count; i++) if (seg[i] == s) { mx += (double)x[i]; my += (double)y[i]; n++; }
    if (n < 2) return false;
    mx /= n; my /= n;
    for (int i = 0; i < count; i++) if (seg[i] == s) { double dx = (double)x[i] - mx; sxx += dx * dx; sxy += dx * ((double)y[i] - my); }
    if (sxx < 1e-9) return false;
    *out = (linear_t){ (float)(sxy / sxx), (float)(my - sxy / sxx * mx) };
    return true;
}
static bool like(linear_t a, linear_t was) { return a.k > was.k * 0.93f && a.k < was.k * 1.07f; }

static bool solve(caljob_t *j, const calibration_t *c)
{
    uint8_t seg_set[CALJ_POINTS], seg_meas[CALJ_POINTS];
    bool volt = j->kind == CALJ_VOLT, any = false;
    const segmented_t *s = volt ? &c->v_set : &c->i_set, *m = volt ? &c->v_meas : &c->i_meas;
#if HAS_RANGES
    if (j->kind >= CALJ_MA) {
        memset(seg_meas, 0, sizeof seg_meas);
        j->has_meas[0] = fit(j->pin, j->ref, seg_meas, 0, j->count, &j->meas[0]);
        return j->has_meas[0] && low_range_ok(&j->meas[0], j->kind == CALJ_MA) && like(j->meas[0], j->kind == CALJ_MA ? c->i_ma : c->i_ua);    /* a line outside these bounds is dropped when the settings are loaded */
    }
#endif
    for (int i = 0; i < j->count; i++) {
        float set = volt ? setpoint_volts(j->plan[i]) : setpoint_amps(j->plan[i]);
        seg_set[i] = set < s->t1 ? 0 : set < s->t2 ? 1 : 2;
        seg_meas[i] = volt ? (set < m->t1 ? 0 : set < m->t2 ? 1 : 2) : j->pin[i] >= I_MEAS_PIN_THRESHOLD;
    }
    for (int k = 0; k < 3; k++) {
        j->has_set[k] = fit(j->ref, j->pwm, seg_set, k, j->count, &j->set[k]);
        j->has_meas[k] = fit(j->pin, j->ref, seg_meas, k, j->count, &j->meas[k]);
        if ((j->has_set[k] && !like(j->set[k], s->seg[k])) || (j->has_meas[k] && !like(j->meas[k], m->seg[k]))) return false;
        any = any || j->has_set[k];
    }
    return any;
}

void caljob_next(caljob_t *j, const calibration_t *cal)
{
    if (j->state != CALJ_ENTRY) return;
    int i = j->step;
    const segmented_t *s = j->kind == CALJ_VOLT ? &cal->v_set : &cal->i_set;
    float set = j->kind == CALJ_VOLT ? setpoint_volts(j->plan[i]) : setpoint_amps(j->plan[i]);
    const linear_t *l = &s->seg[set < s->t1 ? 0 : set < s->t2 ? 1 : 2];
    j->ref[i] = (float)j->entry / cal_format[j->kind].scale;
    j->pin[i] = j->avg;
    j->pwm[i] = set * l->k + l->d;
    float e = shown(j, j->avg, cal) - j->ref[i];
    if (e < 0.0f) e = -e;
    if (e > j->worst) j->worst = e;
    if (++j->step < j->count) { j->state = CALJ_SETTLE; j->n = 0; return; }
    j->state = solve(j, cal) ? CALJ_RESULT : CALJ_REJECTED;
}
