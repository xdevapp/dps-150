#include "device.h"
#include <math.h>
#include <string.h>

void device_load(device_t *d, const uint8_t *page, const uint8_t *sector)
{
    static const uint32_t common[N_PRESETS] = { 3300, 5000, 9000, 12000, 15000, 24000 };
    stock_settings_t st;
    config_t c;
    setpoints_t last;
    uint32_t free_off;
    *d = (device_t){ .pd_volts = PD_DEFAULT, .brightness = 10, .v_in = NAN, .v_out = NAN, .i_out = NAN, .auto_off_min = AUTO_OFF_DEFAULT_MIN,
                     .policy = policy_from_flags(0), .sound = sound_from_flags(0) };
    for (int i = 0; i < N_PRESETS; i++) d->presets[i] = (setpoints_t){ common[i], 1000 };
    d->extra = EXTRA_DEFAULT; d->charge_set = CHARGE_SET_DEFAULT; d->prog_set = PROG_SET_DEFAULT;
    if (stock_parse(page, STOCK_PAGE_LEN, &st) == STOCK_OK) {
        d->limits = st.limits; d->has_limits = true;
        d->cal = d->cal_stock = st.cal; d->has_cal = d->has_stock_cal = true;
        d->sp = setpoints_from_float(st.v_set, st.i_set);
        for (int i = 0; i < N_PRESETS; i++) d->presets[i] = setpoints_from_float(st.presets[i].v, st.presets[i].i);
    }
    if (config_load(sector, CONFIG_RECORD_LEN, &c) == CONFIG_OK) {
        d->cal = c.cal; d->has_cal = true;
#if HAS_RANGES
        d->cal.i_ua = d->cal_stock.i_ua; d->cal.i_ma = d->cal_stock.i_ma;      /* not in the main record, only in extra */
        d->a_only = ui_from_flags(c.flags) & UI_A_ONLY;
#endif
        if (!extra_load(sector + EXTRA_OFFSET, &d->extra)) d->extra = EXTRA_DEFAULT;
        if (!charge_set_load(sector + CHARGE_SET_OFFSET, &d->charge_set)) d->charge_set = CHARGE_SET_DEFAULT;
        if (!out_set_load(sector + OUT_SET_OFFSET, &d->out_set) || d->out_set.fuse >= FUSE_COUNT || d->out_set.ramp >= RAMP_COUNT || d->out_set.lang > 1) d->out_set = (out_set_t){ 0 };
        if (!cell_lim_load(sector + CELL_LIM_OFFSET, d->cell_lim)) memset(d->cell_lim, 0, sizeof d->cell_lim);
        if (!prog_set_load(sector + PROG_SET_OFFSET, &d->prog_set)) d->prog_set = PROG_SET_DEFAULT;
#if HAS_RANGES
        if (d->extra.i_ua.k > 0.0f) d->cal.i_ua = d->extra.i_ua;
        if (d->extra.i_ma.k > 0.0f) d->cal.i_ma = d->extra.i_ma;
#endif
        d->sp = c.setpoint;
        if (PD_IS_LEVEL(c.pd_volts)) d->pd_volts = c.pd_volts;
        if (c.has_limits) { d->limits = c.limits; d->has_limits = true; }
        if (c.brightness) d->brightness = c.brightness > BRIGHTNESS_MAX ? BRIGHTNESS_MAX : c.brightness;
        for (int i = 0; i < N_PRESETS && c.has_presets; i++) d->presets[i] = c.presets[i];
        for (int i = 0; i < VIN_LEVEL_COUNT; i++) { d->has_vin_cal[i] = c.has_vin_cal[i]; d->vin_cal[i] = c.vin_cal[i]; }
        d->auto_off_min = c.auto_off_min;
        d->policy = policy_from_flags(c.flags);
        d->sound = sound_from_flags(c.flags);
        d->flags = c.flags;
#if HAS_RANGES
        d->light = ui_from_flags(c.flags) & UI_LIGHT;
#else
        d->light = ui_from_flags(c.flags) == 1;
#endif
    }
    if (journal_scan(sector + JOURNAL_OFFSET, JOURNAL_END - JOURNAL_OFFSET, &last, &free_off)) d->sp = last;
    d->sp_stored = d->sp_seen = d->sp;
    d->ovp_for_mv = d->sp.v_mv;
    d->cal_level = d->level_next = -1;
    device_cal_update(d);
}

