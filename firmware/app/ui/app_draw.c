/* Screens in the FNIRSI style. Only reads the state: the library calls app_draw several times per update. */
#include "app.h"
#include "fn_fonts.h"
#include "fn_plot.h"
#define X0 FN_COL_X0
#define X1 FN_COL_X1
#define DASH "\xE2\x80\x92"

static void keys(fn_ctx *c, const app_t *a)
{
    fn_hint h[5];
    if (a->locked) { fn_wide_hint(c, "Keys locked", "hold RUN", &fn_icon_lock, &fn_icon_power); return; }
    if (a->note) { fn_wide_hint(c, a->note_text, "", &fn_icon_power, 0); return; }
    app_hints(a, h);
    int k = a->key >= 0 && a->key < 5 ? a->key : FN_HINT_NONE;
    bool held = a->hold && k >= 0 && h[k].hold;
    fn_hint_row(c, h, k, held ? k : FN_HINT_NONE, held ? a->hold : 0);
}

static void number(fn_numval *n, uint32_t v, int ints, int frac, const char *unit) { fn_fmt_fixed(n, (int32_t)v, ints, frac, 1); n->unit = unit; }

/* the digit being edited; a leading zero is shown only while it is the one being edited */
static void in_work(fn_numval *n, uint8_t digit)
{
    n->edit = (int8_t)digit;
    for (int i = digit; i < n->point; i++) if (n->d[i] == ' ') n->d[i] = '0';
}

static const char *const lim_name[LIM_COUNT] = { "OVP", "OCP", "OPP", "OTP", "LVP" }, *const lim_unit[LIM_COUNT] = { "V", "A", "W", ("\xC2\xB0" "C"), "V" };

/* Measured number: dashes while there are no measurements; uncertain last digits are grey */
static void reading(fn_numval *n, const app_t *a, int ch, int ints, int frac, const char *unit)
{
    const fn_calm *m = &a->calm[ch];
    if (m->started) { fn_fmt_fixed(n, m->shown, ints, frac, 1); n->grey = m->grey; }
    else fn_fmt_dashes(n, ints + frac, ints);
    n->unit = unit;
}

/* the limit a fault belongs to; not for FAULT_HANG */
#if HAS_FAST_OCP
#define fault_limit(f) ((f) >= FAULT_FAST_OCP ? (int)LIM_OCP : (f) - (int)FAULT_OVP)
#else
#define fault_limit(f) ((f) - FAULT_OVP)
#endif

static void fault_box(fn_ctx *c, const app_t *a)
{
    const trip_t *t = &a->trip;
    char title[28], why[64];
    out_t o;
    limit_item_t it = (limit_item_t)(fault_limit(t->fault));
    out_init(&o, title, sizeof title);
    out_str(&o, t->fault == FAULT_HANG ? "Fault" : lim_name[it]); out_str(&o, ": output off");
    out_init(&o, why, sizeof why);
    if (t->fault == FAULT_HANG) out_str(&o, "Measurement stopped");
    else if (HAS_FAST_OCP && t->fault == FAULT_FAST_OCP) out_str(&o, "Fast current protection tripped");
    else if (HAS_FAST_OCP && t->fault == FAULT_CC_LOST) out_str(&o, "Current limit does not hold");
    else if (t->fault == FAULT_OTP && !t->temp_ok) out_str(&o, "Temperature sensor fault");
    else {
        const float was[LIM_COUNT] = { t->v, t->i, t->v * t->i, t->temp, t->vin };
        const int frac = limit_format[it].frac_digits;
        if (t->fault == FAULT_LVP) out_str(&o, "Input ");
        out_float(&o, was[it], it == LIM_OTP ? 1 : frac); out_ch(&o, ' '); out_str(&o, lim_unit[it]);
        out_str(&o, it == LIM_LVP ? " is under the " : " is over the ");
        out_float(&o, t->limit, frac); out_ch(&o, ' '); out_str(&o, lim_unit[it]); out_str(&o, " limit");
    }
    fn_errorbox(c, X0, 132, FN_COL_FULL, 64, title, why, 0);
}

