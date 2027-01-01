#include "fnirsi.h"
#include <math.h>
#include <string.h>

enum { HOST = 0xF1, DEV = 0xF0, GET = 0xA1, BAUD = 0xB0, SET = 0xB1, SESSION = 0xC1 };
enum { R_VIN = 0xC0, R_VSET, R_ISET, R_MEAS, R_TEMP, R_PRESET, R_OVP = 0xD1, R_LVP = 0xD5, R_BRIGHT, R_VOLUME, R_METER, R_AH, R_WH, R_OUTPUT,
       R_FAULT, R_MODE, R_MODEL, R_HW, R_FW, R_VMAX = 0xE2, R_IMAX, R_OWN = 0xE8, R_CELL, R_PROG, R_RUN, R_UPDATE, R_CHARGE, R_ALL = 0xFF };
#define DUMP 139
#define PAYLOAD_MAX 16                      /* the longest request of the factory protocol is 4 bytes of data */
#define START_DENIED 6                      /* after the values of program_start_t and charge_start_t: PC may turn output on is off */
#define START_BAD 7                         /* a charge with values out of range */
#define I_MAX 5.1f

static uint8_t *f32(uint8_t *p, float v) { if (isnan(v)) v = 0.0f; memcpy(p, &v, 4); return p + 4; }
static void frame(const fnirsi_t *f, uint8_t reg, const void *data, uint8_t n, bool must)
{
    uint8_t b[DUMP + 5] = { DEV, GET, reg, n }, sum = (uint8_t)(reg + n);
    memcpy(b + 4, data, n);
    for (int i = 0; i < n; i++) sum = (uint8_t)(sum + b[4 + i]);
    b[4 + n] = sum;
    f->send(b, n + 5u, must);
}
static void one(const fnirsi_t *f, uint8_t reg, float v, bool must) { uint8_t b[4]; f32(b, v); frame(f, reg, b, 4, must); }
static void byte(const fnirsi_t *f, uint8_t reg, uint8_t v, bool must) { frame(f, reg, &v, 1, must); }
static uint8_t fault_code(void) { uint8_t t = hw_trip().fault; return t > FAULT_LVP ? 6 : t; }      /* the PC knows codes 0..6 */
static uint8_t bright(const device_t *d) { return (uint8_t)((d->brightness * 10 + 7) / BRIGHTNESS_MAX); }   /* 1..10 there, 1..14 here */
static float v_max(const device_t *d) { return d->v_in > 0.2f ? d->v_in - 0.2f : 0.0f; }
static uint8_t *meas(uint8_t *p, const device_t *d) { return f32(f32(f32(p, d->v_out), d->i_out), d->v_out * d->i_out); }

static void dump(const fnirsi_t *f, const device_t *d)
{
    uint8_t b[DUMP], *p = b;
    p = f32(p, d->v_in); p = f32(p, setpoint_volts(d->sp)); p = f32(p, setpoint_amps(d->sp)); p = meas(p, d); p = f32(p, d->temp_ok ? d->temp : NAN);
    for (int i = 0; i < N_PRESETS; i++) { p = f32(p, setpoint_volts(d->presets[i])); p = f32(p, setpoint_amps(d->presets[i])); }
    for (int i = 0; i < LIM_COUNT; i++) p = f32(p, limit_get((limit_item_t)i, &d->limits));
    *p++ = bright(d); *p++ = d->sound.volume / 10; *p++ = f->metering;
    p = f32(p, (float)d->ah); p = f32(p, (float)d->wh);
    *p++ = hw_output_is_on(); *p++ = fault_code(); *p++ = !d->cc; *p++ = 1;
    p = f32(p, v_max(d)); p = f32(p, I_MAX);
    for (int i = 0; i < LIM_COUNT; i++) { limits_t top; limit_set_units((limit_item_t)i, &top, limit_format[i].max); p = f32(p, limit_get((limit_item_t)i, &top)); }
    frame(f, R_ALL, b, DUMP, true);
}

void fnirsi_update_reply(const fnirsi_t *f, uint8_t status) { byte(f, R_UPDATE, status, true); }

