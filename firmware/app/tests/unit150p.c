/* DPS-150P: factory pages, current ranges, PD levels, saving, screens. unit150p DIR_FOR_PICTURES FLASH_IMAGE */
#include "common.h"
#include "device.h"
#include "app.h"
#include "range.h"
#include "fn_fonts.h"

static uint8_t rom[0x40000], sector[0x800];
static uint32_t pd;
static bool out_on; static int starts; static trip_t trip;
void hw_uid(uint32_t u[3]) { u[0] = 1; u[1] = 2; u[2] = 3; }
const uint8_t *hw_flash(uint32_t a) { return a >= SECTOR_ADDR && a < SECTOR_ADDR + 0x800 ? sector + (a - SECTOR_ADDR) : rom + (a - 0x08000000u); }
bool hw_sector_program(uint32_t off, const uint8_t *p, uint32_t n) { memcpy(sector + off, p, n); return true; }
bool hw_sector_write(const uint8_t *p, uint32_t n) { memset(sector, 0xFF, sizeof sector); memcpy(sector, p, n); return true; }
bool hw_bootloader_known(void) { return false; }
bool hw_updater_known(void) { return false; }
void hw_pd_request(uint32_t v) { pd = v; }
void hw_play(const note_t *n, int c, uint8_t v) { (void)n; (void)c; (void)v; }
static bool allow_on; bool hw_output_on(void) { starts++; return out_on = allow_on; }
void hw_output_off(void) { out_on = false; }
bool hw_output_is_on(void) { return out_on; }
static setpoints_t pw_sp; static calibration_t pw_cal;
void hw_power_set(setpoints_t s, const limits_t *l, const calibration_t *c) { (void)l; pw_sp = s; pw_cal = *c; }
trip_t hw_trip(void) { return trip; }
void hw_trip_clear(void) { trip.fault = 0; }
static range_t flr; void hw_range_floor(range_t r) { flr = r; }
static bool pc; bool hw_usb_host(void) { return pc; }

static device_t d;
static void ask(const char *q, const char *want)
{
    char t[256]; out_t o;
    out_init(&o, t, sizeof t); device_line(&d, q, strlen(q), &o);
    CHECK(!strcmp(t, want), "%s -> '%s', expected '%s'", q, t, want);
}
static bool near(float a, float b, float e) { return fabsf(a - b) <= e; }

/* -DUNIT_EXTRA='"file.h"' adds your own checks: the header defines t_extra(). */
#ifdef UNIT_EXTRA
#include UNIT_EXTRA
#endif
static void t_stock(const uint8_t *page)
{
    static uint8_t p[STOCK_PAGE_LEN];
    stock_settings_t s;
    memcpy(p, page, sizeof p);
    CHECK(stock_parse(p, sizeof p, &s) == STOCK_OK, "device pages parse");
    CHECK(s.limits.ovp_v == 30 && near(s.limits.ocp_a, 5.1f, 1e-6f) && s.limits.opp_w == 150 && s.limits.otp_c == 80 && near(s.limits.lvp_v, 4.8f, 1e-6f), "limits");
    CHECK(s.v_set == 3 && near(s.i_set, 0.02f, 1e-6f) && s.presets[5].v == 5 && s.presets[5].i == 1, "setpoint and presets");
#ifdef UNIT_EXTRA
    t_extra(s);
#endif

    CHECK(stock_parse(p, 400, &s) == STOCK_TOO_SHORT, "too short");
    memset(p + 0x800, 0xFF, 0x190); CHECK(stock_parse(p, sizeof p, &s) == STOCK_OK && s.limits.ovp_v == 30 && s.i_set == 1, "empty settings page: calibration is kept");
    p[0] = 0xFF; p[1] = 0xFF; memset(p + 4 + 34 * 4, 0xFF, 16); CHECK(stock_parse(p, sizeof p, &s) == STOCK_OK && fabsf(s.cal.i_ma.k - 0.0196121f) < 1e-6f && s.cal.i_ua.d == 0, "low ranges not marked valid: the main calibration is kept");
    p[2] = 0; CHECK(stock_parse(p, sizeof p, &s) >= 0, "main calibration not marked valid"); memcpy(p, page, sizeof p);
    float nan = NAN; memcpy(p + 0x24, &nan, 4); CHECK(stock_parse(p, sizeof p, &s) >= 0, "NaN in the calibration");
    memset(p, 0xFF, sizeof p); CHECK(stock_parse(p, sizeof p, &s) >= 0, "erased page");
    for (int i = 0; i < 200000; i++) { memcpy(p, page, sizeof p); for (int k = 0; k < 3; k++) p[(k & 1 ? 0x800 : 0) + rnd() % 160] ^= (uint8_t)(1u << rnd() % 8); stock_parse(p, sizeof p, &s); }
}