static bool cal_same(const calibration_t *a, const calibration_t *b)
{
    const linear_t *x, *y;
    for (int s = 0; s < 4; s++) {
        x = s == 0 ? a->v_meas.seg : s == 1 ? a->v_set.seg : s == 2 ? a->i_meas.seg : a->i_set.seg;
        y = s == 0 ? b->v_meas.seg : s == 1 ? b->v_set.seg : s == 2 ? b->i_meas.seg : b->i_set.seg;
        for (int i = 0; i < 3; i++) if (x[i].k != y[i].k || x[i].d != y[i].d) return false;
    }
    return true;
}
void device_cal_update(device_t *d)
{
    int l = d->cal_level;
    d->cal_now = l >= 0 && d->has_vin_cal[l] ? cal_with_volt(&d->cal, &d->vin_cal[l]) : d->cal;
#if HAS_RANGES
    d->cal_now.i_ua.d -= d->extra.zero_ua; d->cal_now.i_ma.d -= d->extra.zero_ma;
#endif
    d->cal_user = d->has_cal && !(d->has_stock_cal && cal_same(&d->cal, &d->cal_stock));
    for (int i = 0; i < VIN_LEVEL_COUNT; i++) if (d->has_vin_cal[i]) d->cal_user = true;
#if HAS_RANGES
    if (d->extra.i_ua.k > 0.0f || d->extra.i_ma.k > 0.0f) d->cal_user = true;
#endif
}
const uint16_t fuse_ms[FUSE_COUNT] = { 0, 200, 500, 1000, 3000 }, ramp_ms[RAMP_COUNT] = { 0, 500, 1000, 2000, 5000 };
static setpoints_t setpoint_now(const device_t *d)
{
    if (d->charge.state == CHG_RUN) return d->charge.plan.sp;
    if (caljob_active(&d->job)) return d->job.plan[d->job.step];
    if (d->prog.run) return (setpoints_t){ d->prog.step[d->prog.at].mv, d->prog.i_ma };
    setpoints_t s = d->sp;
    const uint32_t t = d->now - d->ramp_from, all = ramp_ms[d->out_set.ramp];
    if (d->ramping && t < all) s.v_mv = s.v_mv * t / all;
    return s;
}
#define OVP_ABOVE 1.0f                              /* V over the setpoint after a raise */
static void ovp_cover(device_t *d, float v);
void device_ovp_follow(device_t *d)
{
    if (!caljob_active(&d->job)) ovp_cover(d, setpoint_volts(d->sp));
}
static void ovp_cover(device_t *d, float v)
{
    float was = d->limits.ovp_v;
    if (!d->has_limits || was >= v + 0.1f) return;
    limit_set(LIM_OVP, &d->limits, v + OVP_ABOVE);  /* clamped to 30 V */
    if (d->limits.ovp_v > was) d->ovp_moved = d->save_pending = true; else d->limits.ovp_v = was;
}
static void power_apply(device_t *d);
void device_apply(device_t *d)
{
    if (device_charging(d)) d->sp = d->charge.plan.sp;              /* nothing changes the setpoint of a charge, and it is still there afterwards */
    /* only when the voltage changes: an OVP deliberately set below it later stays as it is until the next turn-on */
    if (d->sp.v_mv != d->ovp_for_mv) { d->ovp_for_mv = d->sp.v_mv; device_ovp_follow(d); }
#if HAS_RANGES
    if (caljob_active(&d->job)) hw_range_floor(d->job.kind == CALJ_MA ? RANGE_MA : d->job.kind == CALJ_UA ? RANGE_UA : RANGE_A);
    else hw_range_floor(d->zero == ZERO_UA ? RANGE_UA : d->zero == ZERO_MA ? RANGE_MA : d->a_only ? RANGE_A : RANGE_UA);
#endif
    if (!hw_output_is_on() || d->now - d->ramp_from >= ramp_ms[d->out_set.ramp]) d->ramping = false;
    power_apply(d);
}
static void power_apply(device_t *d)
{
    if (!d->has_cal || !d->has_limits) return;
    limits_t l = device_charging(d) ? charge_limits(&d->charge.plan, &d->limits) : d->limits;
    hw_power_set(setpoint_now(d), &l, &d->cal_now);
}
bool device_on(device_t *d)
{
    if (d->prog.run) return false;                  /* it switches the output itself */
    if (hw_output_is_on()) return true;
    device_apply(d);
    d->ramp_from = d->now;
    d->ramping = d->out_set.ramp != 0;
    power_apply(d);                                 /* before the turn-on: the output starts with this voltage */
    if (hw_output_on()) return true;
    d->ramping = false;
    return false;
}
bool device_charging(device_t *d)
{
    if (d->charge.state == CHG_RUN && !hw_output_is_on()) d->charge.state = CHG_OFF;
    return d->charge.state == CHG_RUN;
}
charge_start_t device_charge_start(device_t *d, const charge_plan_t *p)
{
    const float v = setpoint_volts(p->sp);
    if (device_active(d) || caljob_active(&d->job)) return CHARGE_BUSY;
    if (!d->has_cal || !d->has_limits || !d->measured) return CHARGE_NO_CAL;
    if (!(d->v_in >= v + 0.3f)) return CHARGE_LOW_INPUT;            /* also when the battery alone powers the device */
    if (!(d->v_out <= v + 0.15f)) return CHARGE_BATTERY_HIGH;       /* the output shows the battery even when it is off: wrong type chosen */
    d->sp = p->sp;
    device_stats_reset(d);
    charge_begin(&d->charge, p);
    limits_t l = charge_limits(p, &d->limits);
    hw_power_set(p->sp, &l, &d->cal_now);                           /* before the turn-on: the output starts with these */
    if (hw_output_on()) return CHARGE_OK;
    d->charge.state = CHG_IDLE;
    return CHARGE_NO_START;
}

bool device_active(const device_t *d) { return hw_output_is_on() || d->prog.run; }
bool device_busy(device_t *d) { return device_charging(d) || d->prog.run; }

