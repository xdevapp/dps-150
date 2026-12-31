#include "fnirsi.h"
#include <math.h>
#include <string.h>

enum { HOST = 0xF1, DEV = 0xF0, GET = 0xA1, BAUD = 0xB0, SET = 0xB1, SESSION = 0xC1 };
enum { R_VIN = 0xC0, R_VSET, R_ISET, R_MEAS, R_TEMP, R_PRESET, R_OVP = 0xD1, R_LVP = 0xD5, R_BRIGHT, R_VOLUME, R_METER, R_AH, R_WH, R_OUTPUT,
       R_FAULT, R_MODE, R_MODEL, R_HW, R_FW, R_VMAX = 0xE2, R_IMAX, R_ALL = 0xFF };
#define DUMP 139
#define PAYLOAD_MAX 16                      /* the longest request is 4 bytes of data */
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

static void get(const fnirsi_t *f, const device_t *d, uint8_t reg)
{
    uint8_t b[12];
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
        bool bad = (f->n > 1 && b[1] != GET && b[1] != SET && b[1] != SESSION && b[1] != BAUD) || (f->n > 3 && b[3] > PAYLOAD_MAX);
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
    if (!port) f->session = false;
    if (!f->session) return;
    uint8_t on = hw_output_is_on(), fault = fault_code(), cv = !d->cc;
    if (on != f->on) byte(f, R_OUTPUT, f->on = on, true);
    if (fault != f->fault) byte(f, R_FAULT, f->fault = fault, true);
    if (cv != f->cv) byte(f, R_MODE, f->cv = cv, true);
    if (now - f->tick < 500u) return;
    f->tick = now;
    uint8_t b[12];
    one(f, R_VIN, d->v_in, false);
    meas(b, d); frame(f, R_MEAS, b, 12, false);
    one(f, R_TEMP, d->temp_ok ? d->temp : NAN, false);
    one(f, R_VMAX, v_max(d), false); one(f, R_IMAX, I_MAX, false);
    if (on && f->metering) { one(f, R_AH, (float)d->ah, false); one(f, R_WH, (float)d->wh, false); }
}