static void t_range(void)
{
    CHECK(range_next(RANGE_A, .0401f) == RANGE_A && range_next(RANGE_A, .0399f) == RANGE_MA, "A down");
    CHECK(range_next(RANGE_MA, .000401f) == RANGE_MA && range_next(RANGE_MA, .000399f) == RANGE_UA && range_next(RANGE_A, 0) == RANGE_MA, "mA down, one range at a time");
    CHECK(range_next(RANGE_MA, .0599f) == RANGE_MA && range_next(RANGE_MA, .0601f) == RANGE_A && range_next(RANGE_UA, .00059f) == RANGE_UA && range_next(RANGE_UA, .00061f) == RANGE_A, "up");
    for (int r = 0; r < 3; r++) CHECK(range_next((range_t)r, NAN) == RANGE_A, "NaN");
    /* a steady current does not make the range flip back and forth */
    for (float i = 1e-6f; i < 6; i *= 1.01f) for (int r0 = 0; r0 < 3; r0++) {
        range_t r = (range_t)r0; for (int k = 0; k < 4; k++) r = range_next(r, i);
        CHECK(range_next(r, i) == r, "range flips at %g", (double)i);
    }
    /* the same values as the factory firmware computes */
    CHECK(ocp_ref_steps(0) == 49 && ocp_ref_steps(1) == 147 && ocp_ref_steps(5) == 539 && ocp_ref_steps(5.1f) == 18000 && ocp_ref_steps(NAN) == 18000, "OCP reference");
}

static void t_device(const uint8_t *page)
{
    memset(sector, 0xFF, sizeof sector);
    device_load(&d, page, sector);
    CHECK(d.has_cal && d.has_limits && !d.cal_user && d.pd_volts == 28 && d.sp.v_mv == 3000 && d.sp.i_ma == 20, "load from flash");
    ask("*IDN?", "dps150c,DPS-150P,000000010000000200000003," FW_VERSION "\n");
    ask("SYST:PD 20", ""); CHECK(pd == 20, "PD 20"); ask("SYST:PD 15", ""); CHECK(pd == 20, "15 V is not offered"); ask("SYST:ERR?", "-222,\"Data out of range\"\n");
    ask("SYST:BOOT", ""); CHECK(!d.boot_request, "no jump to the bootloader"); ask("SYST:ERR?", "-200,\"Execution error\"\n");
    ask("OUTP ON", ""); ask("SYST:ERR?;OUTP?", "-200,\"Execution error\";0\n");
    /* save and read back: the low-range coefficients are not lost */
    ask("VOLT 7;CURR 2;SYST:SAVE", ""); device_load(&d, page, sector);
    CHECK(d.sp.v_mv == 7000 && d.pd_volts == 20 && !d.cal_user && d.cal_now.i_ua.k > 1e-4f && d.cal_now.i_ma.k > .01f, "after saving");

    const calibration_t *c = &d.cal_now;
    float pin[PIN_COUNT] = { [PIN_VIN] = 20.0f / 12.0f, [PIN_VOUT] = (7 - c->v_meas.seg[1].d) / c->v_meas.seg[1].k, [PIN_TEMP] = 1.65f, [PIN_STATUS] = 3.3f };
    pin[PIN_UA] = (250e-6f - c->i_ua.d) / c->i_ua.k; pin[PIN_MA] = (20e-3f - c->i_ma.d) / c->i_ma.k; pin[PIN_IOUT] = (0.5f - c->i_meas.seg[0].d) / c->i_meas.seg[0].k;
    const float want[3] = { 250e-6f, 20e-3f, 0.5f };
    for (int r = 0; r < 3; r++) {
        for (int k = 0; k < 3; k++) pin[PIN_W_UA + k] = k == r;
        measurements_t m = meas_convert(pin, c, 7);
        CHECK(near(m.i_out, want[r], want[r] * 1e-4f) && near(m.v_in, 20, 1e-3f) && near(m.v_out, 7, 1e-3f), "range %d: %g", r, (double)m.i_out);
    }
    pin[PIN_W_UA] = 0; pin[PIN_W_MA] = .75f; pin[PIN_W_A] = .25f;      /* the range changed in the middle of the window */
    CHECK(near(meas_convert(pin, c, 7).i_out, .75f * .02f + .25f * .5f, 1e-5f), "weighted mean");
    for (int i = 0; i < 10; i++) device_measure(&d, pin, 1000u + 100u * (uint32_t)i);
    ask("CAL:VIN?", "20\n"); CHECK(vin_level(27.5f) == 3 && vin_level(15) == -1, "input levels");
}

