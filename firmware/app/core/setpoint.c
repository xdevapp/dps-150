/* Port of opendps150 v0.2.1 (MIT OR Apache-2.0) to C, with additions: see THIRD_PARTY.md. */
#include "setpoint.h"

static const uint16_t weight[2][4] = { { 10000, 1000, 100, 10 }, { 1000, 100, 10, 1 } };

static int64_t clamp64(int64_t x, int64_t lo, int64_t hi) { return x < lo ? lo : x > hi ? hi : x; }

static uint32_t milli(float x, uint32_t max)
{
    float m = x * 1000.0f;
    if (!(m > 0.0f)) return 0;                      /* also catches NaN */
    if (m >= (float)max) return max;
    return (uint32_t)(m + 0.5f);
}

setpoints_t setpoints_from_float(float v, float i) { return (setpoints_t){ milli(v, V_MAX_MV), milli(i, I_MAX_MA) }; }

setpoints_t setpoints_clamped(setpoints_t s)
{
    if (s.v_mv > V_MAX_MV) s.v_mv = V_MAX_MV;
    if (s.i_ma > I_MAX_MA) s.i_ma = I_MAX_MA;
    return s;
}

void editor_switch_field(editor_t *e) { e->field = e->field == FIELD_VOLTAGE ? FIELD_CURRENT : FIELD_VOLTAGE; }

void editor_rotate(editor_t *e)
{
    if (e->preset_mode) {
        e->preset_mode = false;
        e->field = FIELD_VOLTAGE;
    } else if (e->field == FIELD_CURRENT) {
        e->preset_mode = true;
    } else {
        e->field = FIELD_CURRENT;
    }
}

bool editor_selected(const editor_t *e, field_t f) { return !e->preset_mode && e->field == f; }

bool editor_step_preset(editor_t *e, int32_t detents)
{
    uint8_t n = (uint8_t)clamp64((int64_t)e->preset + detents, 0, N_PRESETS - 1);
    bool changed = n != e->preset;
    e->preset = n;
    return changed;
}

void editor_left(editor_t *e) { if (e->digit > 0) e->digit--; }
void editor_right(editor_t *e) { if (e->digit < 3) e->digit++; }

bool editor_step(const editor_t *e, setpoints_t *s, int32_t detents)
{
    if (e->preset_mode) return false;
    bool volt = e->field == FIELD_VOLTAGE;
    uint32_t *val = volt ? &s->v_mv : &s->i_ma;
    uint32_t n = (uint32_t)clamp64((int64_t)*val + (int64_t)detents * weight[!volt][e->digit], 0, volt ? V_MAX_MV : I_MAX_MA);
    bool changed = n != *val;
    *val = n;
    return changed;
}

void field_text(setpoints_t s, field_t f, char out[5], uint8_t pos[4])
{
    bool volt = f == FIELD_VOLTAGE;
    uint32_t x = volt ? s.v_mv / 10 : s.i_ma, div = 1000;
    int k = 0;
    for (int d = 0; d < 4; d++, div /= 10) {
        if (d == (volt ? 2 : 1)) out[k++] = '.';
        pos[d] = (uint8_t)k;
        out[k++] = (char)('0' + x / div % 10);
    }
}
