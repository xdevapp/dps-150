/* Screens in the FNIRSI style. Only reads the state: the library calls app_draw several times per update. */
#include "app.h"
#include "lang.h"
#include "fn_fonts.h"
#include "fn_plot.h"
#define X0 FN_COL_X0
#define X1 FN_COL_X1
#define DASH "\xE2\x80\x92"

static void keys(fn_ctx *c, const app_t *a)
{
    fn_hint h[5];
    if (a->locked) { fn_wide_hint(c, T("Keys locked"), T("hold RUN"), &fn_icon_lock, &fn_icon_power); return; }
    if (a->note) { fn_wide_hint(c, T(a->note_text), "", &fn_icon_power, 0); return; }
    app_hints(a, h);
    for (int i = 0; i < 5; i++) { h[i].label = T(h[i].label); h[i].hold = T(h[i].hold); }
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

/* ---- the state of the output is a colour: it fills the reading field of the main screen and the title line of the others */
typedef struct { fn_role bg, fg, dim; } look_t;
static look_t look(const app_t *a)
{
    const uint8_t s = a->d->charge.state;
    if (a->fault) return (look_t){ FN_ERROR, FN_ON_STATE, FN_ON_STATE };
    if (s == CHG_RUN) return (look_t){ FN_SEL, FN_ON_SEL, FN_ON_SEL };
    if (a->d->prog.run && !a->d->prog.live) return (look_t){ FN_WARN, FN_ON_WARN, FN_ON_WARN };     /* the output will turn on by itself */
    if (a->d->on) return (look_t){ FN_OK, FN_ON_STATE, FN_ON_STATE };
    if (s > CHG_OFF) return (look_t){ FN_ERROR, FN_ON_STATE, FN_ON_STATE };
    if (s != CHG_IDLE) return (look_t){ FN_WARN, FN_ON_WARN, FN_ON_WARN };
    return (look_t){ FN_ZONE1, FN_TEXT, FN_TEXT_OFF };
}
static void head(fn_ctx *c, const app_t *a, const char *title, const char *right)
{
    const look_t l = look(a);
    fn_fill(c, 0, 0, 320, FN_ROW_TITLE - 4, l.bg);
    fn_label(c, fn_tx(c), 12, 0, FN_ROW_TITLE - 4, title, l.fg, l.bg, FN_LEFT, 0);
    fn_label(c, fn_tx(c), 308, 0, FN_ROW_TITLE - 4, right, l.fg, l.bg, FN_RIGHT, 0);
}
static void hms(char t[10], uint32_t s)
{
    out_t o;
    out_init(&o, t, 10);
    for (int k = 0; k < 3; k++) {
        uint32_t v = k == 0 ? s / 3600u % 100u : k == 1 ? s / 60u % 60u : s % 60u;
        if (k) out_ch(&o, ':');
        out_ch(&o, (char)('0' + v / 10u)); out_ch(&o, (char)('0' + v % 10u));
    }
}

static void fault_field(fn_ctx *c, const app_t *a, look_t l)
{
    const trip_t *t = &a->trip;
    char title[48], why[112];
    out_t o;
    fn_numval n;
    limit_item_t it = (limit_item_t)(fault_limit(t->fault));
    out_init(&o, title, sizeof title);
    out_str(&o, t->fault == FAULT_HANG ? T("Fault") : lim_name[it]); out_str(&o, T(": output off"));
    fn_text(c, fn_un(c), 12, 12, title, l.fg, l.bg, FN_LEFT);
    out_init(&o, why, sizeof why);
    if (t->fault == FAULT_HANG) out_str(&o, T("Measurement stopped"));
    else if (HAS_FAST_OCP && t->fault == FAULT_FAST_OCP) out_str(&o, T("Fast current protection tripped"));
    else if (HAS_FAST_OCP && t->fault == FAULT_CC_LOST) out_str(&o, T("Current limit does not hold"));
    else if (t->fault == FAULT_OTP && !t->temp_ok) out_str(&o, T("Temperature sensor fault"));
    else {
        const float was[LIM_COUNT] = { t->v, t->i, t->v * t->i, t->temp, t->vin };
        const int frac = it == LIM_OTP ? 1 : limit_format[it].frac_digits;
        fn_fmt_fixed(&n, (int32_t)(was[it] * (frac == 1 ? 10.0f : frac == 2 ? 100.0f : 1000.0f) + 0.5f), limit_format[it].int_digits, frac, 1); n.unit = lim_unit[it];
        fn_big(c, &fn_font_num55, 308, 52, &n, lim_unit[it], l.fg, l.fg, l.bg, 0);
        if (t->fault == FAULT_LVP) out_str(&o, T("Input "));
        out_float(&o, was[it], frac); out_ch(&o, ' '); out_str(&o, lim_unit[it]);
        out_str(&o, it == LIM_LVP ? T(" is under the ") : T(" is over the "));
        out_float(&o, t->limit, limit_format[it].frac_digits); out_ch(&o, ' '); out_str(&o, lim_unit[it]); out_str(&o, T(" limit"));
    }
    fn_fit(c, fn_tx(c), fn_lb(c), 12, 124, 32, why, l.fg, l.bg, 296, FN_LEFT);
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

/* a small value tile: name at the left if there is one, number or text at the right */
static void cell(fn_ctx *c, int x, int y, int w, int h, const char *label, const fn_numval *n, const char *text, bool on)
{
    const fn_font_t *f = fn_tx(c);
    fn_numfmt nf;
    fn_fill(c, x, y, w, h, FN_ZONE1);
    if (label) fn_label(c, fn_lb(c), x + 8, y, h, label, FN_TEXT2, FN_ZONE1, FN_LEFT, f);
    if (text) { fn_label(c, f, x + w - 8, y, h, text, on ? FN_TEXT : FN_TEXT_OFF, FN_ZONE1, FN_RIGHT, 0); return; }
    fn_numfmt_init(&nf, f, on ? FN_TEXT : FN_TEXT_OFF, FN_ZONE1);
    nf.ucol = on ? FN_TEXT2 : FN_TEXT_OFF;
    fn_num(c, &nf, x + w - 8, fn_ty(f, y, h), n);
}
#define FIELD_H 164                                     /* reading field; under it the row of setpoints and the row of counters or key hints */
#define ROW1 168
#define ROW1_H 28
#define XH 162

static void big_readings(fn_ctx *c, const app_t *a, look_t l)
{
    fn_numval n;
    reading(&n, a, 0, 2, 2, "V"); fn_big(c, &fn_font_num55, 308, 16, &n, HAS_RANGES ? "mA" : "A", l.dim, l.dim, l.bg, 0);
#if HAS_RANGES
    const view_t *w = &i_views[a->i_view];
    reading(&n, a, 1, w->ints, w->frac, w->unit);
#else
    reading(&n, a, 1, 1, 3, "A");
#endif
    fn_big(c, &fn_font_num55, 308, 94, &n, HAS_RANGES ? "mA" : "A", l.dim, l.dim, l.bg, 0);
}

static bool keys_shown(const app_t *a) { return a->fault || a->screen == SCR_ASK || a->hints || a->edit || a->locked || a->note; }

static void charge_field(fn_ctx *c, const app_t *a, look_t l)
{
    static const char *const word[] = { [CHG_RUN] = "CHARGE", [CHG_DONE] = "DONE", [CHG_DONE_CHARGE] = "DONE", [CHG_OFF] = "STOPPED",
        [CHG_OVERVOLT] = "STOPPED", [CHG_TIMEOUT] = "STOPPED", [CHG_NO_CURRENT] = "STOPPED", [CHG_NO_INPUT] = "STOPPED" };
    static const char *const why[] = { [CHG_DONE] = "", [CHG_DONE_CHARGE] = "", [CHG_OFF] = "Output was turned off", [CHG_OVERVOLT] = "Voltage above the target",
        [CHG_TIMEOUT] = "Time limit reached", [CHG_NO_CURRENT] = "No battery, or it is full", [CHG_NO_INPUT] = "Input voltage is too low" };
    const charge_t *g = &a->d->charge;
    const charge_plan_t *p = &g->plan;
    const char *kind = p->max_ah > 0.0f ? "NiMH" : p->sp.v_mv > 5000 ? T("Lead") : p->sp.v_mv < 3800 ? "LiFePO4" : "Li-ion";
    fn_numval n, in;
    char t[10];
    counter(&in, g->ah, "mAh", "Ah");
    fn_text(c, fn_un(c), 12, 12, T(word[g->state]), l.fg, l.bg, FN_LEFT);
    if (g->state == CHG_RUN) {
        big_readings(c, a, l);
        fn_text(c, fn_un(c), 12, 46, a->d->cc ? "CC" : "CV", l.fg, l.bg, FN_LEFT);
        fn_text(c, fn_tx(c), 12, 80, kind, l.fg, l.bg, FN_LEFT);
        hms(t, g->ms / 1000u); fn_text(c, fn_tx(c), 12, 138, t, l.fg, l.bg, FN_LEFT);
    } else {
        fn_big(c, &fn_font_num55, 308, 32, &in, "mAh", l.fg, l.fg, l.bg, 0);
        fn_text(c, fn_un(c), 12, 100, T("Disconnect the battery"), l.fg, l.bg, FN_LEFT);
        fn_label(c, fn_tx(c), 12, 130, 24, T(why[g->state]), l.fg, l.bg, FN_LEFT, 0);
        hms(t, g->ms / 1000u); fn_text(c, fn_tx(c), 308, 12, t, l.fg, l.bg, FN_RIGHT);
        fn_text(c, fn_tx(c), 224, 12, kind, l.fg, l.bg, FN_RIGHT);
    }
    number(&n, p->sp.v_mv / 10u, 2, 2, "V"); cell(c, 0, ROW1, 158, ROW1_H, T("Charge to"), &n, 0, true);
    if (p->max_ah > 0.0f) counter(&n, (double)p->max_ah, "mAh", "Ah"); else number(&n, (uint32_t)(p->cut_a * 1000.0f + 0.5f), 1, 3, "A");
    cell(c, XH, ROW1, 158, ROW1_H, T("Stop at"), &n, 0, true);
    if (keys_shown(a)) { keys(c, a); return; }
    cell(c, 0, FN_ROW_KEY_Y, 158, FN_ROW_KEY_H, T("In"), &in, 0, true);
    hms(t, p->max_ms / 1000u); t[5] = 0; cell(c, XH, FN_ROW_KEY_Y, 158, FN_ROW_KEY_H, T("Time limit"), 0, t, true);
}

static void main_screen(fn_ctx *c, const app_t *a)
{
    const device_t *d = a->d;
    const look_t l = look(a);
    fn_numval n;
    char t[48];
    fn_fill(c, 0, 0, 320, FIELD_H, l.bg);
    if (a->fault) fault_field(c, a, l);
    else if (charge_shown(d)) { charge_field(c, a, l); return; }
    else {
        const prog_t *p = &d->prog;
        const fn_role word = d->on || p->run ? l.fg : FN_TEXT2;
        big_readings(c, a, l);
        fn_text(c, fn_un(c), 12, 12, p->run ? p->live ? T("ON") : T("PAUSE") : d->on ? T("ON") : T("OFF"), word, l.bg, FN_LEFT);
        if (p->run ? d->on && p->live : d->on || a->vin_low) fn_text(c, fn_un(c), 12, 46, d->on && d->cc ? "CC" : a->vin_low && !p->run ? T("Vin low") : "CV", d->on ? l.fg : FN_WARN, l.bg, FN_LEFT);
        for (int k = 0; k < 2 && d->has_limits; k++) {
            const limit_item_t it = k ? LIM_OCP : LIM_OVP;
            out_t o;
            out_init(&o, t, sizeof t);
            if (p->run) {
                const uint32_t at = k ? p->round + 1u : p->at + 1u, of = k ? p->rounds : p->n;
                out_str(&o, k ? T("Run ") : T("Step ")); out_u32(&o, at);
                if (of) { out_ch(&o, '/'); out_u32(&o, of); }
                fn_text(c, fn_lb(c), 12, 84 + 22 * k, t, word, l.bg, FN_LEFT);
                continue;
            }
            out_str(&o, lim_name[it]); out_ch(&o, ' '); out_float(&o, limit_get(it, &d->limits), 2); out_ch(&o, ' '); out_str(&o, lim_unit[it]);
            fn_text(c, fn_lb(c), 12, 84 + 22 * k, t, word, l.bg, FN_LEFT);
        }
        const bool left = p->run || (d->on && d->off_limit.ms);             /* a timer is set: what is left of it instead of the time that has passed */
        if (left) t[0] = '-';
        const uint32_t rest = p->due - d->now;
        hms(t + left, p->run ? ((int32_t)rest > 0 ? rest + 999u : 0u) / 1000u : left ? (d->off_limit.ms - (d->off_ms < d->off_limit.ms ? d->off_ms : d->off_limit.ms) + 999u) / 1000u : d->on_ms / 1000u);
        fn_text(c, fn_tx(c), 12, 138, t, word, l.bg, FN_LEFT);
    }
    for (int k = 0; k < 2; k++) {
        const bool focus = !a->fault && k == (a->edit ? a->field : FIELD_VOLTAGE);
        const setpoints_t s = d->prog.run ? (setpoints_t){ d->prog.step[d->prog.at].mv, d->prog.i_ma } : d->sp;
        number(&n, k ? s.i_ma : s.v_mv / 10u, k ? 1 : 2, k ? 3 : 2, k ? "A" : "V");
        if (a->edit && focus) in_work(&n, a->digit);
        fn_settile(c, k ? XH : 0, ROW1, 158, ROW1_H, k ? T("I set") : T("V set"), &n, a->edit && focus ? FN_ST_EDIT : FN_ST_NORMAL);
    }
    if (keys_shown(a)) { keys(c, a); return; }
#if HAS_RANGES
    const view_t *w = &p_views[a->p_view];
    reading(&n, a, 2, w->ints, w->frac, w->unit);
#else
    reading(&n, a, 2, 3, 2, "W");
#endif
    cell(c, 0, FN_ROW_KEY_Y, 104, FN_ROW_KEY_H, 0, &n, 0, d->on);
    counter(&n, d->ah, "mAh", "Ah"); cell(c, 108, FN_ROW_KEY_Y, 104, FN_ROW_KEY_H, 0, &n, 0, d->on);
    counter(&n, d->wh, "mWh", "Wh"); cell(c, 216, FN_ROW_KEY_Y, 104, FN_ROW_KEY_H, 0, &n, 0, d->on);
}

/* Charging: what to charge -> what will be set. The knob chooses the row, < and > change it */
static void charge_screen(fn_ctx *c, const app_t *a)
{
    static const char *const label[LIST_ROWS] = { "Battery", "Capacity", "Speed", "Cells in series", "Current", "Time limit" };
    const charge_set_t *s = &a->d->charge_set;
    const int hl = c->z->row;
    charge_plan_t p = { 0 };
    (void)charge_choice(a->d, &p);
    head(c, a, T("Charge a battery"), "");
    fn_tile(c, X0, FN_ROW_TITLE, FN_COL_FULL, LIST_ROWS * hl, FN_ZONE1);
    for (int i = 0; i < LIST_ROWS; i++) {
        fn_row_t r;
        fn_numval n;
        char t[48];
        out_t o;
        out_init(&o, t, sizeof t);
        fn_row_init(&r, T(label[i]));
        r.st = i == a->charge_row ? FN_ST_SEL : i == CHG_ROW_CELLS && s->type != CHG_NIMH ? FN_ST_OFF : FN_ST_NORMAL;
        if (i == CHG_ROW_TYPE) out_str(&o, T(charge_profile[s->type].name));
        else if (i == CHG_ROW_BATTERY) { number(&n, battery_mah[s->battery], 5, 0, "mAh"); r.num = &n; }
        else if (i == CHG_ROW_RATE) { out_float(&o, (float)charge_profile[s->type].rate[s->rate] / 1000.0f, 1); out_ch(&o, 'C'); }
        else if (i == CHG_ROW_CELLS) out_u32(&o, s->type == CHG_NIMH ? s->cells : 1u);
        else if (i == CHG_ROWS) { number(&n, p.sp.i_ma, 1, 3, "A"); r.num = &n; }
        else { out_float(&o, (float)p.max_ms / 3600000.0f, 1); out_str(&o, T(" h")); }
        if (!r.num) r.value = t;
        fn_row(c, X0, FN_ROW_TITLE + hl * i, FN_COL_FULL, &r);
    }
    fn_label(c, fn_lb(c), 12, FN_ROW_TITLE + LIST_ROWS * hl, 26, s->type == CHG_NIMH ? T("Start with empty cells: it stops by charge") : s->type >= CHG_PB_6V ? T("Ventilate the room. No float charge afterwards") : T("One cell only. Check the polarity"),
             FN_WARN, FN_BG, FN_LEFT, 0);
    keys(c, a);
}

/* Program: kind, number of runs, then the steps or the two times of a cycle */
static void prog_screen(fn_ctx *c, const app_t *a)
{
    const prog_set_t *s = &a->d->prog_set;
    const int hl = c->z->row, total = prog_rows(a->d), first = a->prog_first, wl = FN_COL_FULL - (total > LIST_ROWS ? FN_GAP : 0);
    head(c, a, T("Program"), "");
    fn_tile(c, X0, FN_ROW_TITLE, wl, LIST_ROWS * hl, FN_ZONE1);
    for (int i = first; i < total && i < first + LIST_ROWS; i++) {
        const bool here = i == a->prog_row, edit = a->edit && here;
        fn_row_t r;
        fn_numval n;
        char t[48];
        out_t o;
        out_init(&o, t, sizeof t);
        fn_row_init(&r, t);
        r.num = &n;
        if (here) r.st = FN_ST_SEL;
        if (i == PRG_KIND) { r.label = T("Kind"); r.num = 0; r.value = s->cycles ? T("On-off cycles") : T("List of steps"); }
        else if (i == PRG_TIMES) {
            const uint16_t k = s->cycles ? s->count : s->repeat;
            r.label = T("Repeat");
            if (k || edit) number(&n, k, 4, 0, "\xC3\x97"); else { r.num = 0; r.value = T("Until stopped"); }
        } else if (s->cycles) { r.label = i == PRG_ON ? T("On for") : T("Off for"); number(&n, i == PRG_ON ? s->on_ds : s->off_ds, 4, 1, T("s")); }
        else {
            const uint16_t cv = s->step[i - PRG_REST].cv, ds = s->step[i - PRG_REST].ds;
            const bool time = edit && a->field;                     /* the number at the right is the one being edited */
            out_u32(&o, (uint32_t)(i - PRG_REST + 1)); out_str(&o, ".  ");
            if (!ds && !edit) { r.num = 0; r.value = T("Not used"); }
            else if (time) { out_float(&o, (float)cv / 100.0f, 2); out_str(&o, T(" V for")); number(&n, ds, 4, 1, T("s")); }
            else { out_float(&o, (float)ds / 10.0f, 1); out_str(&o, T(" s")); number(&n, cv, 2, 2, "V"); if (!cv && !edit) { r.num = 0; r.value = T("Output off"); } }
        }
        if (edit) in_work(&n, a->digit);
        fn_row(c, X0, FN_ROW_TITLE + hl * (i - first), wl, &r);
    }
    if (total > LIST_ROWS) fn_scroll(c, X0 + FN_COL_FULL, FN_ROW_TITLE, LIST_ROWS * hl, first, LIST_ROWS, total, FN_BG);
    fn_label(c, fn_lb(c), 12, FN_ROW_TITLE + LIST_ROWS * hl, 26, s->cycles ? T("V and I as set on the main screen") : T("Current as set on the main screen"), FN_TEXT2, FN_BG, FN_LEFT, 0);
    keys(c, a);
}

static void ask(fn_ctx *c, const app_t *a)
{
    const fn_font_t *lb = fn_lb(c);
    char t[160], m[28];
    out_t o;
    main_screen(c, a);
    out_init(&o, m, sizeof m); out_str(&o, T("Load M")); out_u32(&o, a->cell + 1u); out_ch(&o, '?');
    out_init(&o, t, sizeof t);
    out_str(&o, T("The output is on: it goes from ")); out_float(&o, setpoint_volts(a->d->sp), 2);
    out_str(&o, T(" V to ")); out_float(&o, setpoint_volts(a->d->presets[a->cell]), 2); out_str(&o, T(" V at once."));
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
    const look_t l = look(a);
    fn_fill(c, 0, 0, 68, FN_ROW_TOP + FN_ROW_CHIP, l.bg); fn_fill(c, 72, 0, 248, FN_ROW_TOP + FN_ROW_CHIP, FN_ZONE1);
    fn_label(c, fn_un(c), 34, FN_ROW_TOP, FN_ROW_CHIP - FN_ROW_TOP, a->d->on ? T("ON") : T("OFF"), l.fg, l.bg, FN_CENTER, 0);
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
        fn_num(c, &nf, ch ? 232 : 150, fn_ty(tx, FN_ROW_TOP, FN_ROW_CHIP - FN_ROW_TOP), &n);
    }
    fn_label(c, tx, 308, FN_ROW_TOP, FN_ROW_CHIP - FN_ROW_TOP, span[g->span], FN_TEXT, FN_ZONE1, FN_RIGHT, 0);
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
    const look_t l = look(a);
    fn_fill(c, 0, 0, 320, FN_ROW_TOP + FN_ROW_TAB, l.bg);
    for (int i = 0; i < PAGE_COUNT; i++) {
        int x = X0 + i * (w + FN_GAP);
        if (i == a->page) fn_fill(c, x, FN_ROW_TOP, w, FN_ROW_TAB, FN_BG);     /* the open tab continues into the list */
        fn_label(c, fn_tx(c), x + w / 2, FN_ROW_TOP, FN_ROW_TAB - FN_GAP, T(page[i]), i == a->page ? FN_TEXT : l.fg, i == a->page ? FN_BG : l.bg, FN_CENTER, 0);
    }
    fn_tile(c, X0, y0, wl, LIST_ROWS * hl, FN_ZONE1);
    for (int i = first; i < total && i < first + LIST_ROWS; i++) {
        fn_row_t r;
        fn_numval n;
        char t[48];
        out_t o;
        out_init(&o, t, sizeof t);
        fn_row_init(&r, "");
        if (a->page != PAGE_ABOUT && i == f) r.st = FN_ST_SEL;
        if (a->page == PAGE_POWER) {
            const num_format_t *m = &limit_format[i];
            r.label = T(lim_long[i]);
            if (d->has_limits) number(&n, limit_units((limit_item_t)i, a->edit ? &a->work : &d->limits), m->int_digits, m->frac_digits, lim_unit[i]);
            else { fn_fmt_dashes(&n, m->int_digits + m->frac_digits, m->int_digits); n.unit = lim_unit[i]; }
            if (a->edit && i == f) in_work(&n, a->digit);
            r.num = &n;
        } else if (a->page == PAGE_SYSTEM) {
            int k = setting_get(d, i);
            r.label = setting_name(i);
            if (i == SET_CAL) out_str(&o, d->cal_user ? T("User") : d->has_cal ? T("Factory") : T("None")); else if (i >= SET_OFF_TIME && i <= SET_OFF_CURRENT) off_limit_text(d, i, &o); else setting_text(i, k, &o);
            if (setting_is_switch(i)) { r.toggle = (uint8_t)(1 + k); r.toggle_word = t; } else r.value = t;
        } else {
            static const char *const about[6] = { "Model", "Firmware", "Serial", "Calibration", "Input", "Temperature" };
            uint32_t uid[3];
            r.label = T(about[i]);
            if (i == 0) out_str(&o, MODEL_NAME);
            else if (i == 1) out_str(&o, FW_VERSION);
            else if (i == 2) { hw_uid(uid); for (int k = 0; k < 3; k++) out_hex(&o, uid[k], 8); }
            else if (i == 3) out_str(&o, d->cal_user ? T("User") : d->has_cal ? T("Factory") : T("None"));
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
    char t[48];
    out_t o;
    out_init(&o, t, sizeof t);
    out_u32(&o, a->option + 1u); out_ch(&o, '/'); out_u32(&o, (uint32_t)total);
    head(c, a, setting_name(item), t);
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
/* "12.5 ohm": resistance of the load; empty while there is too little current to tell */
static void load_text(const app_t *a, out_t *o)
{
#if HAS_RANGES
    const float scale = i_views[a->i_view].scale;
#else
    const float scale = 1000.0f;
#endif
    const int32_t v = a->calm[0].shown, i = a->calm[1].shown;
    if (!a->d->on || a->d->ramping || !a->calm[0].started || !a->calm[1].started || i < 5 || v < 5) return;
    const float r = (float)v / 100.0f / ((float)i / scale);
    out_str(o, T("Load "));
    if (r < 999.5f) out_float(o, r, r < 9.995f ? 2 : r < 99.95f ? 1 : 0); else out_float(o, r / 1000.0f, r < 9995.0f ? 2 : r < 99950.0f ? 1 : 0);
    out_str(o, r < 999.5f ? " \xCE\xA9" : " k\xCE\xA9");
}
static void stats(fn_ctx *c, const app_t *a)
{
    static const char *const label[6] = { "Minimum", "Average", "Maximum", "Time", "Battery", "Lasts" };
    const device_t *d = a->d;
    const uint32_t mah = battery_mah[d->extra.battery < BATTERY_COUNT ? d->extra.battery : 0];
    const double avg = d->on_ms ? d->ah * 3600000.0 / (double)d->on_ms : 0.0, hours = avg > 5e-8 ? (double)mah / 1000.0 / avg : 0.0;
    const int hl = c->z->row;
    char t[48] = "";
    out_t o;
    out_init(&o, t, sizeof t);
    load_text(a, &o);
    head(c, a, T("Statistics"), t);
    fn_tile(c, X0, FN_ROW_TITLE, FN_COL_FULL, 6 * hl + 2 * FN_GAP, FN_ZONE1);
    for (int i = 0; i < 6; i++) {
        fn_row_t r;
        fn_numval n;
        fn_row_init(&r, T(label[i]));
        if (i == 4) r.st = FN_ST_SEL;
        fn_fmt_dashes(&n, 4, 3); n.unit = i < 3 ? "A" : T("h");
        if (i == 0 && d->has_min) amps(&n, d->i_min, LEAST(min_range));
        else if (i == 1 && d->has_max) amps(&n, avg, d->has_min ? LEAST(min_range) : LEAST(max_range));
        else if (i == 2 && d->has_max) amps(&n, d->i_max, LEAST(max_range));
        else if (i == 3) {
            uint32_t s = d->on_ms / 1000u;
            if (s < 6000u) number(&n, s / 6u, 3, 1, T("min")); else number(&n, s / 360u, 4, 1, T("h"));
        } else if (i == 4) number(&n, mah, 5, 0, "mAh");
        else if (i == 5 && hours > 0.0) {
            if (hours < 1.0) number(&n, (uint32_t)(hours * 600.0 + 0.5), 3, 1, T("min"));
            else if (hours < 100.0) number(&n, (uint32_t)(hours * 10.0 + 0.5), 3, 1, T("h"));
            else if (hours < 24.0 * 1000.0) number(&n, (uint32_t)(hours / 2.4 + 0.5), 3, 1, T("days"));
            else if (hours < 8766.0 * 100.0) number(&n, (uint32_t)(hours / 876.6 + 0.5), 3, 1, T("years"));
            else { fn_fmt_ol(&n, 4); n.unit = T("years"); }
        }
        r.num = &n; r.num_unit_w = (int16_t)fn_text_width(fn_li(c), T("years"));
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
    char t[192];
    out_t o;
    fn_numval n;
    out_init(&o, t, sizeof t);
    if (a->cal_kind == CAL_RESTORE) {
        head(c, a, T("Restore factory"), "");
        fn_tile(c, X0, FN_ROW_TITLE, FN_COL_FULL, 128, FN_ZONE1);
        fn_para(c, lb, X0 + pad, FN_ROW_TITLE + 14, FN_COL_FULL - 2 * pad, T("Your own calibration is erased. The factory table was never changed and is used again."), FN_TEXT, FN_ZONE1, 5, 0);
        keys(c, a);
        return;
    }
    const cal_format_t *f = &cal_format[a->cal_kind];
    if (caljob_active(j)) { out_u32(&o, j->step + 1u); out_ch(&o, '/'); out_u32(&o, j->count); }
    head(c, a, T(title[a->cal_kind]), t);
    if (!caljob_active(j)) {
        fn_tile(c, X0, FN_ROW_TITLE, FN_COL_FULL, 152, FN_ZONE1);
        out_init(&o, t, sizeof t);
        const char *s = t;
        if (j->state == CALJ_IDLE) s = T(how[a->cal_kind]);
        else if (j->state == CALJ_RESULT) {
            out_str(&o, T("Done. Largest error was ")); out_float(&o, j->worst * (a->cal_kind == CALJ_MA ? 1e3f : a->cal_kind == CALJ_UA ? 1e6f : 1.0f), f->frac);
            out_ch(&o, ' '); out_str(&o, f->unit); out_ch(&o, '.');
            const setpoints_t top = j->plan[j->count - 1];
            if (a->cal_kind == CALJ_VOLT) { out_str(&o, T(" Calibrated up to ")); out_float(&o, setpoint_volts(top), 1); out_str(&o, " V."); }
            else if (a->cal_kind == CALJ_AMP) { out_str(&o, T(" Calibrated up to ")); out_float(&o, setpoint_amps(top), 1); out_str(&o, " A."); }
        } else s = j->state == CALJ_REJECTED ? T("Rejected: the values differ too much from the present calibration. Check the meter and try again.") : T("Stopped: the output or the input voltage changed. Nothing was saved.");
        fn_para(c, lb, X0 + pad, FN_ROW_TITLE + 14, FN_COL_FULL - 2 * pad, s, FN_TEXT, FN_ZONE1, 6, 0);
        keys(c, a);
        return;
    }
    fn_tile(c, X0, FN_ROW_TITLE, FN_COL_FULL, 84, FN_ZONE1);
    fn_text(c, lb, X0 + pad, FN_ROW_TITLE + 10, j->state == CALJ_ENTRY ? T("Meter shows") : T("Wait"), FN_TEXT2, FN_ZONE1, FN_LEFT);
    if (j->state == CALJ_ENTRY) { fn_fmt_fixed(&n, j->entry, f->ints, f->frac, 1); in_work(&n, a->digit); } else fn_fmt_dashes(&n, f->ints + f->frac, f->ints);
    n.unit = f->unit;
    fn_big(c, 0, X0 + FN_COL_FULL - pad, FN_ROW_TITLE + 32, &n, "mA", j->state == CALJ_ENTRY ? FN_TEXT : FN_TEXT_OFF, FN_TEXT2, FN_ZONE1, 0);
    fn_tile(c, X0, FN_ROW_TITLE + 88, FN_COL_FULL, 2 * c->z->row + 2 * FN_GAP, FN_ZONE1);
    for (int i = 0; i < 2; i++) {
        fn_row_t r;
        fn_row_init(&r, i ? T("This unit shows") : T("Set"));
        if (i) { if (j->state == CALJ_ENTRY) fn_fmt_fixed(&n, j->entry0, f->ints, f->frac, 1); else fn_fmt_dashes(&n, f->ints + f->frac, f->ints); n.unit = f->unit; }
        else if (a->cal_kind == CALJ_AMP || a->cal_kind == CALJ_MA) number(&n, j->plan[j->step].i_ma, 1, 3, "A");
        else number(&n, j->plan[j->step].v_mv / 10u, 2, 2, "V");
        r.num = &n; r.num_unit_w = (int16_t)fn_text_width(fn_li(c), "mA");
        fn_row(c, X0, FN_ROW_TITLE + 88 + FN_GAP + c->z->row * i, FN_COL_FULL, &r);
    }
    if (j->state == CALJ_SETTLE && j->n == 0) fn_text(c, lb, X0 + pad, FN_ROW_TITLE + 88 + 2 * c->z->row + 2 * FN_GAP + 8, d->cc ? T("Output is overloaded: check the wiring") : a->cal_kind == CALJ_AMP || a->cal_kind == CALJ_MA ? T("No current: is the ammeter connected?") : T("Waiting for the output"), FN_TEXT2, FN_BG, FN_LEFT);
    keys(c, a);
}

static void cells(fn_ctx *c, const app_t *a)
{
    const device_t *d = a->d;
    const fn_font_t *f = fn_li(c), *lb = fn_lb(c);
    const int hl = c->z->row, pad = c->z->pad, y0 = FN_ROW_TITLE, wc = 60, ht = N_PRESETS * hl + 2 * FN_GAP, xp = X0 + wc + FN_GAP, wp = FN_COL_FULL - wc - FN_GAP, xr = xp + wp - 12, xn = xr - 76;
    char name[3] = "M1";
    fn_numval v;
    head(c, a, T("Memory"), "");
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
    fn_label(c, lb, xn, y0 + FN_GAP, hl, T("Now"), FN_TEXT2, FN_ZONE1, FN_RIGHT, 0);
    fn_label(c, lb, xr, y0 + FN_GAP, hl, name, FN_TEXT, FN_ZONE1, FN_RIGHT, 0);
    for (int i = 0; i < 2; i++) {
        int y = y0 + FN_GAP + hl * (i + 1), frac = i ? 3 : 2, ints = i ? 1 : 2;
        const setpoints_t *m = &d->presets[a->cell];
        uint32_t now = i ? d->sp.i_ma : d->sp.v_mv / 10u, mem = i ? m->i_ma : m->v_mv / 10u;
        fn_numfmt nf;
        fn_label(c, lb, xp + pad, y, hl, i ? T("I set") : T("V set"), FN_TEXT2, FN_ZONE1, FN_LEFT, f);
        fn_numfmt_init(&nf, f, FN_TEXT2, FN_ZONE1);
        number(&v, now, ints, frac, 0); fn_num(c, &nf, xn, fn_ty(f, y, hl), &v);
        nf.col = now != mem || a->edit ? FN_TEXT : FN_TEXT2;
        number(&v, mem, ints, frac, i ? "A" : "V");
        if (a->edit && a->field == i) in_work(&v, a->digit);
        fn_num(c, &nf, xr, fn_ty(f, y, hl), &v);
    }
    for (int i = 0; i < 2; i++) {                                   /* the cell's own limits; dashes: the limit stays as it is */
        const limit_item_t it = i ? LIM_OCP : LIM_OVP;
        const int y = y0 + FN_GAP + hl * (i + 3), frac = i ? 3 : 2, ints = i ? 1 : 2;
        const uint16_t mem = i ? d->cell_lim[a->cell].ocp : d->cell_lim[a->cell].ovp;
        const bool edit = a->edit && a->field == EDIT_OVP + i;
        fn_numfmt nf;
        fn_label(c, lb, xp + pad, y, hl, lim_name[it], FN_TEXT2, FN_ZONE1, FN_LEFT, f);
        fn_numfmt_init(&nf, f, FN_TEXT2, FN_ZONE1);
        if (d->has_limits) { number(&v, limit_units(it, &d->limits), ints, frac, 0); fn_num(c, &nf, xn, fn_ty(f, y, hl), &v); }
        nf.col = mem || edit ? FN_TEXT : FN_TEXT2;
        if (mem || edit) number(&v, mem, ints, frac, lim_unit[it]); else { fn_fmt_dashes(&v, 4, ints); v.unit = lim_unit[it]; }
        if (edit) in_work(&v, a->digit);
        fn_num(c, &nf, xr, fn_ty(f, y, hl), &v);
    }
    fn_para(c, lb, xp + pad, y0 + FN_GAP + hl * 5 + 4, wp - 2 * pad, a->edit && a->field >= EDIT_OVP ? T("Zero: Load leaves it as it is.") : T("Nothing changes before Load."), FN_TEXT2, FN_ZONE1, 1, 0);
    keys(c, a);
    if (a->toast) {
        char t[32];
        out_t o;
        out_init(&o, t, sizeof t); out_str(&o, name); out_str(&o, T(": saved"));
        fn_toast(c, X0, FN_ROW_KEY_Y - 40, FN_COL_FULL, 36, t);
    }
}

void update_draw(fn_ctx *c, void *app)
{
    const app_t *a = app;
    ui_lang = a->d->out_set.lang;
    fn_fill(c, 0, 0, 320, 240, FN_ZONE1);
    fn_text(c, fn_tx(c), 16, 84, T("Installing the firmware"), FN_TEXT, FN_ZONE1, FN_LEFT);
    fn_para(c, fn_lb(c), 16, 112, 288, T("Do not unplug the cable"), FN_TEXT2, FN_ZONE1, 1, 0);
}

void app_draw(fn_ctx *c, void *app)
{
    const app_t *a = app;
    ui_lang = a->d->out_set.lang;
    switch (a->screen) {
    case SCR_MAIN: main_screen(c, a); break;
    case SCR_LIST: list(c, a); break;
    case SCR_CHOICE: choice(c, a); break;
    case SCR_CELLS: cells(c, a); break;
    case SCR_ASK: ask(c, a); break;
    case SCR_GRAPH: graph(c, a); break;
    case SCR_STATS: stats(c, a); break;
    case SCR_CHARGE: charge_screen(c, a); break;
    case SCR_PROGRAM: prog_screen(c, a); break;
    case SCR_CAL: cal_screen(c, a); break;
    default: screen_check(c, (void *)(uintptr_t)&a->check); break;
    }
}