#if HAS_RANGES
#define P_UNIT_MAX "mW"                                 /* room for the widest power unit */
#else
#define P_UNIT_MAX "mA"
#endif
/* Counter: 4 digits, from 0.001 mAh (mWh) to 99.99 Ah (999.9 Wh). It only grows, so no hysteresis is needed */
static void counter(fn_numval *n, double x, const char *milli, const char *full)
{
    x *= 1e6;
    if (x < 9999.5) number(n, (uint32_t)(x + 0.5), 1, 3, milli);
    else if (x < 99995.0) number(n, (uint32_t)(x / 10.0 + 0.5), 2, 2, milli);
    else if (x < 999950.0) number(n, (uint32_t)(x / 100.0 + 0.5), 3, 1, milli);
    else if (x < 9999500.0) number(n, (uint32_t)(x / 1000.0 + 0.5), 1, 3, full);
    else if (x < 99995000.0) number(n, (uint32_t)(x / 10000.0 + 0.5), 2, 2, full);
    else number(n, (uint32_t)(x / 100000.0 + 0.5), 3, 1, full);
}

static void main_screen(fn_ctx *c, const app_t *a)
{
    const device_t *d = a->d;
    const int pad = c->z->pad, wm = FN_COL_MAIN, ws = FN_COL_SIDE, xr = X0 + wm - pad / 2, hi = a->fault ? 60 : 72;
    const fn_role col = d->on ? FN_TEXT : FN_TEXT_OFF, ucol = d->on ? FN_TEXT2 : FN_TEXT_OFF;
    fn_numval n;
    /* left: measured values */
    fn_tile(c, X0, 4, wm, 60, FN_ZONE1);
    reading(&n, a, 0, 2, 2, "V"); fn_big(c, 0, xr, 11, &n, "mA", col, ucol, FN_ZONE1, 0);
    fn_tile(c, X0, 68, wm, hi, FN_ZONE1);
#if HAS_RANGES
    const view_t *w = &i_views[a->i_view];
    const int32_t per_ma = a->i_view == RANGE_A ? 1 : a->i_view == RANGE_MA ? 100 : 10000;
    reading(&n, a, 1, w->ints, w->frac, w->unit);
#else
    const int32_t per_ma = 1;
    reading(&n, a, 1, 1, 3, "A");
#endif
    fn_big(c, 0, xr, 75, &n, "mA", col, ucol, FN_ZONE1, 0);
    /* right: state and setpoints */
    if (a->fault) fn_chip(c, X1, 4, ws, FN_ROW_CHIP, a->trip.fault == FAULT_HANG ? "FAULT" : lim_name[fault_limit(a->trip.fault)], FN_CHIP_ERROR, 0);
    else {
        fn_chip(c, X1, 4, 64, FN_ROW_CHIP, d->on ? "ON" : "OFF", d->on ? FN_CHIP_OK : FN_CHIP_INFO, 0);
        fn_chip(c, X1 + 68, 4, 68, FN_ROW_CHIP, d->on && d->cc ? "CC" : a->vin_low ? "Vin" : d->on ? "CV" : DASH, !d->on && !a->vin_low ? FN_CHIP_OFF : d->cc || a->vin_low ? FN_CHIP_WARN : FN_CHIP_QUIET, 0);
    }
    for (int k = 0; k < (a->fault ? 3 : 4); k++) {
        bool focus = !a->fault && k < 2 && k == (a->edit ? a->field : FIELD_VOLTAGE), err = a->fault && k == 2;
        const char *name = k == 0 ? "V set" : "I set";
        if (k < 2) number(&n, k ? d->sp.i_ma : d->sp.v_mv / 10u, k ? 1 : 2, k ? 3 : 2, k ? "A" : "V");
        else {
            limit_item_t it = err && a->trip.fault != FAULT_HANG ? (limit_item_t)(fault_limit(a->trip.fault)) : k == 2 ? LIM_OVP : LIM_OCP;
            const num_format_t *m = &limit_format[it];
            name = lim_name[it];
            err = err && a->trip.fault != FAULT_HANG;
            if (d->has_limits) number(&n, limit_units(it, &d->limits), m->int_digits, m->frac_digits, lim_unit[it]);
            else { fn_fmt_dashes(&n, m->int_digits + m->frac_digits, m->int_digits); n.unit = lim_unit[it]; }
        }
        if (a->edit && focus) in_work(&n, a->digit);
        fn_settile(c, X1, FN_ROW_BODY + FN_ROW_SET_PITCH * k, ws, FN_ROW_SET, name, &n, err ? FN_ST_ERR : focus ? (a->edit ? FN_ST_EDIT : FN_ST_SEL) : FN_ST_NORMAL);
    }
    if (a->fault) { fault_box(c, a); keys(c, a); return; }
    fn_limit_bar(c, X0 + pad, 128, wm - 2 * pad, a->calm[1].shown, (d->sp.i_ma ? (int32_t)d->sp.i_ma : 1) * per_ma, d->on, FN_ZONE1);
    fn_tile(c, X0, 144, wm, 52, FN_ZONE1);
#if HAS_RANGES
    w = &p_views[a->p_view];
    reading(&n, a, 2, w->ints, w->frac, w->unit);
#else
    reading(&n, a, 2, 3, 2, "W");
#endif
    fn_big(c, fn_n2(c), xr, 152, &n, P_UNIT_MAX, col, ucol, FN_ZONE1, 0);
    char t[10];
    out_t o;
    uint32_t s = d->on_ms / 1000u;
    out_init(&o, t, sizeof t);
    for (int k = 0; k < 3; k++) {
        uint32_t v = k == 0 ? s / 3600u % 100u : k == 1 ? s / 60u % 60u : s % 60u;
        if (k) out_ch(&o, ':');
        out_ch(&o, (char)('0' + v / 10u)); out_ch(&o, (char)('0' + v % 10u));
    }
    fn_tile(c, X1, 164, ws, 32, FN_ZONE1);
    fn_text(c, fn_lb(c), X1 + pad, fn_base(fn_lb(c), fn_tx(c), 164, 32), "Time", ucol, FN_ZONE1, FN_LEFT);
    fn_label(c, fn_tx(c), X1 + ws - pad, 164, 32, t, col, FN_ZONE1, FN_RIGHT, 0);
    if (a->screen == SCR_ASK || a->hints || a->edit || a->locked || a->note) { keys(c, a); return; }
    counter(&n, d->ah, "mAh", "Ah"); fn_counter(c, X0, FN_ROW_KEY_Y, FN_COL_HALF_L, FN_ROW_KEY_H, "Q", &n, "mWh");
    counter(&n, d->wh, "mWh", "Wh"); fn_counter(c, FN_COL_XH, FN_ROW_KEY_Y, FN_COL_HALF_R, FN_ROW_KEY_H, "E", &n, "mWh");
}