static uint16_t lcd[320 * 240];
static void send(void *u, int x, int y, int w, int h, const uint16_t *px) { (void)u; for (int r = 0; r < h; r++) memcpy(&lcd[(y + r) * 320 + x], px + r * w, (size_t)w * 2); }
static void t_screen(const char *dir)
{
    static fn_ctx ui; static app_t app; static uint16_t strip[FN_STRIP_BYTES / 2]; static fn_op ops[360];
    fn_config cfg = { 320, 240, FN_CLASS_S, FN_DARK, strip, FN_STRIP_BYTES / 2, ops, 360, send, 0, { &fn_font_text15, &fn_font_text17, &fn_font_text20, &fn_font_num37, &fn_font_num46, &fn_font_num55 } };
    uint32_t t = 5000;
    CHECK(!fn_init(&ui, &cfg), "fn_init");
    const float ocp = d.limits.ocp_a;
    d.v_out = d.i_out = 0.0f;                           /* the output is off on these screens */
    app_init(&app, &d, t);
    for (int shot = 0; shot < 5; shot++) {
        input_t in = { 0, 0, 0, 0, t };
        if (shot == 0) { in.held = in.pressed = 1u << K_RUN; app_step(&app, &in); in = (input_t){ 0, 0, 1u << K_RUN, 0, t += 60 }; }
        if (shot == 1) { d.limits.ocp_a = 2.0f; trip = (trip_t){ .fault = FAULT_FAST_OCP }; }     /* at 5.1 A there is no hardware threshold */
        if (shot == 2) { d.limits.ocp_a = ocp; hw_trip_clear(); app_step(&app, &in); app.screen = SCR_LIST; app.page = PAGE_ABOUT; }
        if (shot == 3) { app.screen = SCR_MAIN; trip = (trip_t){ .fault = FAULT_CC_LOST }; }
        if (shot == 4) { hw_trip_clear(); app_step(&app, &in); app.screen = SCR_LIST; app.page = PAGE_SYSTEM; }
        app_step(&app, &in);
        if (shot == 0) CHECK(app.note && starts == 1 && !out_on, "RUN: the power stage refused");
        if (shot == 1 || shot == 3) CHECK(app.fault, "fault on the screen");
        fn_frame(&ui, app_draw, &app); CHECK(!ui.overflow && !ui.st_fallback, "screen %d", shot);
        char p[300]; snprintf(p, sizeof p, "%s/p150_%d.ppm", dir, shot); FILE *f = fopen(p, "wb"); if (!f) continue;
        fprintf(f, "P6 320 240 255\n");
        for (int k = 0; k < 320 * 240; k++) { unsigned v = lcd[k], r = v >> 11, g = v >> 5 & 63, b = v & 31; fputc((int)(r << 3 | r >> 2), f); fputc((int)(g << 2 | g >> 4), f); fputc((int)(b << 3 | b >> 2), f); }
        fclose(f); t += 100;
    }
}