static bool program_enter(device_t *d)              /* the output as the present step wants it */
{
    prog_t *p = &d->prog;
    p->live = p->step[p->at].mv != 0;
    if (!p->live) { if (hw_output_is_on()) d->why = AUTO_PROGRAM; hw_output_off(); return true; }
    power_apply(d);                                 /* before the turn-on */
    if (hw_output_on()) return true;
    p->run = false;
    return false;
}
program_start_t device_program_start(device_t *d)
{
    if (device_active(d) || caljob_active(&d->job)) return PROGRAM_BUSY;
    if (!d->has_cal || !d->has_limits || !d->measured) return PROGRAM_NO_CAL;
    if (!prog_begin(&d->prog, &d->prog_set, d->sp, d->now)) return PROGRAM_EMPTY;
    const float top = (float)prog_top_mv(&d->prog) / 1000.0f;
    if (!(d->v_in >= top + 0.1f)) { d->prog.run = false; return PROGRAM_LOW_INPUT; }
    ovp_cover(d, top);
    device_auto_restart(d);
    return program_enter(d) ? PROGRAM_OK : PROGRAM_NO_START;
}
static void why_fault(device_t *d);
static void program_poll(device_t *d)
{
    prog_t *p = &d->prog;
    if (!p->run) return;
    if (p->live && !hw_output_is_on()) { p->run = false; why_fault(d); return; }     /* a protection has turned it off */
    prog_event_t e = prog_tick(p, d->now);
    if (e == PROG_WAIT) return;
    if (e == PROG_END) device_off(d, AUTO_PROGRAM);
    else if (program_enter(d)) return;
    d->why = d->off_reason = e == PROG_END ? AUTO_PROGRAM : AUTO_NO_START;
}

static void lim_feed(device_t *d)
{
    const cell_lim_t c = d->lim_due;
    const float ovp = (float)c.ovp / 100.0f, ocp = (float)c.ocp / 1000.0f;
    if (!c.ovp && !c.ocp) return;
    /* the output falls at 50 V/s: a limit set at once would trip on the way down */
    if (hw_output_is_on() && d->now - d->lim_at < 2000u && ((c.ovp && !(d->v_out <= ovp - 0.1f)) || (c.ocp && !(d->i_out <= ocp - 0.02f)))) return;
    if (c.ovp) limit_set(LIM_OVP, &d->limits, ovp);
    if (c.ocp) limit_set(LIM_OCP, &d->limits, ocp);
    d->lim_due = (cell_lim_t){ 0 };
    d->save_pending = true;
    device_ovp_follow(d);
}
void device_cell_load(device_t *d, int k)
{
    d->sp = d->presets[k];
    d->lim_due = d->has_limits ? d->cell_lim[k] : (cell_lim_t){ 0 };
    d->lim_at = d->now;
    if (!hw_output_is_on()) lim_feed(d);
}

#if HAS_RANGES
bool device_zero_start(device_t *d, uint32_t now)
{
    if (!hw_output_is_on() || !d->has_cal) return false;
    d->zero = ZERO_UA; d->zero_n = 0; d->zero_sum = 0.0f; d->zero_at = now;
    return true;
}
void device_zero_clear(device_t *d) { d->zero = ZERO_IDLE; d->extra.zero_ua = d->extra.zero_ma = 0.0f; device_cal_update(d); d->save_pending = true; }

/* 3 measurements to settle and 10 to average in each range. The offset is taken relative to the factory zero. */
static void zero_feed(device_t *d, const float pin[PIN_COUNT], uint32_t now)
{
    bool ua = d->zero == ZERO_UA;
    if (d->zero != ZERO_UA && d->zero != ZERO_MA) return;
    if (!hw_output_is_on() || now - d->zero_at > 5000u) { d->zero = ZERO_FAILED; return; }
    if (pin[ua ? PIN_W_UA : PIN_W_MA] < 0.999f) { d->zero_n = 0; d->zero_sum = 0.0f; return; }
    if (++d->zero_n <= 3) return;
    const linear_t *l = ua ? &d->cal.i_ua : &d->cal.i_ma;
    float a = pin[ua ? PIN_UA : PIN_MA] * l->k + l->d, max = ua ? ZERO_MAX_UA : ZERO_MAX_MA;
    if (!(a >= -max && a <= max)) { d->zero = ZERO_FAILED; return; }
    d->zero_sum += a;
    if (d->zero_n < 13) return;
    a = d->zero_sum / 10.0f;
    d->zero_n = 0; d->zero_sum = 0.0f;
    if (ua) { d->zero_got = a; d->zero = ZERO_MA; return; }
    d->extra.zero_ua = d->zero_got; d->extra.zero_ma = a;
    d->zero = ZERO_DONE; d->save_pending = true;
    device_cal_update(d);
}
#endif

void device_stats_reset(device_t *d) { d->ah = d->wh = 0; d->on_ms = 0; d->has_min = d->has_max = false; }
#if HAS_RANGES
#define MARK_RANGE(x) d->x = d->i_range
#else
#define MARK_RANGE(x) (void)0
#endif
static void stats_feed(device_t *d)
{
    if (!d->on || d->ramping) { d->stat_skip = 5; return; }
    if (d->stat_skip) { d->stat_skip--; return; }       /* 0.5 s after turn-on and soft start: the capacitors are charging */
    if (!d->has_max || d->i_out > d->i_max) { d->i_max = d->i_out; d->has_max = true; MARK_RANGE(max_range); }
#if HAS_RANGES
    /* a small current measured in a coarse range is not a minimum: the range has not narrowed in time */
    if (!d->a_only && range_next((range_t)d->i_range, d->i_out) < d->i_range) return;
#endif
    if (!d->has_min || d->i_out < d->i_min) { d->i_min = d->i_out; d->has_min = true; MARK_RANGE(min_range); }
}