static void ask(fn_ctx *c, const app_t *a)
{
    const fn_font_t *lb = fn_lb(c);
    char t[80], m[10] = "Load M1?";
    out_t o;
    main_screen(c, a);
    m[6] = (char)('1' + a->cell);
    out_init(&o, t, sizeof t);
    out_str(&o, "The output is on: it goes from "); out_float(&o, setpoint_volts(a->d->sp), 2);
    out_str(&o, " V to "); out_float(&o, setpoint_volts(a->d->presets[a->cell]), 2); out_str(&o, " V at once.");
    fn_fill(c, X0, 68, FN_COL_FULL, 128, FN_ZONE2);
    fn_text(c, fn_tx(c), 16, 84, m, FN_TEXT, FN_ZONE2, FN_LEFT);
    fn_para(c, lb, 16, 116, FN_COL_FULL - 24, t, FN_TEXT2, FN_ZONE2, 3, 0);
}

static void graph(fn_ctx *c, const app_t *a)
{
    static const char *const span[3] = { "02:00", "04:00", "08:00" };
    const graph_t *g = &a->graph;
    const fn_font_t *lb = fn_lb(c), *tx = fn_tx(c);
    const int gx = 36, bottom = GRAPH_Y + GRAPH_H;
    int back = g->cursor ? g->back : 0;
    fn_numval n;
    fn_numfmt nf;
    fn_chip(c, X0, FN_ROW_TOP, 64, FN_ROW_CHIP, a->d->on ? "ON" : "OFF", a->d->on ? FN_CHIP_OK : FN_CHIP_INFO, 0);
    fn_tile(c, 72, FN_ROW_TOP, 244, FN_ROW_CHIP, FN_ZONE1);
    for (int ch = 0; ch < 2; ch++) {
        int ints = ch ? 1 : 2, frac = ch ? 3 : 2;
        if (back < g->count) fn_fmt_fixed(&n, (ch ? g->i : g->v)[graph_index(g, back)], ints, frac, 1); else fn_fmt_dashes(&n, 4, ints);
        n.unit = ch ? "A" : "V";
#if HAS_RANGES
        if (ch && back < g->count) {
            int at = graph_index(g, back);
            uint8_t r = g->r[at] > RANGE_A ? RANGE_A : g->r[at];
            const view_t *w = &i_views[r];
            uint32_t div = r == RANGE_A ? 10000u : r == RANGE_MA ? 100u : 1u;
            fn_fmt_fixed(&n, (int32_t)((g->i[at] + div / 2u) / div), w->ints, w->frac, 1); n.unit = w->unit;
        }
#endif
        fn_numfmt_init(&nf, tx, ch ? FN_CH2 : FN_CH1, FN_ZONE1);
#if HAS_RANGES
        nf.unit_w = (int16_t)fn_text_width(tx, ch ? "mA" : "V");
#endif
        fn_num(c, &nf, ch ? 232 : 150, fn_ty(tx, FN_ROW_TOP, FN_ROW_CHIP), &n);
    }
    fn_label(c, tx, 308, FN_ROW_TOP, FN_ROW_CHIP, span[g->span], FN_TEXT, FN_ZONE1, FN_RIGHT, 0);
    for (int k = 1; k < 4; k++) fn_line(c, gx + 60 * k, GRAPH_Y, GRAPH_H, 1, FN_GRID, 1, 0, 0);
    for (int k = 0; k < 5; k++) fn_line(c, gx, GRAPH_Y + 32 * k, GRAPH_W, 0, FN_GRID, 1, 0, 0);
    if (g->n > 1) for (int ch = 0; ch < 2; ch++) fn_curve(c, gx + g->first, g->lo[ch], g->hi[ch], g->n, fn_channel(c, ch), GRAPH_Y, bottom - 1);
    for (int ch = 0; ch < 2; ch++) {
        const char *s[3] = { graph_scale[ch][g->top[ch]].full, graph_scale[ch][g->top[ch]].half, "0" };
        const int y[3] = { GRAPH_Y - 1, GRAPH_Y + 64 - lb->cap / 2, bottom - lb->cap };
        for (int k = 0; k < 3; k++) fn_text(c, lb, ch ? gx + GRAPH_W + 5 : gx - 5, y[k], s[k], ch ? FN_CH2 : FN_CH1, FN_BG, ch ? FN_LEFT : FN_RIGHT);
    }
    if (g->cursor) {
        char t[8];
        out_t o;
        out_init(&o, t, sizeof t);
        out_ch(&o, (char)('0' + back / 600)); out_ch(&o, (char)('0' + back / 60 % 10)); out_ch(&o, ':');
        out_ch(&o, (char)('0' + back % 60 / 10)); out_ch(&o, (char)('0' + back % 10));
        fn_cursor(c, gx + 240 - back * 2 / (1 << g->span), gx, GRAPH_Y, GRAPH_W, GRAPH_H, t, lb, 1, 1);
    }
    keys(c, a);
}