/* Units on the screen follow the measuring range; graph, counters, SCPI */
static app_t app2; static fn_ctx u2;
static uint32_t now2 = 100000;
static void feed(float amps, int r, int n)
{
    const calibration_t *c = &d.cal_now;
    float pin[PIN_COUNT] = { [PIN_VIN] = 28.0f / 12.0f, [PIN_VOUT] = (5 - c->v_meas.seg[0].d) / c->v_meas.seg[0].k, [PIN_TEMP] = 1.65f, [PIN_STATUS] = 3.3f };
    pin[PIN_UA] = (amps - c->i_ua.d) / c->i_ua.k; pin[PIN_MA] = (amps - c->i_ma.d) / c->i_ma.k; pin[PIN_IOUT] = (amps - c->i_meas.seg[0].d) / c->i_meas.seg[0].k;
    pin[PIN_W_UA + r] = 1.0f;
    while (n--) { now2 += 100; device_measure(&d, pin, now2); input_t in = { 0, 0, 0, 0, now2 }; app_step(&app2, &in); }
}
#include "shottest.h"
#include "langtest.h"
static void draw_to(const char *dir, const char *name)
{
    static uint16_t full[320 * 240];
    fn_update(&u2, app_draw, &app2); memcpy(full, lcd, sizeof lcd); fn_frame(&u2, app_draw, &app2);
    CHECK(!memcmp(full, lcd, sizeof lcd) && !u2.overflow && !u2.st_fallback, "picture %s", name);
    shot_check(&u2, &app2, lcd);
    char p[300]; snprintf(p, sizeof p, "%s/p150_%s.ppm", dir, name); FILE *f = fopen(p, "wb"); if (!f) return;
    fprintf(f, "P6 320 240 255\n");
    for (int k = 0; k < 320 * 240; k++) { unsigned v = lcd[k], r = v >> 11, g = v >> 5 & 63, b = v & 31; fputc((int)(r << 3 | r >> 2), f); fputc((int)(g << 2 | g >> 4), f); fputc((int)(b << 3 | b >> 2), f); }
    fclose(f);
}
static const char *shot_dir;
static void draw_shot(const char *name) { draw_to(shot_dir, name); }
static void shot(const char *dir, const char *name) { shot_dir = dir; IN_RUSSIAN(&d, &app2, name, draw_shot); }
static void t_view(const char *dir)
{
    static uint16_t strip[FN_STRIP_BYTES / 2]; static fn_op ops[360];
    fn_config cfg = { 320, 240, FN_CLASS_S, FN_DARK, strip, FN_STRIP_BYTES / 2, ops, 360, send, 0, { &fn_font_text15, &fn_font_text17, &fn_font_text20, &fn_font_num37, &fn_font_num46, &fn_font_num55 } };
    CHECK(!fn_init(&u2, &cfg), "fn_init");
    trip.fault = 0; d.sp = (setpoints_t){ 5000, 1000 }; d.ah = d.wh = 0; d.on_ms = 0; out_on = true;
    app_init(&app2, &d, now2); fn_frame(&u2, app_draw, &app2);
    const fn_calm *i = &app2.calm[1], *p = &app2.calm[2];
    feed(.5f, RANGE_A, 60); CHECK(app2.i_view == RANGE_A && abs(i->shown - 500) <= 1 && abs(p->shown - 250) <= 1, "A"); shot(dir, "a");
    feed(12.34e-3f, RANGE_MA, 4); CHECK(app2.i_view == RANGE_A && abs(i->shown - 12) <= 1, "still A: %d", i->shown);
    feed(12.34e-3f, RANGE_MA, 1); CHECK(app2.i_view == RANGE_MA && abs(i->shown - 1234) <= 1 && app2.p_view == 1 && abs(p->shown - 6170) <= 6, "mA: %d %d", i->shown, p->shown); feed(12.34e-3f, RANGE_MA, 60); shot(dir, "ma");
    feed(123.4e-6f, RANGE_UA, 5); CHECK(app2.i_view == RANGE_UA && abs(i->shown - 1234) <= 1 && app2.p_view == 0 && abs(p->shown - 617) <= 1, "uA: %d %d", i->shown, p->shown); feed(123.4e-6f, RANGE_UA, 60);
    d.ah = 0.0123456; d.wh = 0.4567; shot(dir, "ua");
    ask("MEAS:CURR?", "0.0001234\n");
    feed(654e-6f, RANGE_UA, 20); CHECK(i->shown >= 6530, "top of uA"); feed(64.6e-3f, RANGE_MA, 20); CHECK(abs(i->shown - 6460) <= 2, "top of mA");
    feed(1.5f, RANGE_A, 1); CHECK(app2.i_view == RANGE_A && abs(i->shown - 1500) <= 2, "up at once");
    feed(5.1f, RANGE_A, 20); d.v_out = 30; app2.p_view = 5; app2.calm[2].shown = 1530; app2.calm[0].shown = 3000; d.ah = 12.3456; d.wh = 99.995; shot(dir, "max");
    for (int k = 0; k < 6; k++) { feed(1e-3f, RANGE_MA, 1); feed(100e-6f, RANGE_UA, 4); } CHECK(app2.i_view != RANGE_UA, "the unit does not flicker");
    /* graph: 20 uA sleep current, with the output off at the start, then mA and A */
    app_init(&app2, &d, now2); app2.screen = SCR_GRAPH; out_on = false; feed(0, RANGE_A, 100); out_on = true;
    for (int k = 0; k < 10; k++) { feed(20e-6f, RANGE_UA, 70); feed(35e-6f, RANGE_UA, 30); }
    CHECK(app2.graph.top[1] == 1, "uA scale %d", app2.graph.top[1]); shot(dir, "graph_ua");
    feed(8e-3f, RANGE_MA, 200); CHECK(app2.graph.top[1] == 5, "mA scale %d", app2.graph.top[1]); shot(dir, "graph_ma");
    feed(2e-3f, RANGE_A, 20); CHECK(app2.graph.top[1] == 5, "in the A range the scale is never finer than 20 mA");
    feed(5.1f, RANGE_A, 100); CHECK(app2.graph.top[1] == 9, "A scale %d", app2.graph.top[1]); app2.graph.cursor = true; app2.graph.back = 60; shot(dir, "graph_a");
    out_on = false;
    /* PD voltage from the menu: each level is requested from the source, saved, and restored after a restart */
    static const uint32_t lv[4] = { 9, 12, 20, 28 };
    app_init(&app2, &d, now2); feed(0, RANGE_A, 2);
    for (int k = 0; k < 4; k++) {
        app2.screen = SCR_LIST; app2.page = PAGE_SYSTEM; app2.focus[PAGE_SYSTEM] = SET_PD; app2.first = SET_PD - 3;
        if (k == 3) shot(dir, "pd_row");
        for (int press = 0; press < 2; press++) {
            input_t in = { 1u << K_SWAP, 1u << K_SWAP, 0, 0, now2 += 20 }; app_step(&app2, &in);
            in = (input_t){ 0, 0, 1u << K_SWAP, 0, now2 += 60 }; app_step(&app2, &in);
            if (!press) { CHECK(app2.screen == SCR_CHOICE, "PD choice screen"); in = (input_t){ 0, 0, 0, k - app2.option, now2 += 20 }; app_step(&app2, &in); if (k == 3) shot(dir, "pd_choice"); }
        }
        CHECK(d.pd_volts == lv[k] && pd == lv[k], "PD %u: %u %u", lv[k], d.pd_volts, pd);
        device_save(&d); device_load(&d, hw_flash(STOCK_PAGE_ADDR), sector); CHECK(d.pd_volts == lv[k], "PD after a restart");
    }
}