#if HAS_RANGES
_Static_assert(offsetof(device_t, a_only) == 59, "tests/emulate.py");
#endif
#define STATUS_CV 2.8f                              /* PB1: above is constant voltage, below is constant current */
void device_off(device_t *d, uint8_t why)
{
    if (device_active(d)) d->why = why;
    d->prog.run = false;
    hw_output_off();
    (void)device_charging(d);                       /* OFF;ON in one go must not continue the charge */
}
static void why_fault(device_t *d)
{
    trip_t t = hw_trip();
    if (t.fault && !hw_output_is_on()) d->why = (uint8_t)(WHY_FAULT + t.fault);
}
static const char *reason(device_t *d)
{
    static const char *const name[] = { "NONE", "TIME", "CHARGE", "CURRENT", "LINK", "FUSE", "PROGRAM", "FAIL", "KEY", "PC", "CAL", "BATTERY", "?", "OVP", "OCP", "OPP", "OTP", "LVP", "HANG", "FAST", "CC" };
    _Static_assert(sizeof name / sizeof *name == WHY_FAULT + FAULT_CC_LOST + 1, "reasons");
    if (hw_output_is_on()) return "ON";
    why_fault(d);
    return name[d->why];
}
/* The PC promised to keep talking: if it goes silent, switch off. Fires once, then has to be set again; otherwise it would also switch off an output turned on with the key */
static void link_feed(device_t *d, uint32_t now)
{
    if (d->heard) { d->heard = false; d->link_at = now; return; }
    if (!d->link_s || now - d->link_at < d->link_s * 1000u) return;
    d->link_s = 0;
    if (!device_active(d)) return;
    device_off(d, AUTO_LINK);
    d->off_reason = AUTO_LINK;
}
void device_auto_restart(device_t *d) { d->off_ms = d->off_low_ms = d->cc_ms = 0; d->off_ah = 0; d->off_seen = 0; }
static void auto_feed(device_t *d, uint32_t dt)
{
    if (!d->on || caljob_active(&d->job) || d->charge.state == CHG_RUN) { device_auto_restart(d); return; }     /* a charge has its own stops */
    d->off_ms += dt;
    d->off_ah += (double)d->i_out * (double)dt / 3600000.0;
    bool low = d->i_out < d->off_limit.amps;
    if (d->off_seen < AUTO_ARM) d->off_seen = low ? 0 : (uint8_t)(d->off_seen + 1);
    d->off_low_ms = low && d->off_seen >= AUTO_ARM ? d->off_low_ms + dt : 0;
    d->cc_ms = d->cc ? d->cc_ms + dt : 0;
    const uint32_t fuse = fuse_ms[d->out_set.fuse];
    auto_off_t r = fuse && d->cc_ms >= fuse ? AUTO_FUSE : d->prog.run ? AUTO_NONE : d->off_limit.ms &&      /* a program has its own clock */
        d->off_ms >= d->off_limit.ms ? AUTO_TIME
        : d->off_limit.ah > 0.0f && d->off_ah >= (double)d->off_limit.ah ? AUTO_CHARGE
        : d->off_limit.amps > 0.0f && d->off_low_ms >= AUTO_LOW_MS ? AUTO_CURRENT : AUTO_NONE;
    if (r == AUTO_NONE) { if (d->prog.run) { d->off_ms = d->off_low_ms = 0; d->off_ah = 0; } return; }
    device_off(d, (uint8_t)r);
    d->off_reason = (uint8_t)r;
    device_auto_restart(d);
}