static void list(fn_ctx *c, const app_t *a)
{
    static const char *const page[PAGE_COUNT] = { "Power", "System", "About" };
    static const char *const lim_long[LIM_COUNT] = { "Overvoltage", "Overcurrent", "Overpower", "Overheat", "Input undervoltage" };
    const device_t *d = a->d;
    const int w = 100, wl = FN_COL_FULL - FN_GAP, y0 = FN_ROW_TOP + FN_ROW_TAB + FN_GAP, hl = c->z->row, f = a->focus[a->page];
    int total = a->page == PAGE_POWER ? LIM_COUNT : a->page == PAGE_SYSTEM ? SET_COUNT : 6, first = a->page == PAGE_SYSTEM ? a->first : 0;
    for (int i = 0; i < PAGE_COUNT; i++) {
        int x = X0 + i * (w + FN_GAP);
        fn_button(c, x, FN_ROW_TOP, i < PAGE_COUNT - 1 ? w : X0 + FN_COL_FULL - x, FN_ROW_TAB, page[i], i == a->page ? FN_ST_ON : FN_ST_NORMAL, FN_BG, 0);
    }
    fn_tile(c, X0, y0, wl, LIST_ROWS * hl, FN_ZONE1);
    for (int i = first; i < total && i < first + LIST_ROWS; i++) {
        fn_row_t r;
        fn_numval n;
        char t[28];
        out_t o;
        out_init(&o, t, sizeof t);
        fn_row_init(&r, "");
        if (a->page != PAGE_ABOUT && i == f) r.st = FN_ST_SEL;
        if (a->page == PAGE_POWER) {
            const num_format_t *m = &limit_format[i];
            r.label = lim_long[i];
            if (d->has_limits) number(&n, limit_units((limit_item_t)i, a->edit ? &a->work : &d->limits), m->int_digits, m->frac_digits, lim_unit[i]);
            else { fn_fmt_dashes(&n, m->int_digits + m->frac_digits, m->int_digits); n.unit = lim_unit[i]; }
            if (a->edit && i == f) in_work(&n, a->digit);
            r.num = &n;
        } else if (a->page == PAGE_SYSTEM) {
            int k = setting_get(d, i);
            r.label = setting_name(i);
            if (i == SET_CAL) out_str(&o, d->cal_user ? "User" : d->has_cal ? "Factory" : "None"); else if (i >= SET_OFF_TIME && i <= SET_OFF_CURRENT) off_limit_text(d, i, &o); else setting_text(i, k, &o);
            if (setting_is_switch(i)) { r.toggle = (uint8_t)(1 + k); r.toggle_word = t; } else r.value = t;
        } else {
            static const char *const about[6] = { "Model", "Firmware", "Serial", "Calibration", "Input", "Temperature" };
            uint32_t uid[3];
            r.label = about[i];
            if (i == 0) out_str(&o, MODEL_NAME);
            else if (i == 1) out_str(&o, FW_VERSION);
            else if (i == 2) { hw_uid(uid); for (int k = 0; k < 3; k++) out_hex(&o, uid[k], 8); }
            else if (i == 3) out_str(&o, d->cal_user ? "User" : d->has_cal ? "Factory" : "None");
            else {
                bool ok = d->measured && (i == 4 || d->temp_ok);
                float v = i == 4 ? d->v_in : d->temp;
                if (ok) { fn_fmt_fixed(&n, (int32_t)((v < 0.0f ? -v : v) * 10.0f + 0.5f), 2, 1, 1); n.neg = v < 0.0f; } else fn_fmt_dashes(&n, 3, 2);
                n.unit = i == 4 ? "V" : "\xC2\xB0" "C";
                r.num = &n; r.num_sign = 1;
            }
            if (i < 4) r.value = t;
        }
        fn_row(c, X0, y0 + hl * (i - first), wl, &r);
    }
    if (total > LIST_ROWS) fn_scroll(c, X0 + FN_COL_FULL, y0, LIST_ROWS * hl, first, LIST_ROWS, total, FN_BG);
    keys(c, a);
}