/* Model: current `amps`, true zero offsets uA/mA; range_next picks the range, down to the lowest one allowed */
static range_t rng = RANGE_A;
static void live(float amps, float zu, float zm, int n)
{
    const calibration_t *c = &d.cal;
    while (n--) {
        device_apply(&d);
        const float vs = setpoint_volts(d.sp); const linear_t *vm = &c->v_meas.seg[vs < c->v_meas.t1 ? 0 : vs < c->v_meas.t2 ? 1 : 2];
        float pin[PIN_COUNT] = { [PIN_VIN] = 20.0f / 12.0f, [PIN_VOUT] = ((out_on ? vs : 0.0f) - vm->d) / vm->k, [PIN_TEMP] = 1.65f, [PIN_STATUS] = 3.3f };
        rng = out_on ? range_next(rng, amps) : RANGE_A; if (rng < flr) rng = flr;
        pin[PIN_UA] = (amps + zu - c->i_ua.d) / c->i_ua.k; pin[PIN_MA] = (amps + zm - c->i_ma.d) / c->i_ma.k; pin[PIN_IOUT] = (amps - c->i_meas.seg[0].d) / c->i_meas.seg[0].k;
        pin[PIN_W_UA + rng] = 1.0f;
        now2 += 100; device_measure(&d, pin, now2); input_t in = { 0, 0, 0, 0, now2 }; app_step(&app2, &in); device_poll(&d, now2, false);
    }
}
static void press(int k, bool longp)
{
    input_t in = { 1u << k, 1u << k, 0, 0, now2 += 20 }; app_step(&app2, &in);
    for (int i = 0; longp && i < 90; i++) { in = (input_t){ 1u << k, 0, 0, 0, now2 += 10 }; app_step(&app2, &in); }
    in = (input_t){ 0, 0, 1u << k, 0, now2 += 60 }; app_step(&app2, &in);
}
static void pick(int item, int option)
{
    app2.asleep = false; app2.active_at = now2;             /* the screen may have gone to sleep meanwhile */
    app2.screen = SCR_LIST; app2.page = PAGE_SYSTEM; app2.focus[PAGE_SYSTEM] = (uint8_t)item; app2.first = (uint8_t)(item - 4);
    press(K_SWAP, false); CHECK(app2.screen == SCR_CHOICE, "choice screen");
    input_t in = { 0, 0, 0, option - app2.option, now2 += 20 }; app_step(&app2, &in);
}
static void t_new(const char *dir)
{
    const uint8_t *page = hw_flash(STOCK_PAGE_ADDR);
    memset(sector, 0xFF, sizeof sector); device_load(&d, page, sector); app_init(&app2, &d, now2); trip.fault = 0; out_on = false; live(0, 0, 0, 10);
    CHECK(battery_mah[d.extra.battery] == 1000, "default battery");
    /* A range only */
    pick(SET_RANGE, 1); shot(dir, "range"); press(K_HOME, false); CHECK(!d.a_only, "Back cancels");
    pick(SET_RANGE, 1); press(K_SWAP, false); live(0, 0, 0, 5); CHECK(d.a_only && flr == RANGE_A && !d.light, "A range only");
    device_load(&d, page, sector); CHECK(d.a_only && !d.light, "A range only after a restart"); d.light = true; device_save(&d); device_load(&d, page, sector); CHECK(d.a_only && d.light, "kept together with the theme"); d.light = d.a_only = false;
    /* current zero: refused while the output is off */
    pick(SET_ZERO, 1); press(K_SWAP, false); CHECK(app2.note && d.zero == ZERO_IDLE, "zero refused with the output off"); shot(dir, "zero_off"); live(0, 0, 0, 30);
    /* with offsets of 3 uA and 0.08 mA */
    out_on = true; app2.screen = SCR_MAIN; live(0, 3e-6f, 80e-6f, 20); CHECK(fabsf(d.i_out - 3e-6f) < 2e-7f, "the offset shows %g", (double)d.i_out);
    pick(SET_ZERO, 1); press(K_SWAP, false); CHECK(d.zero == ZERO_UA && app2.screen == SCR_MAIN, "zeroing runs"); live(0, 3e-6f, 80e-6f, 5); shot(dir, "zeroing"); live(0, 3e-6f, 80e-6f, 25);
    CHECK(d.zero == ZERO_IDLE && !strcmp(app2.note_text, "Current zero is set") && near(d.extra.zero_ua, 3e-6f, 2e-8f) && near(d.extra.zero_ma, 80e-6f, 1e-6f), "zero: %g %g", (double)d.extra.zero_ua, (double)d.extra.zero_ma);
    live(100e-6f, 3e-6f, 80e-6f, 20); CHECK(near(d.i_out, 100e-6f, 1e-7f), "uA after zeroing %g", (double)d.i_out);
    live(10e-3f, 3e-6f, 80e-6f, 20); CHECK(d.i_range == RANGE_MA && near(d.i_out, 10e-3f, 2e-6f), "mA after zeroing %g", (double)d.i_out);
    CHECK(d.save_pending, "the save waits for switch-off"); out_on = false; live(0, 0, 0, 3); CHECK(!d.save_pending, "saved");
    extra_t keep = d.extra; device_load(&d, page, sector); CHECK(!memcmp(&keep, &d.extra, sizeof keep), "zero after a restart");
    sector[EXTRA_OFFSET + 5] ^= 1; device_load(&d, page, sector); CHECK(d.extra.zero_ua == 0 && d.has_cal, "corrupted block"); sector[EXTRA_OFFSET + 5] ^= 1; device_load(&d, page, sector);
    /* a load is connected; the output is switched off half-way: the old zero is kept */
    out_on = true; live(50e-6f, 3e-6f, 80e-6f, 20); pick(SET_ZERO, 1); press(K_SWAP, false); live(50e-6f, 3e-6f, 80e-6f, 10); CHECK(!strcmp(app2.note_text, "Zero failed: load connected?") && !memcmp(&keep, &d.extra, sizeof keep), "load connected"); shot(dir, "zero_fail");
    pick(SET_ZERO, 1); press(K_SWAP, false); live(5e-3f, 0, 0, 60); CHECK(d.zero == ZERO_IDLE && !memcmp(&keep, &d.extra, sizeof keep), "mA: time limit");
    pick(SET_ZERO, 1); press(K_SWAP, false); live(0, 3e-6f, 80e-6f, 5); out_on = false; live(0, 0, 0, 5); CHECK(d.zero == ZERO_IDLE && !memcmp(&keep, &d.extra, sizeof keep), "output switched off");
    pick(SET_ZERO, 0); press(K_SWAP, false); CHECK(d.extra.zero_ua == 0 && d.extra.zero_ma == 0, "Factory");
    /* statistics: sleep 20 uA for 0.9 s, active 30 mA for 0.1 s, 100 times, plus 1 s of holding the key; the 2 A start-up is not counted */
    live(0, 0, 0, 3); app2.screen = SCR_MAIN; press(K_HOME, true); CHECK(!d.has_min && d.on_ms == 0, "Zero"); press(K_M, true); CHECK(app2.screen == SCR_STATS, "Stats"); shot(dir, "stats_empty");
    out_on = true; live(2, 0, 0, 3); live(20e-6f, 0, 0, 20); press(K_HOME, true); CHECK(app2.screen == SCR_STATS && !d.has_max, "Zero in the statistics");
    for (int k = 0; k < 100; k++) { live(20e-6f, 0, 0, 9); live(30e-3f, 0, 0, 1); }
    double avg = d.ah * 3.6e6 / d.on_ms;
    CHECK(near(d.i_min, 20e-6f, 2e-7f) && d.min_range == RANGE_UA && near(d.i_max, 30e-3f, 1e-4f) && fabs(avg - 2.989e-3) < 5e-6, "min %g avg %g max %g", (double)d.i_min, avg, (double)d.i_max);
    d.extra.battery = 0; press(K_RIGHT, false); press(K_RIGHT, false); press(K_RIGHT, false); CHECK(battery_mah[d.extra.battery] == 220, "battery"); shot(dir, "stats");
    d.ah = 5e-6 * d.on_ms / 3.6e6; d.extra.battery = 17; d.i_max = 5.1f; d.max_range = RANGE_A; shot(dir, "stats_years"); d.extra.battery = 0; d.ah = 5.1 * d.on_ms / 3.6e6; shot(dir, "stats_short");
    /* commands: range, stream, calibration of the low ranges */
    d.a_only = false; d.i_max = 0; app2.screen = SCR_MAIN;
    ask("SENS:CURR:RANG?", "AUTO\n"); ask("SENS:CURR:RANG A;:SENS:CURR:RANG?", "A\n"); live(1e-3f, 0, 0, 10); ask("MEAS:CURR:RANG?", "A\n"); ask("SENS:CURR:RANG AUTO", ""); live(50e-6f, 0, 0, 10); ask("MEAS:CURR:RANG?", "UA\n");
    ask("SENS:CURR:RANG MA", ""); ask("SYST:ERR?", "-104,\"Data type error\"\n");
    ask("MEAS:STRE?", "0\n"); ask("MEAS:STRE ON", ""); ask("MEAS:STRE?", "1\n");
    { char t[100], w[100]; out_t o; out_init(&o, t, sizeof t); device_stream(&d, &o); snprintf(w, sizeof w, "DATA,%u,%.3f,%.7f,UA,CV\n", d.meas_at, (double)d.v_out, (double)d.i_out); CHECK(!strcmp(t, w), "%s", t); }
    char iua[40]; snprintf(iua, sizeof iua, "%.6f,%.6f\n", (double)(d.cal_now.i_ua.k * 1e6f), (double)(d.cal_now.i_ua.d * 1e6f));
    ask("CAL:IUA?", iua); d.extra.zero_ua = 1e-6f; ask("CAL:IUA 200,-0.5", ""); ask("CAL:IUA?", "200.000000,-0.500000\n"); CHECK(d.extra.zero_ua == 0, "zero is cleared"); ask("CAL:SOUR?", "USER\n");
    ask("CAL:IMA 5,0", ""); ask("SYST:ERR?", "-222,\"Data out of range\"\n"); ask("CAL:IMA 20,0.01", ""); ask("CAL:IMA?", "20.000002,0.010000\n");
    out_on = false; ask("CAL:SAVE", ""); device_load(&d, page, sector); ask("CAL:IUA?", "200.000000,-0.500000\n"); ask("CAL:IMA?", "20.000002,0.010000\n"); ask("CAL:RES", ""); ask("CAL:SOUR?", "STOCK\n"); device_load(&d, page, sector); ask("CAL:IUA?", iua);
    /* PC ground */
    live(0, 0, 0, 3); pc = out_on = true; live(1, 0, 0, 60); CHECK(!app2.note, "no note in the A range: %s", app2.note_text); live(1e-3f, 0, 0, 12); CHECK(app2.note && !strcmp(app2.note_text, "PC ground: current may read low"), "PC ground note"); shot(dir, "ground"); live(1e-3f, 0, 0, 60); CHECK(!app2.note, "shown once"); pc = false;
    /* random key presses */
    uint32_t held = 0;
    for (int i = 0; i < 30000; i++) {
        uint32_t r = rnd() % 100, k = rnd() % 3 ? held : r < 40 ? 0 : 1u << rnd() % K_COUNT;
        input_t in = { k, k & ~held, held & ~k, rnd() % 6 ? 0 : (int)(rnd() % 9) - 4, now2 += 10 }; held = k;
        if (rnd() % 300 == 0) out_on = !out_on;
        app_step(&app2, &in); if (i % 10 == 0) live(uni(0, 1) < .5f ? 10e-6f : uni(0, .1f), 0, 0, 1);
        CHECK(d.extra.battery < BATTERY_COUNT && d.i_range <= RANGE_A, "values within limits");
        if (i % 20 == 0) { static uint16_t full[320 * 240]; fn_set_theme(&u2, d.light ? FN_LIGHT : FN_DARK); fn_update(&u2, app_draw, &app2); memcpy(full, lcd, sizeof lcd); fn_frame(&u2, app_draw, &app2); CHECK(!memcmp(full, lcd, sizeof lcd) && !u2.overflow && !u2.st_fallback, "random, screen %d", app2.screen); }
    }
}

