/* Port of opendps150 v0.2.1 (MIT OR Apache-2.0) to C, with additions: see THIRD_PARTY.md. */
#include "stock.h"
#include <string.h>

static linear_t lin(const float *v, int i) { return (linear_t){ v[i], v[i + 1] }; }

static segmented_t seg3(const float *v, int i, float t1, float t2)
{
    return (segmented_t){ { lin(v, i), lin(v, i + 2), lin(v, i + 4) }, t1, t2 };
}

static bool in(float x, float lo, float hi) { return x >= lo && x <= hi; }

#if HAS_RANGES
/* DPS-150P: calibration at the start (u16 mark of the low ranges, u16 mark of the main calibration, floats), settings at 0x800 (u16, floats). */
#define N_CAL 38
#define N_SET 19
#define SET_AT 0x800u

int stock_parse(const uint8_t *page, size_t len, stock_settings_t *s)
{
    float v[N_CAL], u[N_SET];
    if (len < SET_AT + 2 + sizeof u) return STOCK_TOO_SHORT;
    if (page[2] != 1 || page[3]) return 0;              /* main calibration is not marked valid */
    memcpy(v, page + 4, sizeof v);
    if (page[0] != 1 || page[1]) { v[34] = 0.0001982128f; v[36] = 0.01961213f; v[35] = v[37] = 0.0f; }     /* defaults, same as the factory firmware */
    for (int i = 0; i < N_CAL; i++)
        if (i != 32 && i != 33 && !in(v[i], -1.0e5f, 1.0e5f)) return i;     /* 32, 33 are unused: they hold NaN */
    s->cal.i_meas_single = lin(v, 0);
    s->cal.v_meas_single = lin(v, 2);
    s->cal.i_set_single = lin(v, 4);
    s->cal.v_set_single = lin(v, 6);
    s->cal.v_meas = seg3(v, 8, 5.0f, 15.0f);
    s->cal.v_set = seg3(v, 14, 5.0f, 15.0f);
    s->cal.i_meas = seg3(v, 20, 2.0f, 3.0f);
    s->cal.i_set = seg3(v, 26, 2.0f, 3.0f);
    s->cal.i_ua = lin(v, 34);
    s->cal.i_ma = lin(v, 36);
    if (!in(v[8], 5.0f, 20.0f)) return 8;
    if (!in(v[14], 300.0f, 900.0f)) return 14;
    if (!in(v[20], 1.0f, 3.0f)) return 20;
    if (!in(v[26], 2000.0f, 5000.0f)) return 26;
    if (!in(v[34], 1.0e-4f, 4.0e-4f)) return 34;
    if (!in(v[36], 0.01f, 0.04f)) return 36;

    /* Settings are checked separately: damaged settings must not take the calibration with them. Defaults are the factory ones. */
    static const float hi[7] = { 31.0f, 5.5f, 160.0f, 100.0f, 31.0f, 30.0f, 5.1f };
    bool ok = true;
    memcpy(u, page + SET_AT + 2, sizeof u);
    for (int i = 0; i < N_SET; i++) ok = ok && in(u[i], 0.0f, i < 7 ? hi[i] : i & 1 ? 30.0f : 5.1f);
    for (int i = 0; i < 4; i++) ok = ok && u[i] > 0.0f;              /* a zero limit would keep the output from turning on */
    if (!ok) {
        static const float def[N_SET] = { 30.0f, 5.1f, 150.0f, 80.0f, 4.8f, 5, 1, 5, 1, 5, 1, 5, 1, 5, 1, 5, 1, 5, 1 };
        memcpy(u, def, sizeof u);
    }
    s->boot_flag = page[SET_AT];
    s->limits = (limits_t){ u[0], u[1], u[2], u[3], u[4] };
    s->v_set = u[5];
    s->i_set = u[6];
    for (int n = 0; n < 6; n++) s->presets[n] = (preset_t){ u[7 + 2 * n], u[8 + 2 * n] };
    return STOCK_OK;
}
#else
#define N_FLOATS 53

int stock_parse(const uint8_t *page, size_t len, stock_settings_t *s)
{
    float v[N_FLOATS];
    if (len < 2 + sizeof v) return STOCK_TOO_SHORT;
    memcpy(v, page + 2, sizeof v);                          /* little-endian, same as the MCU */
    for (int i = 0; i < N_FLOATS; i++)
        if (!in(v[i], -1.0e5f, 1.0e5f)) return i;           /* also NaN and inf */

    s->boot_flag = page[0];
    s->limits = (limits_t){ v[0], v[1], v[2], v[3], v[4] };
    s->v_set = v[5];
    s->i_set = v[6];
    s->cal.i_meas_single = lin(v, 7);
    s->cal.v_meas_single = lin(v, 9);
    s->cal.i_set_single = lin(v, 11);
    s->cal.v_set_single = lin(v, 13);
    /* the segment boundaries are constant and not stored in the page */
    s->cal.v_meas = seg3(v, 15, 5.0f, 15.0f);
    s->cal.v_set = seg3(v, 21, 5.0f, 15.0f);
    s->cal.i_meas = seg3(v, 27, 2.0f, 3.0f);
    s->cal.i_set = seg3(v, 33, 2.0f, 3.0f);
    for (int n = 0; n < 6; n++) s->presets[n] = (preset_t){ v[41 + 2 * n], v[42 + 2 * n] };

    if (!in(v[15], 5.0f, 20.0f)) return 15;
    if (!in(v[21], 300.0f, 900.0f)) return 21;
    if (!in(v[27], 1.0f, 3.0f)) return 27;
    if (!in(v[33], 2000.0f, 5000.0f)) return 33;
    return STOCK_OK;
}
#endif