static void choice(fn_ctx *c, const app_t *a)
{
    int item = a->focus[PAGE_SYSTEM], total = setting_count(item), n = total < LIST_ROWS ? total : LIST_ROWS, hl = c->z->row, y0 = FN_ROW_TITLE;
    char t[24];
    out_t o;
    out_init(&o, t, sizeof t);
    out_u32(&o, a->option + 1u); out_ch(&o, '/'); out_u32(&o, (uint32_t)total);
    fn_title(c, setting_name(item), t);
    fn_tile(c, X0, y0, FN_COL_FULL - FN_GAP, n * hl + 2 * FN_GAP, FN_ZONE1);
    for (int i = a->opt_first; i < a->opt_first + n; i++) {
        fn_row_t r;
        out_init(&o, t, sizeof t);
        setting_text(item, i, &o);
        fn_row_init(&r, t);
        r.st = i == a->option ? FN_ST_SEL : FN_ST_NORMAL; r.mark = i == a->option_old && item != SET_CAL; r.vcol = i == a->option ? FN_ON_SEL : FN_TEXT;
        fn_row(c, X0, y0 + FN_GAP + hl * (i - a->opt_first), FN_COL_FULL - FN_GAP, &r);
    }
    if (total > n) fn_scroll(c, X0 + FN_COL_FULL, y0 + FN_GAP, n * hl, a->opt_first, n, total, FN_BG);
    keys(c, a);
}