#define pw_on out_on
#define now_cal now2
static const char *shots;
static void cal_shot(const char *name)
{
    static const char *const kind[4] = { "volt", "amp", "ma", "ua" }; char n[40]; snprintf(n, sizeof n, "cal_%s_%s", kind[d.job.kind], name);
    app2.screen = SCR_CAL; app2.cal_kind = d.job.kind; app2.digit = 3; app2.note = false; shot(shots, n);
}
#define CAL_PAGE hw_flash(STOCK_PAGE_ADDR)
#include "caltest.h"
static void t_cal(const char *dir)
{
    shots = dir; trip.fault = 0; out_on = pc = false; memset(sector, 0xFF, sizeof sector); device_load(&d, hw_flash(STOCK_PAGE_ADDR), sector); app_init(&app2, &d, now2); fn_set_theme(&u2, FN_DARK);
    allow_on = true; t_calibration(); allow_on = false;
    for (int k = 0; k <= CAL_RESTORE; k++) { char n[20]; d.job.state = CALJ_IDLE; app2.screen = SCR_CAL; app2.cal_kind = (uint8_t)k; snprintf(n, sizeof n, "cal_how%d", k); shot(dir, n); }
    pick(SET_CAL, 1); shot(dir, "cal_menu"); press(K_SWAP, false); CHECK(app2.screen == SCR_CAL && app2.cal_kind == CALJ_AMP, "calibration screen"); starts = 0; cal_tick(CALJ_VOLT, 1); press(K_SWAP, true); CHECK(starts == 1 && !caljob_active(&d.job) && app2.note, "the power stage refused"); press(K_HOME, false); CHECK(app2.screen == SCR_LIST, "Back");
}