/* Registers of this firmware. Integers are little-endian, as in memory here */
_Static_assert(sizeof(prog_set_t) == 44 && sizeof(cell_lim_t) == 4, "layout of the registers");
/* running, output on in this step, step, steps; round, rounds (0: endless); ms left in the step; why the output is off; result of the last start */
static void run_state(const device_t *d, uint8_t start, uint8_t b[RUN_LEN])
{
    const prog_t *p = &d->prog;
    const uint16_t round[2] = { p->round, p->rounds };
    const uint32_t left = p->run && (int32_t)(p->due - d->now) > 0 ? p->due - d->now : 0;
    b[0] = p->run; b[1] = p->run && p->live; b[2] = p->at; b[3] = p->n;
    memcpy(b + 4, round, 4); memcpy(b + 8, &left, 4);
    b[12] = hw_output_is_on() ? 0 : d->why; b[13] = start;
}
/* state, result of the last start, constant voltage, seconds below the threshold; ms; mAh; target mV, mA; threshold mA; why the output is off; 0 */
static void charge_state(const device_t *d, uint8_t start, uint8_t b[CHARGE_LEN])
{
    const charge_t *c = &d->charge;
    const uint16_t set[3] = { (uint16_t)c->plan.sp.v_mv, (uint16_t)c->plan.sp.i_ma, (uint16_t)(c->plan.cut_a * 1000.0f + 0.5f) };
    b[0] = c->state == CHG_RUN && !hw_output_is_on() ? CHG_OFF : c->state;
    b[1] = start; b[2] = !d->cc; b[3] = (uint8_t)(c->low_ms / 1000u);
    memcpy(b + 4, &c->ms, 4); f32(b + 8, (float)(c->ah * 1000.0));
    memcpy(b + 12, set, 6);
    b[18] = hw_output_is_on() ? 0 : hw_trip().fault ? (uint8_t)(WHY_FAULT + hw_trip().fault) : d->why; b[19] = 0;
}
static void own(const fnirsi_t *f, const device_t *d)
{
    uint8_t b[4 + sizeof d->cell_lim + sizeof d->prog_set + RUN_LEN], *p = b;
    const uint16_t out[2] = { fuse_ms[d->out_set.fuse], ramp_ms[d->out_set.ramp] };
    memcpy(p, out, 4); p += 4;
    memcpy(p, d->cell_lim, sizeof d->cell_lim); p += sizeof d->cell_lim;
    memcpy(p, &d->prog_set, sizeof d->prog_set); p += sizeof d->prog_set;
    run_state(d, 0, p);
    frame(f, R_OWN, b, sizeof b, true);
}
static void own_set(const fnirsi_t *f, device_t *d, uint8_t reg, const uint8_t *p, uint8_t n)
{
    uint16_t v[2];
    if (reg == R_OWN && n == 4) {                                   /* fuse and soft start, ms: only the values of the menu */
        memcpy(v, p, 4);
        for (uint8_t k = 0; k < FUSE_COUNT; k++) if (fuse_ms[k] == v[0] && k != d->out_set.fuse) { d->out_set.fuse = k; d->cc_ms = 0; d->save_pending = true; }
        for (uint8_t k = 0; k < RAMP_COUNT; k++) if (ramp_ms[k] == v[1] && k != d->out_set.ramp) { d->out_set.ramp = k; d->save_pending = true; }
    } else if (reg == R_CELL && n == 5 && p[0] < N_PRESETS) {       /* limits of a cell */
        memcpy(v, p + 1, 4);
        if (v[0] > V_MAX_MV / 10u || v[1] > I_MAX_MA) return;
        d->cell_lim[p[0]] = (cell_lim_t){ v[0], v[1] }; d->save_pending = true;
    } else if (reg == R_CELL && n == 1 && p[0] < N_PRESETS) {       /* load a cell */
        if (!device_busy(d)) device_cell_load(d, p[0]);
    } else if (reg == R_PROG && n == sizeof(prog_set_t)) {
        prog_set_t s; memcpy(&s, p, sizeof s); memset(s.spare, 0, sizeof s.spare);
        if (!prog_set_ok(&s) || !memcmp(&s, &d->prog_set, sizeof s)) return;
        d->prog_set = s; d->save_pending = true;
    } else if (reg == R_RUN && n == 1) {                            /* start, stop; the answer comes at once */
        uint8_t b[RUN_LEN], r = 0;
        if (p[0] != 1) (void)device_output(d, false);
        else r = d->policy.usb_on ? (uint8_t)device_program_start(d) : START_DENIED;
        run_state(d, r, b); frame(f, R_RUN, b, RUN_LEN, true);
    } else if (reg == R_CHARGE && (n == 12 || n == 1)) {            /* start: mV, mA, threshold mA, minutes, u32 mAh; 0: stop */
        uint8_t b[CHARGE_LEN], r = 0;
        if (n == 1) { if (!p[0] && device_charging(d)) (void)device_output(d, false); }
        else {
            uint16_t s[4]; uint32_t mah; charge_plan_t plan;
            memcpy(s, p, 8); memcpy(&mah, p + 8, 4);
            r = !d->policy.usb_on ? START_DENIED : !charge_plan_custom(s[0], s[1], s[2], s[3], mah, &plan) ? START_BAD : (uint8_t)device_charge_start(d, &plan);
        }
        charge_state(d, r, b); frame(f, R_CHARGE, b, CHARGE_LEN, true);
    } else if (reg == R_UPDATE && n == 4 && !memcmp(p, "UPD1", 4)) {        /* the firmware stops and the updater starts: core/update.h */
        if (!hw_updater_known()) fnirsi_update_reply(f, UPDATER_NONE);
        else if (device_active(d) || caljob_active(&d->job)) fnirsi_update_reply(f, UPDATER_BUSY);
        else d->update_request = true;
    }
}