#if HAS_RANGES
static void amps(fn_numval *n, double a, uint8_t least)     /* no finer than the range it was measured in */
{
    int k = a < 999.95e-6 ? RANGE_UA : a < 99.995e-3 ? RANGE_MA : RANGE_A;
    const view_t *w = &i_views[k < least ? least : k];
    number(n, (uint32_t)(a * (double)w->scale + 0.5), w->ints, w->frac, w->unit);
}
#define LEAST(x) d->x
#else
static void amps(fn_numval *n, double a, uint8_t least) { (void)least; number(n, (uint32_t)(a * 1000.0 + 0.5), 1, 3, "A"); }
#define LEAST(x) 0
#endif
static void stats(fn_ctx *c, const app_t *a)
{
    static const char *const label[6] = { "Minimum", "Average", "Maximum", "Time", "Battery", "Lasts" };
    const device_t *d = a->d;
    const uint32_t mah = battery_mah[d->extra.battery < BATTERY_COUNT ? d->extra.battery : 0];
    const double avg = d->on_ms ? d->ah * 3600000.0 / (double)d->on_ms : 0.0, hours = avg > 5e-8 ? (double)mah / 1000.0 / avg : 0.0;
    const int hl = c->z->row;
    fn_title(c, "Statistics", "");
    fn_tile(c, X0, FN_ROW_TITLE, FN_COL_FULL, 6 * hl + 2 * FN_GAP, FN_ZONE1);
    for (int i = 0; i < 6; i++) {
        fn_row_t r;
        fn_numval n;
        fn_row_init(&r, label[i]);
        if (i == 4) r.st = FN_ST_SEL;
        fn_fmt_dashes(&n, 4, 3); n.unit = i < 3 ? "A" : "h";
        if (i == 0 && d->has_min) amps(&n, d->i_min, LEAST(min_range));
        else if (i == 1 && d->has_max) amps(&n, avg, d->has_min ? LEAST(min_range) : LEAST(max_range));
        else if (i == 2 && d->has_max) amps(&n, d->i_max, LEAST(max_range));
        else if (i == 3) {
            uint32_t s = d->on_ms / 1000u;
            if (s < 6000u) number(&n, s / 6u, 3, 1, "min"); else number(&n, s / 360u, 4, 1, "h");
        } else if (i == 4) number(&n, mah, 5, 0, "mAh");
        else if (i == 5 && hours > 0.0) {
            if (hours < 1.0) number(&n, (uint32_t)(hours * 600.0 + 0.5), 3, 1, "min");
            else if (hours < 100.0) number(&n, (uint32_t)(hours * 10.0 + 0.5), 3, 1, "h");
            else if (hours < 24.0 * 1000.0) number(&n, (uint32_t)(hours / 2.4 + 0.5), 3, 1, "days");
            else if (hours < 8766.0 * 100.0) number(&n, (uint32_t)(hours / 876.6 + 0.5), 3, 1, "years");
            else { fn_fmt_ol(&n, 4); n.unit = "years"; }
        }
        r.num = &n; r.num_unit_w = (int16_t)fn_text_width(fn_li(c), "years");
        fn_row(c, X0, FN_ROW_TITLE + FN_GAP + hl * i, FN_COL_FULL, &r);
    }
    keys(c, a);
}