void device_measure(device_t *d, const float pin[PIN_COUNT], uint32_t now)
{
    uint32_t dt = d->measured ? now - d->meas_at : 0;
    measurements_t m = meas_convert(pin, d->has_cal ? &d->cal_now : NULL, setpoint_volts(setpoint_now(d)));
    d->meas_at = now; d->measured = true;
    if (hw_output_is_on() && !d->on) d->on_event = true;
    d->on = hw_output_is_on();
    why_fault(d);
    d->cc = d->on && !(m.status_pin > STATUS_CV);
    d->v_in = m.v_in; d->v_out = m.has_out ? m.v_out : NAN; d->i_out = m.has_out ? m.i_out : NAN;
#if HAS_RANGES
    d->i_range = pin[PIN_W_A] > 0.0f ? RANGE_A : pin[PIN_W_MA] > 0.0f ? RANGE_MA : pin[PIN_W_UA] > 0.0f ? RANGE_UA : RANGE_A;    /* coarsest range used in the window */
#endif
    d->temp_ok = ntc_celsius(pin[PIN_TEMP], &d->temp);
    if (d->on && m.has_out) {
        double h = (double)dt / 3600000.0;
        d->on_ms += dt; d->ah += (double)m.i_out * h; d->wh += (double)meas_power(&m) * h;
    }
    if (m.has_out && !caljob_active(&d->job)) stats_feed(d);
    if (device_charging(d) && charge_feed(&d->charge, d->v_in, d->v_out, d->i_out, d->cc, dt) != CHG_RUN) device_off(d, WHY_CHARGE);
    if (m.has_out) auto_feed(d, dt);
    link_feed(d, now);
    lim_feed(d);
    if (d->job.state == CALJ_RESULT && d->job.kind == CALJ_VOLT && d->cal_level != d->job_level) d->job.state = CALJ_STOPPED;    /* the input level changed: the result would be saved to the wrong level */
    if (caljob_active(&d->job)) {
        if (!d->on || (d->job.kind == CALJ_VOLT && d->cal_level != d->job_level)) { device_off(d, WHY_CAL); d->job.state = CALJ_STOPPED; }
        else caljob_feed(&d->job, pin, d->cc, &d->cal_now);
    }
#if HAS_RANGES
    if (m.has_out) zero_feed(d, pin, now);
#endif
    /* calibration for the input level: after 0.5 s at the new level */
    int8_t l = (int8_t)vin_level(m.v_in);
    if (l != d->level_next) { d->level_next = l; d->level_count = 0; }
    else if (d->level_count < 5) d->level_count++;
    if (d->level_count >= 5 && l != d->cal_level) { d->cal_level = l; device_cal_update(d); }
}

#if HAS_RANGES
#define UI_WORD(d) (uint8_t)(((d)->light ? UI_LIGHT : 0u) | ((d)->a_only ? UI_A_ONLY : 0u))
#else
#define UI_WORD(d) (d)->light
#endif
#define SAVE_LEN (PROG_SET_OFFSET + PROG_SET_LEN)
bool device_save(device_t *d)
{
    static config_t c;
    static uint8_t rec[SAVE_LEN];
    if (device_active(d)) { d->save_pending = true; return false; }      /* erasing stalls the core: only with the output off */
    d->save_pending = false;
    if (!d->has_cal) return false;                  /* a record without calibration would be useless */
    c.cal = d->cal; c.setpoint = d->sp; c.pd_volts = d->pd_volts;
    c.flags = ui_to_flags(sound_to_flags(d->sound, policy_to_flags(d->policy, d->flags)), UI_WORD(d));
    c.has_presets = true;
    for (int i = 0; i < N_PRESETS; i++) c.presets[i] = d->presets[i];
    for (int i = 0; i < VIN_LEVEL_COUNT; i++) { c.has_vin_cal[i] = d->has_vin_cal[i]; c.vin_cal[i] = d->vin_cal[i]; }
    c.has_limits = d->has_limits; c.limits = d->limits;
    c.brightness = d->brightness; c.auto_off_min = d->auto_off_min;
    config_store(&c, rec);
    memset(rec + CONFIG_RECORD_LEN, 0xFF, EXTRA_OFFSET - CONFIG_RECORD_LEN);
    extra_store(&d->extra, rec + EXTRA_OFFSET);
    charge_set_store(&d->charge_set, rec + CHARGE_SET_OFFSET);
    out_set_store(&d->out_set, rec + OUT_SET_OFFSET);
    cell_lim_store(d->cell_lim, rec + CELL_LIM_OFFSET);
    prog_set_store(&d->prog_set, rec + PROG_SET_OFFSET);
    if (!hw_sector_write(rec, sizeof rec)) return false;
    d->sp_stored = d->sp;
    return true;
}

static bool same(setpoints_t a, setpoints_t b) { return a.v_mv == b.v_mv && a.i_ma == b.i_ma; }

void device_flush(device_t *d)
{
    if (d->save_pending) { device_save(d); return; }
    if (same(d->sp, d->sp_stored)) return;
    uint8_t e[JOURNAL_ENTRY];
    setpoints_t last;
    uint32_t off;
    journal_scan(hw_flash(SECTOR_ADDR + JOURNAL_OFFSET), JOURNAL_END - JOURNAL_OFFSET, &last, &off);
    journal_entry(d->sp, e);
    if (off && hw_sector_program(off, e, sizeof e)) d->sp_stored = d->sp;
    else { d->sp_stored = d->sp; device_save(d); }  /* journal full or write failed: save the whole record; no retries */
}

void device_poll(device_t *d, uint32_t now, bool busy)
{
    d->now = now;
    program_poll(d);
    if (!same(d->sp, d->sp_seen)) { d->sp_seen = d->sp; d->sp_changed_at = now; }
    if (busy) return;
    if (d->save_pending && device_active(d)) return;
    if (d->save_pending || now - d->sp_changed_at >= 2000u) device_flush(d);
}

static const linear_t *cal_segment(const calibration_t *c, uint8_t item, uint32_t seg)
{
    const segmented_t *s = item == CAL_VSET ? &c->v_set : item == CAL_VMEAS ? &c->v_meas : item == CAL_ISET ? &c->i_set : &c->i_meas;
    return &s->seg[seg];
}
static void set_segment(device_t *d, uint8_t item, uint32_t seg, linear_t x)
{
    linear_t *l = (linear_t *)(uintptr_t)cal_segment(&d->cal, item, seg);
    int lv = d->cal_level;
    if (lv >= 0 && (item == CAL_VSET || item == CAL_VMEAS)) {              /* voltage: for the present input level */
        volt_cal_t *v = &d->vin_cal[lv];
        for (int i = 0; i < 3 && !d->has_vin_cal[lv]; i++) { v->v_set[i] = d->cal.v_set.seg[i]; v->v_meas[i] = d->cal.v_meas.seg[i]; }
        d->has_vin_cal[lv] = true;
        l = item == CAL_VSET ? &v->v_set[seg] : &v->v_meas[seg];
    }
    *l = x;
    device_cal_update(d);
}