static void get(const fnirsi_t *f, const device_t *d, uint8_t reg)
{
    uint8_t b[CHARGE_LEN];
    if (reg >= R_PRESET && reg < R_OVP) { int k = reg - R_PRESET; one(f, reg, k & 1 ? setpoint_amps(d->presets[k / 2]) : setpoint_volts(d->presets[k / 2]), true); return; }
    if (reg >= R_OVP && reg <= R_LVP) { one(f, reg, limit_get((limit_item_t)(reg - R_OVP), &d->limits), true); return; }
    switch (reg) {
    case R_VIN: one(f, reg, d->v_in, true); break;
    case R_VSET: one(f, reg, setpoint_volts(d->sp), true); break;
    case R_ISET: one(f, reg, setpoint_amps(d->sp), true); break;
    case R_MEAS: meas(b, d); frame(f, reg, b, 12, true); break;
    case R_TEMP: one(f, reg, d->temp_ok ? d->temp : NAN, true); break;
    case R_BRIGHT: byte(f, reg, bright(d), true); break;
    case R_VOLUME: byte(f, reg, d->sound.volume / 10, true); break;
    case R_METER: byte(f, reg, f->metering, true); break;
    case R_AH: one(f, reg, (float)d->ah, true); break;
    case R_WH: one(f, reg, (float)d->wh, true); break;
    case R_OUTPUT: byte(f, reg, hw_output_is_on(), true); break;
    case R_FAULT: byte(f, reg, fault_code(), true); break;
    case R_MODE: byte(f, reg, !d->cc, true); break;
    case R_MODEL: frame(f, reg, MODEL_NAME, sizeof MODEL_NAME - 1, true); break;
    case R_HW: frame(f, reg, "V1.0", 4, true); break;
    case R_FW: frame(f, reg, FW_VERSION, sizeof FW_VERSION - 1, true); break;
    case R_VMAX: one(f, reg, v_max(d), true); break;
    case R_IMAX: one(f, reg, I_MAX, true); break;
    case R_OWN: own(f, d); break;
    case R_CHARGE: charge_state(d, 0, b); frame(f, reg, b, CHARGE_LEN, true); break;
    case R_ALL: dump(f, d); break;
    default: break;
    }
}

/* The same bounds and permissions as for SCPI; a value out of range is ignored, the PC sees the old one in the next reply */
static void set(fnirsi_t *f, device_t *d, uint8_t reg, const uint8_t *p, uint8_t n)
{
    if (reg <= R_LVP) {
        float v;
        if (n != 4 || reg < R_VSET) return;
        memcpy(&v, p, 4);
        if (!(v >= 0.0f)) return;                                   /* NaN too */
        bool amps = reg == R_ISET || (reg >= R_PRESET && reg < R_OVP && (reg - R_PRESET) & 1);
        if (reg < R_OVP && v > (amps ? I_MAX : 30.0f)) return;
        if (reg <= R_ISET && device_busy(d)) return;
        if (reg == R_VSET) d->sp = setpoints_from_float(v, setpoint_amps(d->sp));
        else if (reg == R_ISET) d->sp = setpoints_from_float(setpoint_volts(d->sp), v);
        else if (reg >= R_PRESET && reg < R_OVP) {
            setpoints_t *m = &d->presets[(reg - R_PRESET) / 2], was = *m;
            *m = amps ? setpoints_from_float(setpoint_volts(*m), v) : setpoints_from_float(v, setpoint_amps(*m));
            if (m->v_mv != was.v_mv || m->i_ma != was.i_ma) d->save_pending = true;
        } else if (reg >= R_OVP && d->has_limits) {
            limit_item_t it = (limit_item_t)(reg - R_OVP);
            uint32_t was = limit_units(it, &d->limits);
            d->lim_due = (cell_lim_t){ 0 };
            limit_set(it, &d->limits, v);
            if (limit_units(it, &d->limits) != was) d->save_pending = true;
        }
        return;
    }
    if (reg >= R_OWN) { own_set(f, d, reg, p, n); return; }
    if (n != 1) return;
    uint8_t v = p[0];
    switch (reg) {
    case R_BRIGHT: v = v < 1 ? 1 : v > 10 ? 10 : v; d->brightness = (uint8_t)((v * BRIGHTNESS_MAX + 5) / 10); d->save_pending = true; break;
    case R_VOLUME: d->sound.volume = (uint8_t)((v > 10 ? 10 : v) * 10); d->save_pending = true; break;
    case R_METER: f->metering = v == 1; if (f->metering) device_stats_reset(d); break;
    case R_OUTPUT: (void)device_output(d, v == 1); break;
    default: break;
    }
}