/* Calibration: what to connect -> points read from a multimeter -> summary */
static void cal_screen(fn_ctx *c, const app_t *a)
{
    static const char *const title[4] = { "Voltage calibration", "Current calibration", "Current, mA range", ("Current, \xC2\xB5" "A range") };
    static const char *const how[4] = {
        "Connect only a voltmeter to the output. The output goes up to 26 V. At each point enter what the meter shows. Holds for the present input voltage.",
        "Connect only an ammeter to the output, 10 A socket. Currents up to 4.8 A. At each point enter what the meter shows. Unplug the PC.",
        "Connect only an ammeter to the output, mA socket. Currents 5 and 35 mA. At each point enter what the meter shows. Unplug the PC.",
        "Connect a 10 k\xCE\xA9 resistor and a microammeter in series. Currents up to 0.5 mA. At each point enter what the meter shows. Unplug the PC." };
    const device_t *d = a->d;
    const caljob_t *j = &d->job;
    const fn_font_t *lb = fn_lb(c);
    const int pad = c->z->pad;
    char t[96];
    out_t o;
    fn_numval n;
    out_init(&o, t, sizeof t);
    if (a->cal_kind == CAL_RESTORE) {
        fn_title(c, "Restore factory", "");
        fn_tile(c, X0, FN_ROW_TITLE, FN_COL_FULL, 128, FN_ZONE1);
        fn_para(c, lb, X0 + pad, FN_ROW_TITLE + 14, FN_COL_FULL - 2 * pad, "Your own calibration is erased. The factory table was never changed and is used again.", FN_TEXT, FN_ZONE1, 5, 0);
        keys(c, a);
        return;
    }
    const cal_format_t *f = &cal_format[a->cal_kind];
    if (caljob_active(j)) { out_u32(&o, j->step + 1u); out_ch(&o, '/'); out_u32(&o, j->count); }
    fn_title(c, title[a->cal_kind], t);
    if (!caljob_active(j)) {
        fn_tile(c, X0, FN_ROW_TITLE, FN_COL_FULL, 152, FN_ZONE1);
        out_init(&o, t, sizeof t);
        const char *s = t;
        if (j->state == CALJ_IDLE) s = how[a->cal_kind];
        else if (j->state == CALJ_RESULT) {
            out_str(&o, "Done. Largest error was "); out_float(&o, j->worst * (a->cal_kind == CALJ_MA ? 1e3f : a->cal_kind == CALJ_UA ? 1e6f : 1.0f), f->frac);
            out_ch(&o, ' '); out_str(&o, f->unit); out_ch(&o, '.');
            const setpoints_t top = j->plan[j->count - 1];
            if (a->cal_kind == CALJ_VOLT) { out_str(&o, " Calibrated up to "); out_float(&o, setpoint_volts(top), 1); out_str(&o, " V."); }
            else if (a->cal_kind == CALJ_AMP) { out_str(&o, " Calibrated up to "); out_float(&o, setpoint_amps(top), 1); out_str(&o, " A."); }
        } else s = j->state == CALJ_REJECTED ? "Rejected: the values differ too much from the present calibration. Check the meter and try again." : "Stopped: the output or the input voltage changed. Nothing was saved.";
        fn_para(c, lb, X0 + pad, FN_ROW_TITLE + 14, FN_COL_FULL - 2 * pad, s, FN_TEXT, FN_ZONE1, 6, 0);
        keys(c, a);
        return;
    }
    fn_tile(c, X0, FN_ROW_TITLE, FN_COL_FULL, 84, FN_ZONE1);
    fn_text(c, lb, X0 + pad, FN_ROW_TITLE + 10, j->state == CALJ_ENTRY ? "Meter shows" : "Wait", FN_TEXT2, FN_ZONE1, FN_LEFT);
    if (j->state == CALJ_ENTRY) { fn_fmt_fixed(&n, j->entry, f->ints, f->frac, 1); in_work(&n, a->digit); } else fn_fmt_dashes(&n, f->ints + f->frac, f->ints);
    n.unit = f->unit;
    fn_big(c, 0, X0 + FN_COL_FULL - pad, FN_ROW_TITLE + 32, &n, "mA", j->state == CALJ_ENTRY ? FN_TEXT : FN_TEXT_OFF, FN_TEXT2, FN_ZONE1, 0);
    fn_tile(c, X0, FN_ROW_TITLE + 88, FN_COL_FULL, 2 * c->z->row + 2 * FN_GAP, FN_ZONE1);
    for (int i = 0; i < 2; i++) {
        fn_row_t r;
        fn_row_init(&r, i ? "This unit shows" : "Set");
        if (i) { if (j->state == CALJ_ENTRY) fn_fmt_fixed(&n, j->entry0, f->ints, f->frac, 1); else fn_fmt_dashes(&n, f->ints + f->frac, f->ints); n.unit = f->unit; }
        else if (a->cal_kind == CALJ_AMP || a->cal_kind == CALJ_MA) number(&n, j->plan[j->step].i_ma, 1, 3, "A");
        else number(&n, j->plan[j->step].v_mv / 10u, 2, 2, "V");
        r.num = &n; r.num_unit_w = (int16_t)fn_text_width(fn_li(c), "mA");
        fn_row(c, X0, FN_ROW_TITLE + 88 + FN_GAP + c->z->row * i, FN_COL_FULL, &r);
    }
    if (j->state == CALJ_SETTLE && j->n == 0) fn_text(c, lb, X0 + pad, FN_ROW_TITLE + 88 + 2 * c->z->row + 2 * FN_GAP + 8, d->cc ? "Output is overloaded: check the wiring" : a->cal_kind == CALJ_AMP || a->cal_kind == CALJ_MA ? "No current: is the ammeter connected?" : "Waiting for the output", FN_TEXT2, FN_BG, FN_LEFT);
    keys(c, a);
}