bool device_cal_start(device_t *d, cal_kind_t kind)
{
    if (device_active(d) || !d->has_cal || !d->has_limits || !d->measured) return false;
    if (!caljob_start(&d->job, kind, d->v_in, d->limits.ovp_v, d->limits.ocp_a)) return false;
    d->job_level = d->cal_level;
#if HAS_RANGES
    d->zero = ZERO_IDLE;
#endif
    device_apply(d);
    if (hw_output_on()) return true;
    d->job.state = CALJ_IDLE;
    return false;
}
void device_cal_next(device_t *d)
{
    caljob_next(&d->job, &d->cal_now);
    if (!caljob_active(&d->job)) device_off(d, WHY_CAL);
}
bool device_cal_end(device_t *d, bool save)
{
    caljob_t *j = &d->job;
    bool ok = save && j->state == CALJ_RESULT;
    device_off(d, WHY_CAL);
    j->state = CALJ_IDLE;
    if (!ok) return false;
#if HAS_RANGES
    if (j->kind == CALJ_MA) { d->cal.i_ma = d->extra.i_ma = j->meas[0]; d->extra.zero_ma = 0.0f; device_cal_update(d); return device_save(d); }
    if (j->kind == CALJ_UA) { d->cal.i_ua = d->extra.i_ua = j->meas[0]; d->extra.zero_ua = 0.0f; device_cal_update(d); return device_save(d); }
#endif
    bool volt = j->kind == CALJ_VOLT;
    for (uint32_t i = 0; i < 3; i++) {
        if (j->has_set[i]) set_segment(d, volt ? CAL_VSET : CAL_ISET, i, j->set[i]);
        if (j->has_meas[i]) set_segment(d, volt ? CAL_VMEAS : CAL_IMEAS, i, j->meas[i]);
    }
    return device_save(d);
}
bool device_cal_reset(device_t *d)
{
    if (device_active(d) || !d->has_stock_cal) return false;
    d->cal = d->cal_stock;
#if HAS_RANGES
    d->extra.i_ua = d->extra.i_ma = (linear_t){ 0 };
    device_zero_clear(d);
#endif
    for (int i = 0; i < VIN_LEVEL_COUNT; i++) d->has_vin_cal[i] = false;
    device_cal_update(d);
    return device_save(d);
}

static void put_pair(out_t *o, float a, float b, int frac) { out_float(o, a, frac); out_ch(o, ','); out_float(o, b, frac); }

static const char *const vin_name[VIN_LEVEL_COUNT] = { PD_LEVEL_NAMES };

static const char *range_name(const device_t *d)
{
#if HAS_RANGES
    return d->i_range == RANGE_UA ? "UA" : d->i_range == RANGE_MA ? "MA" : "A";
#else
    (void)d;
    return "A";
#endif
}
void device_stream(const device_t *d, out_t *o)
{
    out_str(o, "DATA,"); out_u32(o, d->meas_at); out_ch(o, ','); out_float(o, d->v_out, 3); out_ch(o, ',');
    out_float(o, d->i_out, CURR_DIGITS); out_ch(o, ','); out_str(o, range_name(d));
    out_str(o, !d->on ? ",OFF\n" : d->cc ? ",CC\n" : ",CV\n");
}

scpi_error_t device_output(device_t *d, bool on)
{
    if (!(on ? d->policy.usb_on : d->policy.usb_off)) return SCPI_PROTECTED;
    if (!on) { device_off(d, WHY_PC); return SCPI_OK; }
    if (d->prog.run) return SCPI_CONFLICT;
    if (!device_charging(d)) device_ovp_follow(d);
    if (!hw_output_is_on()) device_auto_restart(d); /* OFF;ON between two measurements also counts as a new turn-on */
    device_apply(d);                                /* "VOLT 3;OUTP ON" in one line, also with the output already on */
    return device_on(d) ? SCPI_OK : SCPI_EXECUTION;
}

