#include "screen_check.h"
#include "lang.h"
#include "fn_fonts.h"

enum { KEY_ICON_HOME = 0, KEY_ICON_SWAP = 4 };

static void row(fn_ctx *c, int y, const char *label, const char *value, const fn_numval *num, int unit_w)
{
    fn_row_t r;
    fn_row_init(&r, label);
    r.value = value; r.num = num; r.num_unit_w = (int16_t)unit_w;
    fn_row(c, FN_COL_X0, y, FN_COL_FULL, &r);
}

void screen_check(fn_ctx *c, void *state)
{
    static const char *const name[6] = { "", "M", "<", ">", "", "RUN" };
    const check_t *s = state;
    fn_numval n;
    const fn_font_t *f = fn_li(c);

    fn_title(c, T("Board check"), T("hold Home: exit"));
    for (int k = 0; k < 6; k++) {
        int x = 4 + 52 * k;
        fn_state st = s->held >> k & 1 ? FN_ST_PRESS : s->seen >> k & 1 ? FN_ST_ON : FN_ST_NORMAL;
        const fn_icon_t *ic = k == KEY_ICON_HOME ? &fn_icon_home : k == KEY_ICON_SWAP ? &fn_icon_swap : 0;
        fn_button(c, x, 36, k == 5 ? 52 : 48, 32, name[k], st, FN_BG, f);
        if (ic) fn_icon(c, ic, x + (48 - ic->w) / 2, 36 + (32 - ic->h) / 2, st == FN_ST_PRESS ? FN_ON_EDIT : FN_TEXT);
    }
    fn_tile(c, FN_COL_X0, 72, FN_COL_FULL, 120, FN_ZONE1);
    fn_fmt_fixed(&n, s->encoder, 5, 0, 1);
    n.neg = s->encoder < 0;
    fn_row_t r;
    fn_row_init(&r, T("Encoder"));
    r.num = &n; r.num_sign = 1;
    fn_row(c, FN_COL_X0, 72, FN_COL_FULL, &r);
    fn_fmt_fixed(&n, (int32_t)s->brightness, 2, 0, 1);
    row(c, 96, T("Brightness"), 0, &n, 0);
    fn_fmt_fixed(&n, s->v_set, 2, 2, 1); n.unit = "V";
    row(c, 120, T("Set voltage"), 0, &n, -1);
    fn_fmt_fixed(&n, s->i_set, 1, 3, 1); n.unit = "A";
    row(c, 144, T("Set current"), 0, &n, -1);
    row(c, 168, T("Calibration"), s->cal_user ? T("user") : s->page_ok ? T("factory") : T("none"), 0, 0);

    fn_chip(c, 4, 200, 100, 36, T("OFF"), FN_CHIP_INFO, 0);
    fn_chip(c, 108, 200, 100, 36, s->port ? T("USB: open") : "USB", s->port || s->usb ? FN_CHIP_OK : FN_CHIP_OFF, f);
    fn_fmt_fixed(&n, (int32_t)s->pd_volts, 2, 0, 1); n.unit = "V";
    fn_counter(c, 212, 200, 104, 36, "PD", &n, "V");
}