static void cells(fn_ctx *c, const app_t *a)
{
    const device_t *d = a->d;
    const fn_font_t *f = fn_li(c), *lb = fn_lb(c);
    const int hl = c->z->row, pad = c->z->pad, y0 = FN_ROW_TOP, wc = 60, ht = N_PRESETS * hl + 2 * FN_GAP, xp = X0 + wc + FN_GAP, wp = FN_COL_FULL - wc - FN_GAP, xr = xp + wp - 12, xn = xr - 76;
    char name[3] = "M1";
    fn_numval v;
    fn_tile(c, X0, y0, wc, ht, FN_ZONE1);
    for (int i = 0; i < N_PRESETS; i++) {
        fn_row_t r;
        name[1] = (char)('1' + i);
        fn_row_init(&r, name);
        r.st = i == a->cell ? FN_ST_SEL : FN_ST_NORMAL; r.vcol = i == a->cell ? FN_ON_SEL : FN_TEXT;
        r.mark = d->presets[i].v_mv == d->sp.v_mv && d->presets[i].i_ma == d->sp.i_ma;
        fn_row(c, X0, y0 + FN_GAP + hl * i, wc, &r);
    }
    fn_tile(c, xp, y0, wp, ht, FN_ZONE1);
    name[1] = (char)('1' + a->cell);
    fn_label(c, lb, xn, y0 + FN_GAP, hl, "Now", FN_TEXT2, FN_ZONE1, FN_RIGHT, 0);
    fn_label(c, lb, xr, y0 + FN_GAP, hl, name, FN_TEXT, FN_ZONE1, FN_RIGHT, 0);
    for (int i = 0; i < 2; i++) {
        int y = y0 + FN_GAP + hl * (i + 1), frac = i ? 3 : 2, ints = i ? 1 : 2;
        const setpoints_t *m = &d->presets[a->cell];
        uint32_t now = i ? d->sp.i_ma : d->sp.v_mv / 10u, mem = i ? m->i_ma : m->v_mv / 10u;
        fn_numfmt nf;
        fn_label(c, lb, xp + pad, y, hl, i ? "I set" : "V set", FN_TEXT2, FN_ZONE1, FN_LEFT, f);
        fn_numfmt_init(&nf, f, FN_TEXT2, FN_ZONE1);
        number(&v, now, ints, frac, 0); fn_num(c, &nf, xn, fn_ty(f, y, hl), &v);
        nf.col = now != mem || a->edit ? FN_TEXT : FN_TEXT2;
        number(&v, mem, ints, frac, i ? "A" : "V");
        if (a->edit && a->field == i) in_work(&v, a->digit);
        fn_num(c, &nf, xr, fn_ty(f, y, hl), &v);
    }
    fn_para(c, lb, X0 + pad, y0 + ht + 12, FN_COL_FULL - 2 * pad, "Nothing changes before Load.", FN_TEXT2, FN_BG, 1, 0);
    keys(c, a);
    if (a->toast) {
        char t[12] = "M1: saved";
        t[1] = name[1];
        fn_toast(c, X0, FN_ROW_KEY_Y - 40, FN_COL_FULL, 36, t);
    }
}

void app_draw(fn_ctx *c, void *app)
{
    const app_t *a = app;
    switch (a->screen) {
    case SCR_MAIN: main_screen(c, a); break;
    case SCR_LIST: list(c, a); break;
    case SCR_CHOICE: choice(c, a); break;
    case SCR_CELLS: cells(c, a); break;
    case SCR_ASK: ask(c, a); break;
    case SCR_GRAPH: graph(c, a); break;
    case SCR_STATS: stats(c, a); break;
    case SCR_CAL: cal_screen(c, a); break;
    default: screen_check(c, (void *)(uintptr_t)&a->check); break;
    }
}