static void run(fnirsi_t *f, device_t *d, uint32_t now)
{
    const uint8_t cmd = f->buf[1], reg = f->buf[2], n = f->buf[3], *p = f->buf + 4;
    d->heard = true;
    if (reg == R_OWN) f->own = true;
    if (cmd == GET) get(f, d, reg);
    else if (cmd == SET) set(f, d, reg, p, n);
    else if (cmd == SESSION && n) {
        f->session = p[0] == 1;
        f->tick = now; f->on = f->fault = f->cv = 0xFF;             /* the state is sent at once */
    }                                                               /* BAUD: USB has no baud rate */
}

void fnirsi_init(fnirsi_t *f, void (*send)(const uint8_t *, uint32_t, bool)) { *f = (fnirsi_t){ .send = send, .metering = true }; }

bool fnirsi_feed(fnirsi_t *f, device_t *d, uint8_t c, uint32_t now)
{
    if (f->n && now - f->byte_at > 200u) f->n = 0;
    if (!f->n && c != HOST) return false;
    f->byte_at = now;
    f->buf[f->n++] = c;
    while (f->n) {
        const uint8_t *b = f->buf;
        bool bad = (f->n > 1 && b[1] != GET && b[1] != SET && b[1] != SESSION && b[1] != BAUD) || (f->n > 3 && b[3] > (b[1] == SET && b[2] == R_PROG ? sizeof(prog_set_t) : PAYLOAD_MAX));
        if (!bad) {
            if (f->n < 4 || f->n < b[3] + 5) return true;
            uint8_t sum = 0;
            for (int i = 2; i < b[3] + 4; i++) sum = (uint8_t)(sum + b[i]);
            if (sum == b[b[3] + 4]) { run(f, d, now); f->n = 0; return true; }
        }
        uint8_t k = 1;                                              /* not a frame: look for the next start inside it */
        while (k < f->n && b[k] != HOST) k++;
        f->n = (uint8_t)(f->n - k);
        memmove(f->buf, f->buf + k, f->n);
    }
    return true;
}

void fnirsi_poll(fnirsi_t *f, const device_t *d, bool port, uint32_t now)
{
    if (!port) f->session = f->own = false;
    if (!f->session) return;
    uint8_t on = hw_output_is_on(), fault = fault_code(), cv = !d->cc;
    if (on != f->on) byte(f, R_OUTPUT, f->on = on, true);
    if (fault != f->fault) byte(f, R_FAULT, f->fault = fault, true);
    if (cv != f->cv) byte(f, R_MODE, f->cv = cv, true);
    const bool due = now - f->tick >= 500u;
    if (f->own) {                                                   /* at every step, and with the readings while it runs */
        uint8_t r[RUN_LEN]; run_state(d, 0, r);
        const bool news = memcmp(r, f->run, 8) || r[12] != f->run[12];
        if (news || (due && d->prog.run)) { memcpy(f->run, r, RUN_LEN); frame(f, R_RUN, r, RUN_LEN, news); }
        uint8_t c[CHARGE_LEN]; charge_state(d, 0, c);
        const bool turn = c[0] != f->charge[0];
        if (turn || (due && c[0] == CHG_RUN)) { f->charge[0] = c[0]; frame(f, R_CHARGE, c, CHARGE_LEN, turn); }
    }
    if (!due) return;
    f->tick = now;
    uint8_t b[12];
    one(f, R_VIN, d->v_in, false);
    meas(b, d); frame(f, R_MEAS, b, 12, false);
    one(f, R_TEMP, d->temp_ok ? d->temp : NAN, false);
    one(f, R_VMAX, v_max(d), false); one(f, R_IMAX, I_MAX, false);
    if (on && f->metering) { one(f, R_AH, (float)d->ah, false); one(f, R_WH, (float)d->wh, false); }
}