#define AT_APP app2
#define AT_ON out_on
static const char *at_dir;
static void at_run(float a, int n) { live(a, 0, 0, n); }
static void at_key(int k) { press(k, false); }
static void at_start(void) { if (app2.note_stays) at_key(K_LEFT); app2.screen = SCR_MAIN; d.sp = (setpoints_t){ 5000, 2000 }; press(K_RUN, false); CHECK(out_on, "output is on"); }
static void at_stop(void) { out_on = false; live(0, 0, 0, 2); }
static void at_pick(int item, int k, bool ok) { pick(item, 0); while (app2.option != k) { input_t in = { 0, 0, 0, app2.option < k ? 1 : -1, ++now2 }; app_step(&app2, &in); } press(ok ? K_SWAP : K_HOME, false); app2.screen = SCR_MAIN; }
static void at_shot(const char *n) { shot(at_dir, n); }
static void at_menu(void) { d.extra.off_time = 6; app2.screen = SCR_LIST; app2.page = PAGE_SYSTEM; app2.focus[PAGE_SYSTEM] = SET_OFF_CHARGE; app2.first = SET_OFF_CHARGE - 3; at_shot("auto_menu"); d.extra.off_time = 0; pick(SET_OFF_TIME, 9); at_shot("auto_choice"); press(K_HOME, false); app2.screen = SCR_MAIN; }
static void at_reload(void) { CHECK(device_save(&d), "saved"); device_load(&d, hw_flash(STOCK_PAGE_ADDR), sector); app_init(&app2, &d, now2); }
static void at_trip(fault_t f) { out_on = false; trip = (trip_t){ .fault = (uint8_t)f }; }
#include "autotest.h"
#include "appflash.h"
static void t_autooff(const char *dir) { at_dir = dir; allow_on = true; trip.fault = 0; out_on = pc = false; memset(sector, 0xFF, sizeof sector); device_load(&d, hw_flash(STOCK_PAGE_ADDR), sector); app_init(&app2, &d, now2); at_menu(); t_auto(); t_pc(); allow_on = false; }

int main(int argc, char **argv)
{
    FILE *f = argc > 2 ? fopen(argv[2], "rb") : NULL;
    if (!f || fread(rom, 1, sizeof rom, f) != sizeof rom) { printf("need a 256 KB flash image\n"); return 1; }
    fclose(f);
    const uint8_t *page = hw_flash(STOCK_PAGE_ADDR);
    t_stock(page); t_range();
    starts = 0; t_device(page); starts = 0; t_screen(argv[1]); t_view(argv[1]); t_new(argv[1]); t_cal(argv[1]); t_autooff(argv[1]);
    if (lang_bad) return printf("Russian: %d texts to correct\n", lang_bad), 1;
    printf("DPS-150P, pages, ranges, commands, screens: OK, checks: %lu; largest screenshot %u KB\n", n_checks, shot_max / 1024);
    return 0;
}