static scpi_error_t run(device_t *d, const scpi_cmd_t *c, out_t *o)
{
    uint32_t uid[3];
    switch ((cmd_id_t)c->id) {
    case CMD_IDN:
        hw_uid(uid);
        out_str(o, "dps150c," MODEL_NAME ",");
        for (int i = 0; i < 3; i++) out_hex(o, uid[i], 8);
        out_str(o, "," FW_VERSION);
        break;
    case CMD_RESET: if (!d->policy.usb_off) return SCPI_PROTECTED; device_off(d, WHY_PC); break;
    case CMD_SET_VOLT: case CMD_SET_CURR: {
        bool v = c->id == CMD_SET_VOLT;
        if (device_busy(d)) return SCPI_CONFLICT;
        if (!(c->a >= 0.0f && c->a <= (v ? 30.0f : 5.1f))) return SCPI_OUT_OF_RANGE;
        d->sp = v ? setpoints_from_float(c->a, setpoint_amps(d->sp)) : setpoints_from_float(setpoint_volts(d->sp), c->a);
        break;
    }
    case CMD_GET_VOLT: out_float(o, setpoint_volts(d->sp), 3); break;
    case CMD_GET_CURR: out_float(o, setpoint_amps(d->sp), 3); break;
    case CMD_SET_OUTPUT:
        return device_output(d, c->u != 0);
    case CMD_GET_REASON: out_str(o, reason(d)); break;
    case CMD_SET_WATCHDOG: d->link_s = c->u; break;
    case CMD_GET_WATCHDOG: out_u32(o, d->link_s); break;
    case CMD_SET_AUTO:                              /* until power-off or until a choice in the menu; counting starts again */
        if (c->index == LIMIT_TIME) d->off_limit.ms = (uint32_t)(c->a * 1000.0f);
        else if (c->index == LIMIT_CHARGE) d->off_limit.ah = c->a / 1000.0f;
        else d->off_limit.amps = c->a;
        device_auto_restart(d);
        break;
    case CMD_GET_AUTO:
        if (c->index == LIMIT_TIME) out_float(o, (float)d->off_limit.ms / 1000.0f, 1);
        else if (c->index == LIMIT_CHARGE) out_float(o, d->off_limit.ah * 1000.0f, 3);
        else out_float(o, d->off_limit.amps, 6);
        break;
    case CMD_GET_STATS: {
        const float i[3] = { d->has_min ? d->i_min : NAN, d->on_ms ? (float)(d->ah * 3600000.0 / (double)d->on_ms) : NAN, d->has_max ? d->i_max : NAN };
        for (int k = 0; k < 3; k++) { out_float(o, i[k], HAS_RANGES ? 7 : 6); out_ch(o, ','); }
        out_float(o, (float)(d->ah * 1000.0), 5); out_ch(o, ','); out_float(o, (float)(d->wh * 1000.0), 5); out_ch(o, ','); out_float(o, (float)d->on_ms / 1000.0f, 1);
        break;
    }
    case CMD_SCREEN: d->shot_request = true; break;
    case CMD_RESET_STATS: device_stats_reset(d); break;
    case CMD_GET_OUTPUT: out_ch(o, hw_output_is_on() ? '1' : '0'); break;
    case CMD_GET_STREAM: out_ch(o, d->stream ? '1' : '0'); break;
    case CMD_SET_STREAM: d->stream = c->u != 0; break;
    case CMD_GET_MODE: out_str(o, !hw_output_is_on() ? "OFF" : d->cc ? "CC" : "CV"); break;
    case CMD_MEAS_VOLT: out_float(o, d->v_out, 3); break;
    case CMD_MEAS_CURR: out_float(o, d->i_out, CURR_DIGITS); break;
    case CMD_MEAS_POWER: out_float(o, d->v_out * d->i_out, POWER_DIGITS); break;
    case CMD_MEAS_VIN: out_float(o, d->v_in, 2); break;
    case CMD_MEAS_TEMP: out_float(o, d->temp_ok ? d->temp : NAN, 1); break;
    case CMD_MEAS_ALL:
        out_float(o, d->v_out, 3); out_ch(o, ','); out_float(o, d->i_out, CURR_DIGITS); out_ch(o, ',');
        out_float(o, d->v_in, 2); out_ch(o, ','); out_float(o, d->temp_ok ? d->temp : NAN, 1); break;
    case CMD_SET_PD: if (device_active(d)) return SCPI_CONFLICT; d->pd_volts = c->u; hw_pd_request(c->u); break;
    case CMD_GET_PD: out_u32(o, d->pd_volts); break;
    case CMD_GET_ERROR:
        out_i32(o, d->error); out_str(o, ",\"");
        out_str(o, d->error == SCPI_OK ? "No error" : scpi_message(d->error)); out_ch(o, '"');
        d->error = SCPI_OK;
        break;
    case CMD_BOOTLOADER: if (device_active(d)) return SCPI_CONFLICT; if (!hw_bootloader_known()) return SCPI_EXECUTION; d->boot_request = true; break;
    case CMD_READ_FLASH: {
        const uint8_t *p = hw_flash(c->u);
        for (uint32_t i = 0; i < READ_FLASH_LEN; i++) out_hex(o, p[i], 2);
        break;
    }
    case CMD_GET_CAL:
        if (d->has_cal) { const linear_t *l = cal_segment(&d->cal_now, c->index, c->u); put_pair(o, l->k, l->d, 6); }
        break;
    case CMD_GET_CAL_SOURCE: out_str(o, d->cal_user ? "USER" : "STOCK"); break;
    case CMD_GET_CAL_VIN: out_str(o, d->cal_level < 0 ? "0" : vin_name[d->cal_level]); break;
    case CMD_GET_CAL_VIN_STORED: {
        bool any = false;
        for (int i = 0; i < VIN_LEVEL_COUNT; i++) if (d->has_vin_cal[i]) { if (any) out_ch(o, ','); out_str(o, vin_name[i]); any = true; }
        if (!any) out_str(o, "NONE");
        break;
    }
    case CMD_SET_PERM: *(c->index == PERM_KEY_ON ? &d->policy.key_on : c->index == PERM_USB_ON ? &d->policy.usb_on : &d->policy.usb_off) = c->u != 0; break;
    case CMD_GET_PERM: out_u32(o, c->index == PERM_KEY_ON ? d->policy.key_on : c->index == PERM_USB_ON ? d->policy.usb_on : d->policy.usb_off); break;
    case CMD_BEEP: { note_t n = { (uint16_t)c->u, (uint16_t)c->u2 }; hw_play(&n, c->u ? 1 : 0, d->sound.volume); break; }
    case CMD_SET_BEEP_VOL: d->sound.volume = (uint8_t)c->u; break;
    case CMD_GET_BEEP_VOL: out_u32(o, d->sound.volume); break;
    case CMD_PLAY: hw_play(c->melody.notes, c->melody.len, d->sound.volume); break;
    case CMD_SET_PRESET: {
        setpoints_t *p = &d->presets[c->index];
        *p = setpoints_from_float(c->u & PRESET_HAS_V ? c->a : setpoint_volts(*p), c->u & PRESET_HAS_I ? c->b : setpoint_amps(*p));
        break;
    }
    case CMD_GET_PRESET: {
        setpoints_t p = d->presets[c->index];
        if (c->u == PRESET_HAS_V) out_float(o, setpoint_volts(p), 3);
        else if (c->u == PRESET_HAS_I) out_float(o, setpoint_amps(p), 3);
        else put_pair(o, setpoint_volts(p), setpoint_amps(p), 3);
        break;
    }
    case CMD_LOAD_PRESET: if (device_busy(d)) return SCPI_CONFLICT; device_cell_load(d, c->index); break;
    case CMD_SET_LIMIT: if (!d->has_limits) return SCPI_CONFLICT; d->lim_due = (cell_lim_t){ 0 }; limit_set((limit_item_t)c->index, &d->limits, c->a); break;
    case CMD_GET_LIMIT: if (d->has_limits) out_float(o, limit_get((limit_item_t)c->index, &d->limits), 3); break;
    case CMD_SAVE: case CMD_CAL_SAVE:
        if (device_active(d)) return SCPI_CONFLICT;
        return device_save(d) ? SCPI_OK : SCPI_EXECUTION;
    case CMD_SET_CAL: {
        if (!d->has_cal || caljob_active(&d->job)) return SCPI_CONFLICT;
        set_segment(d, c->index, c->u, (linear_t){ c->a, c->b });
        break;
    }
    case CMD_CAL_RESET:                             /* back to factory calibration; the other settings stay */
        if (device_active(d) || !d->has_stock_cal) return SCPI_CONFLICT;
        return device_cal_reset(d) ? SCPI_OK : SCPI_EXECUTION;
    case CMD_CLEAR_CAL_VIN:
        if (caljob_active(&d->job)) return SCPI_CONFLICT;
        for (int i = 0; i < VIN_LEVEL_COUNT; i++) d->has_vin_cal[i] = false;
        device_cal_update(d);
        break;
#if HAS_RANGES
    case CMD_SET_RANGE: d->a_only = c->u != 0; d->save_pending = true; break;
    case CMD_GET_RANGE: out_str(o, d->a_only ? "A" : "AUTO"); break;
    case CMD_MEAS_RANGE: out_str(o, range_name(d)); break;
    case CMD_GET_CAL_LOW: {
        const linear_t *l = c->index ? &d->cal.i_ma : &d->cal.i_ua;
        const float s = c->index ? 1e3f : 1e6f;
        if (d->has_cal) put_pair(o, l->k * s, l->d * s, 6);
        break;
    }
    case CMD_SET_CAL_LOW: {                         /* a new offset cancels the measured zero of this range */
        const float s = c->index ? 1e-3f : 1e-6f;
        const linear_t l = { c->a * s, c->b * s };
        if (!d->has_cal || caljob_active(&d->job)) return SCPI_CONFLICT;
        if (!low_range_ok(&l, c->index)) return SCPI_OUT_OF_RANGE;
        if (c->index) { d->cal.i_ma = d->extra.i_ma = l; d->extra.zero_ma = 0.0f; }
        else { d->cal.i_ua = d->extra.i_ua = l; d->extra.zero_ua = 0.0f; }
        device_cal_update(d);
        break;
    }
#endif
    /* The binary stream and the debug commands of opendps150 are not ported: MEAS:STReam is text here. */
    case CMD_SET_SEQ: case CMD_SET_DITHER: case CMD_SET_RAMP: case CMD_NONE: return SCPI_EXECUTION;
    }
    return SCPI_OK;
}

void device_line(device_t *d, const char *line, size_t len, out_t *o)
{
    static scpi_cmd_t c;                            /* 260 bytes of melody: kept off the stack */
    str_t rest = { line, len }, part;
    while (scpi_next(&rest, &part)) {
        d->heard = true;
        size_t start = o->n;
        if (start) out_ch(o, ';');
        size_t body = o->n;
        scpi_error_t e = scpi_parse(part, &c);
        if (e == SCPI_OK) e = run(d, &c, o);
        if (e != SCPI_OK) d->error = e;
        if (o->n == body) { o->n = start; o->p[start] = 0; }    /* no reply: no stray ';' */
    }
    if (o->n) out_ch(o, '\n');
}
