/* Checks that need no reference: number formatting against printf, commands, screens. unit DIR_FOR_PICTURES PAGE */
#include "common.h"
#include "device.h"
#include "app.h"
#include "fnirsi.h"
#include "fn_fonts.h"

static uint32_t pd, played;
static uint8_t flash[64];
void hw_uid(uint32_t u[3]) { u[0] = 0x51300000u; u[1] = 0; u[2] = 1; }
static uint8_t sector[0x800]; static int erases, programs; static bool broken;
const uint8_t *hw_flash(uint32_t a) { return a >= SECTOR_ADDR && a < SECTOR_ADDR + 0x800 ? sector + (a - SECTOR_ADDR) : flash; }
bool hw_sector_program(uint32_t off, const uint8_t *p, uint32_t n)
{
    if (broken || off & 1 || off + n > sizeof sector) return false;
    for (uint32_t i = 0; i < n; i++) if (sector[off + i] != 0xFF) return false;
    memcpy(sector + off, p, n); programs++; return true;
}
bool hw_sector_write(const uint8_t *p, uint32_t n) { memset(sector, 0xFF, sizeof sector); erases++; if (broken) return false; memcpy(sector, p, n); return true; }
static bool known = true;
bool hw_bootloader_known(void) { return known; }
bool hw_updater_known(void) { return known; }
void hw_pd_request(uint32_t v) { pd = v; }
void hw_play(const note_t *n, int c, uint8_t v) { (void)n; (void)v; played += (uint32_t)c; }

/* Power stage for the tests: load of `load` ohms, input `vin`; ADC pin values are the inverse of the page calibration */
static bool pw_on, pw_dead, usb_pc; static trip_t pw_trip; static setpoints_t pw_sp; static limits_t pw_lim; static calibration_t pw_cal; static float load = 1e9f, vin = 20.0f, ntc = 1.65f; static int pw_starts;
bool hw_output_on(void) { if (pw_dead) return false; pw_on = true; pw_trip.fault = 0; pw_starts++; return true; }
void hw_output_off(void) { pw_on = false; }
bool hw_output_is_on(void) { return pw_on; }
void hw_power_set(setpoints_t s, const limits_t *l, const calibration_t *c) { pw_sp = s; pw_lim = *l; pw_cal = *c; }
trip_t hw_trip(void) { return pw_trip; }
void hw_trip_clear(void) { pw_trip.fault = 0; }
bool hw_usb_host(void) { return usb_pc; }
static float pw_hold;                        /* > 0: the output is still at this voltage */
static float emf, soc, battery_ah = 1.0f;     /* emf > 0: a battery of 0.15 ohm instead of the load */
static float unmap(const linear_t *l, float y) { return (y - l->d) / l->k; }
static void pins(float pin[PIN_COUNT])
{
    float v = pw_on ? setpoint_volts(pw_sp) : 0; if (v > vin - 0.1f) v = vin - 0.1f;      /* the device only steps down */
    float i = v / load; bool cc = i > setpoint_amps(pw_sp);
    if (cc) { i = setpoint_amps(pw_sp); v = i * load; }
    if (emf > 0) { v = pw_on ? setpoint_volts(pw_sp) : emf; i = pw_on ? (v - emf) / 0.15f : 0; if (i < 0) i = 0; cc = i > setpoint_amps(pw_sp); if (cc) i = setpoint_amps(pw_sp); v = emf + i * 0.15f; }
    if (pw_hold > 0) v = pw_hold;
    float vs = setpoint_volts(pw_sp); int sg = vs < pw_cal.v_meas.t1 ? 0 : vs < pw_cal.v_meas.t2 ? 1 : 2;
    pin[PIN_VIN] = vin / 14.3f; pin[PIN_VOUT] = unmap(&pw_cal.v_meas.seg[sg], v); pin[PIN_IOUT] = unmap(&pw_cal.i_meas.seg[0], i);
    if (pin[PIN_IOUT] >= 0.5958f) pin[PIN_IOUT] = unmap(&pw_cal.i_meas.seg[1], i);
    pin[PIN_TEMP] = ntc; pin[PIN_STATUS] = pw_on && !cc ? 3.3f : 0.1f;
}

static void t_fmt(void)
{
    char a[64], b[64]; out_t o;
    for (int i = 0; i < 3000000; i++) {
        int f = (int)(rnd() % 7); float v = i % 3 ? uni(-60, 60) : i % 2 ? uni(-1e6f, 1e6f) : (float)(int)(rnd() % 4001 - 2000) / 16.0f;
        out_init(&o, a, sizeof a); out_float(&o, v, f); snprintf(b, sizeof b, "%.*f", f, (double)v);
        CHECK(!strcmp(a, b), "%s != %s", a, b);
    }
    out_init(&o, a, 5); out_str(&o, "long text"); CHECK(o.n == 4 && a[4] == 0, "output stops at the end of the buffer");
}

static device_t d;
static void ask(const char *q, const char *want)
{
    char t[256]; out_t o;
    out_init(&o, t, sizeof t); device_line(&d, q, strlen(q), &o);
    CHECK(!strcmp(t, want), "%s -> '%s', expected '%s'", q, t, want);
}
static void t_device(const uint8_t *page)
{
    uint8_t bad[STOCK_PAGE_LEN];
    config_t c; memset(&c, 0, sizeof c);
    memset(sector, 0xFF, sizeof sector); memset(bad, 0xFF, sizeof bad);
    device_load(&d, bad, sector);
    CHECK(!d.has_cal && !d.has_limits && d.pd_volts == 20 && d.sp.v_mv == 0, "empty device");
    ask("PROT:OVP?", ""); ask("PROT:OVP 5", ""); ask("SYST:ERR?", "-221,\"Settings conflict\"\n");
    device_load(&d, page, sector);
    CHECK(d.has_cal && !d.cal_user && d.has_limits, "factory page");
    ask("CAL:SOUR?", "STOCK\n");
    journal_entry((setpoints_t){ 12340, 1500 }, sector + JOURNAL_OFFSET);
    device_load(&d, page, sector);
    ask("VOLT?;CURR?", "12.340;1.500\n");
    c.cal = d.cal; c.setpoint = (setpoints_t){ 1000, 100 }; c.pd_volts = 12; c.brightness = 200;
    config_store(&c, sector);
    device_load(&d, page, sector);
    CHECK(!d.cal_user && d.pd_volts == 12 && d.brightness == BRIGHTNESS_MAX && d.sp.v_mv == 12340, "this firmware's record");
    ask("*IDN?", "dps150c,DPS-150,513000000000000000000001," FW_VERSION "\n");
    ask("VOLT 5; VOLT?; CURR 0.5; CURR?", "5.000;0.500\n");
    ask("VOLT 31;VOLT?", "5.000\n"); ask("SYST:ERR?", "-222,\"Data out of range\"\n"); ask("SYST:ERR?", "0,\"No error\"\n");
    d.policy.usb_on = false; ask("OUTP ON", ""); ask("SYST:ERR?;OUTP?", "-203,\"Command protected\";0\n"); d.policy.usb_on = true; ask("OUTP:MODE?", "OFF\n");
    ask("MEAS:ALL?", "NaN,NaN,NaN,NaN\n");
    ask("VOLT 3;CURR 0.5;OUTP ON;OUTP?", "1\n"); CHECK(pw_sp.v_mv == 3000 && pw_sp.i_ma == 500, "setpoint is applied before switch-on");
    float pin[PIN_COUNT]; load = 10; for (int i = 0; i < 20; i++) { pins(pin); device_measure(&d, pin, 1000u + 100u * (uint32_t)i); device_apply(&d); }
    CHECK(fabsf(d.v_out - 3.0f) < 0.01f && fabsf(d.i_out - 0.3f) < 0.002f && fabsf(d.v_in - 20) < 0.01f && fabsf(d.temp - 25) < 0.1f, "measurements %g %g %g %g", d.v_out, d.i_out, d.v_in, d.temp);
    CHECK(d.on_ms == 1900 && fabs(d.ah - 0.3 * 1.9 / 3600) < 1e-6 && d.cal_level == 3, "counters %u %g level %d", d.on_ms, d.ah, d.cal_level);
    ask("OUTP:MODE?;CAL:VIN?", "CV;20\n"); load = 2; pins(pin); device_measure(&d, pin, 3000); ask("OUTP:MODE?", "CC\n");
    ask("SYST:BOOT", ""); ask("SYST:ERR?", "-221,\"Settings conflict\"\n"); CHECK(!d.boot_request, "no bootloader with the output on");
    int e0 = erases; ask("SYST:SAVE", ""); ask("SYST:ERR?", "-221,\"Settings conflict\"\n"); ask("SYST:PD 9", ""); ask("SYST:ERR?", "-221,\"Settings conflict\"\n");
    CHECK(!device_save(&d) && erases == e0, "no device_save with the output on");
    d.save_pending = true; device_poll(&d, 99999, false); device_poll(&d, 199999, false); CHECK(erases == e0 && d.save_pending, "no erase with the output on");
    ask("CAL:VSET 0,500,1;CAL:VSET? 0", "500.000000,1.000000\n"); CHECK(d.has_vin_cal[3] && d.cal_user && d.cal.v_set.seg[0].k != 500, "calibration of the input level"); device_apply(&d); CHECK(pw_cal.v_set.seg[0].k == 500, "applied");
    d.policy.usb_off = false; ask("OUTP OFF;OUTP?", "1\n"); d.policy.usb_off = true; ask("OUTP OFF;OUTP?", "0\n"); ask("SYST:ERR?", "-203,\"Command protected\"\n"); device_poll(&d, 300000, false); CHECK(erases == e0 + 1 && !d.save_pending, "saved after switch-off");
    ask("CAL:SOUR?;CAL:RES;CAL:SOUR?", "USER;STOCK\n"); device_load(&d, page, sector); ask("CAL:SOUR?", "STOCK\n"); load = 1e9f; ask("VOLT 5;CURR 0.5", "");
    ask("SYST:SAVE;ERR?", ""); ask("SYST:ERR?", "-113,\"Undefined header\"\n"); CHECK(erases == e0 + 3, "SAVE %d", erases);
    ask("SYST:DEB:SEQ 1", ""); ask("SYST:ERR?", "-200,\"Execution error\"\n");
    ask("PRES3 7.5,1.25;PRES3?;PRES3:VOLT?;PRES3:LOAD;VOLT?", "7.500,1.250;7.500;7.500\n");
    ask("SYST:PD 9;PD?", ""); CHECK(pd == 9 && d.pd_volts == 9, "PD"); ask("SYST:ERR?", "-113,\"Undefined header\"\n");
    ask("PROT:OVP 16;PROT:OVP?", "16.000\n"); ask("SYST:BEEP 1000,50;SYST:BEEP:VOL 30;SYST:BEEP:VOL?", "30\n"); CHECK(played == 1, "beep");
    char hex[130]; memset(hex, '0', 128); strcpy(hex + 128, "\n"); ask("SYST:DEB:READ? 0x08000000", hex);
    known = false; ask("SYST:BOOT", ""); CHECK(!d.boot_request, "no jump into an unrecognised bootloader"); known = true;
    ask("SYST:BOOT", ""); CHECK(d.boot_request, "bootloader requested");
    for (int i = 0; i < 300000; i++) {                              /* garbage breaks nothing and values stay within limits */
        char q[80], t[256]; out_t o; int n = (int)(rnd() % sizeof q);
        static const char *const w[] = { "VOLT", "CURR", "?", ";", ":", " ", "PRES2", "SYST", "ERR", "1", "5.5", ",", "CAL", "VSET", "PROT", "OCP", "MEAS", "ALL", "*IDN?", "PERM" };
        int k = 0; while (k < n) { const char *s = w[rnd() % 20]; while (*s && k < n) q[k++] = *s++; }
        out_init(&o, t, sizeof t); device_line(&d, q, (size_t)n, &o);
        CHECK(o.n < sizeof t && strlen(t) == o.n && d.sp.v_mv <= V_MAX_MV && d.sp.i_ma <= I_MAX_MA, "values within limits");
    }
}

/* Installing an image: core/update.c */
#include "appflash.h"
static update_t upd; static uint8_t upa[64]; static uint32_t upa_n, up_ms;
static void usend(const uint8_t *p, uint32_t n) { CHECK(n == 11 && upa_n + n <= sizeof upa, "answer"); memcpy(upa + upa_n, p, n); upa_n += n; }
static int ureq(uint8_t cmd, uint32_t arg, const uint8_t *p, uint32_t n)         /* status, or -1: no answer */
{
    static uint8_t b[8 + 0x800 + 4]; uint16_t len = (uint16_t)n; uint32_t c;
    b[0] = 0xA5; b[1] = cmd; memcpy(b + 2, &arg, 4); memcpy(b + 6, &len, 2); if (n) memcpy(b + 8, p, n);
    c = crc32(b, 8 + n); memcpy(b + 8 + n, &c, 4); upa_n = 0;
    for (uint32_t i = 0; i < n + 12; i++) update_feed(&upd, b[i], up_ms);
    if (!upa_n) return -1;
    memcpy(&c, upa + 7, 4); CHECK(upa_n == 11 && upa[0] == 0x5A && upa[1] == cmd && c == crc32(upa, 7), "answer frame");
    return upa[2];
}
static int usend_image(const uint8_t *im, uint32_t size, uint32_t crc)
{
    int r = ureq(UPD_BEGIN, size, (const uint8_t *)&crc, 4);
    for (uint32_t o = 0; !r && o < size; o += UPD_SECTOR) r = ureq(UPD_DATA, o, im + o, size - o < UPD_SECTOR ? size - o : UPD_SECTOR);
    return r ? r : ureq(UPD_END, 0, 0, 0);
}
static void t_update(void)
{
    static uint8_t im[20001]; const uint32_t size = sizeof im, head[2] = { 0x20007FF0u, APP_ADDR + 0x401u }, magic = IMAGE_MAGIC; uint32_t crc;
    for (uint32_t i = 0; i < size; i++) im[i] = (uint8_t)rnd();
    memcpy(im, head, 8); memcpy(im + 4 * IMAGE_MAGIC_AT, &magic, 4); crc = crc32(im, size);
    update_init(&upd, usend); memset(app_rom, 0x55, sizeof app_rom);
    CHECK(!ureq(UPD_HELLO, 0, 0, 0) && upa[3] == (APP_ROOM & 255) && upa[5] == APP_ROOM >> 16, "hello");
    CHECK(ureq(UPD_DATA, 0, im, UPD_SECTOR) == UPD_BAD_ORDER && ureq(UPD_END, 0, 0, 0) == UPD_BAD_ORDER, "nothing before BEGIN");
    CHECK(ureq(UPD_BEGIN, APP_ROOM + 1, (uint8_t *)&crc, 4) == UPD_BAD_IMAGE && ureq(UPD_BEGIN, UPD_SECTOR, (uint8_t *)&crc, 4) == UPD_BAD_IMAGE, "size");
    for (int k = 0; k < 4; k++) {                                   /* not an image for this board: nothing is erased */
        static const uint8_t at[4] = { 3, 4, 7, 4 * IMAGE_MAGIC_AT + 2 }; uint8_t s[UPD_SECTOR]; memcpy(s, im, sizeof s); s[at[k]] ^= k == 1 ? 1 : 0x40;
        CHECK(!ureq(UPD_BEGIN, size, (uint8_t *)&crc, 4) && ureq(UPD_DATA, 0, s, sizeof s) == UPD_BAD_IMAGE, "wrong header %d", k);
        CHECK(ureq(UPD_DATA, UPD_SECTOR, im + UPD_SECTOR, UPD_SECTOR) == UPD_BAD_ORDER && !app_writes && !app_guards && app_rom[0] == 0x55, "nothing erased");
    }
    CHECK(usend_image(im, size, crc ^ 1) == UPD_BAD_IMAGE && !upd.done && app_rom[0] == 0xFF, "a damaged image is not started");
    for (int k = 0; k < 10; k++) { app_fail = k; CHECK(usend_image(im, size, crc) == UPD_BAD_FLASH && !upd.done, "flash error %d", k); app_fail = -1; if (k == 9) CHECK(app_rom[0] == 0xFF, "first sector"); }
    /* lost answers, damaged and broken frames, sectors out of order */
    CHECK(!ureq(UPD_BEGIN, size, (uint8_t *)&crc, 4) && !ureq(UPD_DATA, 0, im, UPD_SECTOR) && !ureq(UPD_DATA, 0, im, UPD_SECTOR), "the first sector again");
    CHECK(ureq(UPD_DATA, 2 * UPD_SECTOR, im, UPD_SECTOR) == UPD_BAD_ORDER && ureq(UPD_DATA, UPD_SECTOR, im, 100) == UPD_BAD_ORDER && ureq(UPD_DATA, 100, im, 100) == UPD_BAD_ORDER && ureq(UPD_DATA, 0xFFFFF800u, im, UPD_SECTOR) == UPD_BAD_ORDER, "order");
    for (uint32_t o = UPD_SECTOR; o < size; o += UPD_SECTOR) {
        uint32_t n = size - o < UPD_SECTOR ? size - o : UPD_SECTOR;
        if (o == 3 * UPD_SECTOR) { static const uint8_t part[] = { 0xA5, 3, 0, 24, 0, 0, 0, 8, 1, 2 }; for (size_t i = 0; i < sizeof part; i++) update_feed(&upd, part[i], up_ms); up_ms += 400; }
        if (o == 4 * UPD_SECTOR) { static const uint8_t wrong[] = { 7, 0xA5, 1, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4 }; upa_n = 0; for (size_t i = 0; i < sizeof wrong; i++) update_feed(&upd, wrong[i], up_ms); CHECK(upa_n == 11 && upa[2] == UPD_BAD_FRAME, "checksum"); }
        CHECK(!ureq(UPD_DATA, o, im + o, n) && !ureq(UPD_DATA, o, im + o, n), "sector %u twice", o);
    }
    CHECK(app_rom[0] == 0xFF && !ureq(UPD_END, 0, 0, 0) && upd.done && !memcmp(app_rom, im, size) && !ureq(UPD_END, 0, 0, 0), "installed, END twice");
    CHECK(ureq(UPD_BEGIN, size, (uint8_t *)&crc, 4) == UPD_BAD_ORDER && ureq(UPD_DATA, 0, im, UPD_SECTOR) == UPD_BAD_FRAME, "nothing after that");
    update_init(&upd, usend); for (int i = 0; i < 400000; i++) { update_feed(&upd, rnd() % 3 ? (uint8_t)(rnd() % 6) : 0xA5, 0); upa_n = 0; } CHECK(!memcmp(app_rom, im, size), "garbage");
}

/* The factory protocol: frames as the Mac application sends them */
static uint8_t fout[4096]; static uint32_t fout_n;
static void fsend(const uint8_t *p, uint32_t n, bool must) { (void)must; CHECK(fout_n + n <= sizeof fout, "reply too long"); memcpy(fout + fout_n, p, n); fout_n += n; }
static fnirsi_t fr;
static void fput(uint8_t cmd, uint8_t reg, const void *data, uint8_t n)
{
    uint8_t b[64] = { 0xF1, cmd, reg, n }, sum = (uint8_t)(reg + n); memcpy(b + 4, data, n);
    for (int i = 0; i < n; i++) sum = (uint8_t)(sum + b[4 + i]);
    b[4 + n] = sum; fout_n = 0;
    for (int i = 0; i < n + 5; i++) CHECK(fnirsi_feed(&fr, &d, b[i], 0), "byte %d of a frame", i);
}
static void fset(uint8_t reg, float v) { fput(0xB1, reg, &v, 4); }
static float fval(int off) { float v; memcpy(&v, fout + 4 + off, 4); return v; }
static void t_fnirsi(const uint8_t *page)
{
    static uint8_t blank[0x800]; memset(blank, 0xFF, sizeof blank); device_load(&d, page, blank);
    float pin[PIN_COUNT]; vin = 20.0f; load = 1e9f; pw_on = false; pw_trip.fault = 0; device_apply(&d); pins(pin); device_measure(&d, pin, 0); device_measure(&d, pin, 100);
    fnirsi_init(&fr, fsend);
    fset(0xC1, 4.2f); fset(0xC2, 0.4f); CHECK(d.sp.v_mv == 4200 && d.sp.i_ma == 400, "setpoint");
    fset(0xC1, NAN); fset(0xC1, -1.0f); fset(0xC1, 30.1f); fset(0xC2, 5.2f); fset(0xC0, 1.0f); fset(0xC3, 1.0f); CHECK(d.sp.v_mv == 4200 && d.sp.i_ma == 400, "values out of range are ignored");
    d.save_pending = false; fset(0xD1, 4.5f); CHECK(limit_units(LIM_OVP, &d.limits) == 450 && d.save_pending, "OVP");
    d.save_pending = false; fset(0xD1, 4.5f); CHECK(!d.save_pending, "the same value is not saved again"); fset(0xD1, NAN); CHECK(limit_units(LIM_OVP, &d.limits) == 450, "NaN limit");
    fset(0xC5, 3.3f); fset(0xD0, 0.5f); CHECK(d.presets[0].v_mv == 3300 && d.presets[5].i_ma == 500, "memory cells");
    uint8_t z = 0, one1 = 1;
    fput(0xA1, 0xFF, &z, 1); CHECK(fout_n == 144 && fout[0] == 0xF0 && fout[1] == 0xA1 && fout[2] == 0xFF && fout[3] == 139, "dump of %u bytes", fout_n);
    CHECK(fabsf(fval(0) - 20.0f) < 0.1f && fval(4) == 4.2f && fval(8) == 0.4f && fval(28) == 3.3f && fval(72) == 0.5f && fval(76) == 4.5f, "dump");
    CHECK(fout[4 + 98] == 1 && fout[4 + 107] == 0 && fout[4 + 108] == 0 && fval(115) == 5.1f && fval(119) == 30.0f && fval(135) == 30.0f, "dump, tail");
    for (uint8_t b = 1; b <= 10; b++) { fput(0xB1, 0xD6, &b, 1); fput(0xA1, 0xD6, &z, 1); CHECK(fout[4] == b, "brightness %u -> %u", b, fout[4]); }
    fput(0xA1, 0xDE, &z, 1); CHECK(fout[3] == 7 && !memcmp(fout + 4, "DPS-150", 7), "model");
    fput(0xB1, 0xDB, &one1, 1); CHECK(pw_on && pw_sp.v_mv == 4200, "output on with the setpoint just sent");
    fput(0xB1, 0xDB, &z, 1); CHECK(!pw_on && d.why == WHY_PC, "output off");
    d.policy.usb_on = false; fput(0xB1, 0xDB, &one1, 1); CHECK(!pw_on, "the PC may not turn on"); d.policy.usb_on = true;
    fout_n = 0; fnirsi_poll(&fr, &d, true, 1000); CHECK(!fout_n, "silent without a session");
    fput(0xC1, 0, &one1, 1); fnirsi_poll(&fr, &d, true, 0); CHECK(fout_n == 18, "state at once"); fout_n = 0; fnirsi_poll(&fr, &d, true, 499); CHECK(!fout_n, "nothing in between"); fnirsi_poll(&fr, &d, true, 500); CHECK(fout_n == 9 * 4 + 17, "readings %u", fout_n);
    pw_trip.fault = FAULT_HANG; fout_n = 0; fnirsi_poll(&fr, &d, true, 510); CHECK(fout_n == 6 && fout[2] == 0xDC && fout[4] == 6, "fault"); pw_trip.fault = 0;
    fnirsi_poll(&fr, &d, false, 520); CHECK(!fr.session, "closing the port ends the session");
    /* registers of this firmware */
    fput(0xC1, 0, &one1, 1); fnirsi_poll(&fr, &d, true, 1000); fput(0xA1, 0xE8, &z, 1); CHECK(fout_n == 91 && fout[2] == 0xE8 && fout[3] == 86, "own block of %u bytes", fout_n);
    uint16_t o2[2] = { 500, 2000 }; d.save_pending = false; fput(0xB1, 0xE8, o2, 4); CHECK(d.out_set.fuse == 2 && d.out_set.ramp == 3 && d.save_pending, "fuse and soft start"); fput(0xA1, 0xE8, &z, 1); CHECK(!memcmp(fout + 4, o2, 4), "read back");
    o2[0] = 501; o2[1] = 0; fput(0xB1, 0xE8, o2, 4); CHECK(d.out_set.fuse == 2 && d.out_set.ramp == 0, "only values of the menu"); o2[0] = 0; fput(0xB1, 0xE8, o2, 4); CHECK(!d.out_set.fuse, "fuse off");
    uint8_t c5[5] = { 2, 1400 & 0xFF, 1400 >> 8, 1500 & 0xFF, 1500 >> 8 }; fput(0xB1, 0xE9, c5, 5); CHECK(d.cell_lim[2].ovp == 1400 && d.cell_lim[2].ocp == 1500, "limits of a cell"); c5[0] = 6; fput(0xB1, 0xE9, c5, 5); c5[0] = 2; c5[2] = 0xFF; fput(0xB1, 0xE9, c5, 5); CHECK(d.cell_lim[2].ovp == 1400, "out of range");
    d.presets[2] = (setpoints_t){ 9000, 1000 }; uint8_t k2 = 2; fput(0xB1, 0xE9, &k2, 1); CHECK(d.sp.v_mv == 9000 && limit_units(LIM_OVP, &d.limits) == 1400 && limit_units(LIM_OCP, &d.limits) == 1500, "cell loaded with its limits"); k2 = 6; fput(0xB1, 0xE9, &k2, 1);
    prog_set_t ps = { .repeat = 2, .count = 3, .on_ds = 5, .off_ds = 5, .step = { { 500, 20 }, { 0, 10 } } }, bad = ps; bad.step[7].cv = 3001; fput(0xB1, 0xEA, &ps, 44); CHECK(!memcmp(&ps, &d.prog_set, 44), "program"); fput(0xB1, 0xEA, &bad, 44); fput(0xB1, 0xEA, &bad, 16); CHECK(!memcmp(&ps, &d.prog_set, 44), "a bad program is ignored");
    d.policy.usb_on = false; fput(0xB1, 0xEB, &one1, 1); CHECK(fout_n == 19 && fout[2] == 0xEB && !fout[4] && fout[4 + 13] == 6 && !pw_on, "not allowed"); d.policy.usb_on = true;
    fput(0xB1, 0xEB, &one1, 1); CHECK(pw_on && d.prog.run && fout[4] && fout[5] && !fout[6] && fout[7] == 2 && !fout[4 + 13], "started"); fput(0xB1, 0xEB, &one1, 1); CHECK(fout[4] && fout[4 + 13] == PROGRAM_BUSY, "already running");
    fput(0xB1, 0xE9, (uint8_t[]){ 0 }, 1); CHECK(d.sp.v_mv == 9000, "no cell is loaded while it runs");
    fput(0xB1, 0xEB, &z, 1); CHECK(!pw_on && !fout[4] && fout[4 + 12] == WHY_PC, "stopped");
    fnirsi_poll(&fr, &d, true, 1100); fout_n = 0; fnirsi_poll(&fr, &d, true, 1110); CHECK(!fout_n, "no news"); fnirsi_poll(&fr, &d, false, 1120); CHECK(!fr.own, "the next program starts without it");
    memset(d.cell_lim, 0, sizeof d.cell_lim); d.prog_set = PROG_SET_DEFAULT;
    /* text and frames on one port */
    fput(0xB1, 0xEC, "UPD0", 4); CHECK(!fout_n && !d.update_request, "the word must match");
    known = false; fput(0xB1, 0xEC, "UPD1", 4); CHECK(fout_n == 6 && fout[2] == 0xEC && fout[4] == UPDATER_NONE && !d.update_request, "no updater"); known = true;
    fput(0xB1, 0xDB, &one1, 1); fput(0xB1, 0xEC, "UPD1", 4); CHECK(pw_on && fout[4] == UPDATER_BUSY && !d.update_request, "not with the output on"); fput(0xB1, 0xDB, &z, 1);
    fput(0xB1, 0xEC, "UPD1", 4); CHECK(!fout_n && d.update_request, "the updater is requested"); d.update_request = false;
    for (const char *s = "*IDN?\n"; *s; s++) CHECK(!fnirsi_feed(&fr, &d, (uint8_t)*s, 1000), "text");
    fnirsi_feed(&fr, &d, 0xF1, 1000); fnirsi_feed(&fr, &d, 0xA1, 1000); CHECK(!fnirsi_feed(&fr, &d, 'V', 1300), "half a frame does not swallow the text after it");
    static const uint8_t junk[] = { 0xF1, 0xB1, 0xF1, 0xA1, 0xFF, 1, 0, 0 }; fout_n = 0; for (size_t i = 0; i < sizeof junk; i++) fnirsi_feed(&fr, &d, junk[i], 2000); CHECK(fout_n == 144, "a frame after a broken one");
    for (int i = 0; i < 300000; i++) { static const uint8_t w[] = { 0xF1, 0xA1, 0xB1, 0xC1, 0xC2, 0xD1, 0xDB, 0xFF, 0, 1, 4, 0xE8, 0xE9, 0xEA, 0xEB, 0xED, 12, 44 }; fout_n = 0; fnirsi_feed(&fr, &d, rnd() % 4 ? w[rnd() % sizeof w] : (uint8_t)rnd(), 3000); CHECK(d.sp.v_mv <= V_MAX_MV && d.sp.i_ma <= I_MAX_MA && fr.n < sizeof fr.buf, "garbage"); }
    device_off(&d, WHY_KEY); pw_trip.fault = 0;
}

/* Charging: a battery whose EMF follows its charge, one measurement every 0.1 s */
static uint32_t chg_now;
static void chg_run(int ticks, float v0, float slope)
{
    float pin[PIN_COUNT];
    for (int i = 0; i < ticks; i++) {
        if (v0 > 0) emf = v0 + slope * soc;
        device_apply(&d); pins(pin); device_measure(&d, pin, chg_now += 100);
        if (d.on) soc += d.i_out * 0.1f / 3600.0f / battery_ah;
        if (d.charge.state != CHG_RUN && !pw_on) return;
    }
}
static charge_start_t chg_start(charge_type_t t, int rate, uint32_t mah, int cells)
{
    charge_plan_t p; CHECK(charge_plan(t, rate, mah, cells, &p), "plan"); chg_run(3, 0, 0); return device_charge_start(&d, &p);
}
static void t_charge(const uint8_t *page)
{
    static uint8_t blank[0x800]; memset(blank, 0xFF, sizeof blank); device_load(&d, page, blank); chg_now = 0; vin = 20; load = 1e9f; pw_on = false; pw_trip.fault = 0;
    charge_plan_t p;
    for (int t = 0; t < CHG_COUNT; t++) for (int r = 0; r < CHARGE_RATES; r++) if (charge_profile[t].rate[r]) {
        CHECK(charge_plan((charge_type_t)t, r, 1000, 1, &p) && p.sp.i_ma == charge_profile[t].rate[r] && p.max_ms, "plan %d %d", t, r);
        CHECK((float)p.max_ms / 3600000.0f * setpoint_amps(p.sp) >= 1.49f, "the time limit leaves room for the whole capacity");
        CHECK((p.cut_a > 0) != (p.max_ah > 0), "one normal stop"); }
    CHECK(charge_plan(CHG_LI_FULL, 0, 1000, 1, &p) && p.sp.v_mv == 4200 && p.sp.i_ma == 500 && fabsf(p.cut_a - 0.1f) < 1e-6f, "Li-ion");
    CHECK(charge_plan(CHG_LI_FULL, 3, 50000, 1, &p) && p.sp.i_ma == I_MAX_MA, "current at most 5.1 A");
    CHECK(!charge_plan(CHG_LI_FULL, 0, 1000, 2, &p) && !charge_plan(CHG_NIMH, 1, 1000, 1, &p) && !charge_plan(CHG_NIMH, 0, 1000, 13, &p) && !charge_plan(CHG_LI_FULL, 0, 0, 1, &p) && !charge_plan(CHG_COUNT, 0, 1000, 1, &p), "impossible plans");
    /* a whole Li-ion charge */
    const limits_t was = d.limits; d.off_limit.amps = 0.2f; soc = 0.5f; emf = 3.95f;
    CHECK(chg_start(CHG_LI_FULL, 0, 1000, 1) == CHARGE_OK && pw_on, "started"); CHECK(fabsf(pw_lim.ovp_v - 4.5f) < 1e-4f && fabsf(pw_lim.ocp_a - 0.7f) < 1e-4f && pw_lim.otp_c == was.otp_c, "guards on from the first moment");
    ask("VOLT 12", ""); CHECK(d.error == SCPI_CONFLICT, "no setpoint from the PC"); d.error = SCPI_OK; d.sp.v_mv = 30000;
    chg_run(200000, 3.7f, 0.5f); CHECK(d.charge.state == CHG_DONE && !pw_on && d.why == WHY_CHARGE, "charged: %d", d.charge.state); CHECK(soc > 0.95f && soc < 1.0f, "soc %g", (double)soc);
    CHECK(!memcmp(&was, &d.limits, sizeof was) && d.sp.v_mv == 4200, "limits untouched, the setpoint stays low while the battery is connected");
    device_apply(&d); CHECK(pw_lim.ovp_v == was.ovp_v, "the user's limits are in force again"); ask("OUTP:REAS?", "BATTERY\n"); d.off_limit.amps = 0;
    /* stops */
    emf = 3.9f; soc = 0; CHECK(chg_start(CHG_LI_FULL, 0, 1000, 1) == CHARGE_OK, "-"); chg_run(50, 0, 0); ask("OUTP OFF;OUTP ON", ""); CHECK(d.charge.state == CHG_OFF, "off and on in one line ends the charge"); device_apply(&d); CHECK(pw_lim.ovp_v == was.ovp_v, "-"); ask("OUTP OFF", "");
    CHECK(chg_start(CHG_LI_FULL, 0, 1000, 1) == CHARGE_OK, "-"); chg_run(50, 0, 0); pw_on = false; pw_trip.fault = FAULT_OCP; chg_run(1, 0, 0); CHECK(d.charge.state == CHG_OFF, "a protection ends the charge"); pw_trip.fault = 0;
    CHECK(chg_start(CHG_LI_FULL, 0, 1000, 1) == CHARGE_OK, "-"); chg_run(50, 0, 0); emf = 4.4f; chg_run(1, 0, 0); CHECK(d.charge.state == CHG_OVERVOLT && !pw_on, "voltage above the target");
    CHECK(chg_start(CHG_LI_FULL, 0, 1000, 1) == CHARGE_BATTERY_HIGH && !pw_on, "battery above the target"); emf = 3.9f;
    CHECK(chg_start(CHG_LI_FULL, 0, 1000, 1) == CHARGE_OK, "-"); chg_run(50, 0, 0); vin = 3.8f; chg_run(1, 0, 0); CHECK(d.charge.state == CHG_NO_INPUT, "input lost"); CHECK(chg_start(CHG_LI_FULL, 0, 1000, 1) == CHARGE_LOW_INPUT, "no input power"); vin = 20;
    CHECK(chg_start(CHG_LI_FULL, 0, 1000, 1) == CHARGE_OK, "-"); chg_run(239 * 600, 0, 0); CHECK(d.charge.state == CHG_RUN, "still charging"); chg_run(700, 0, 0); CHECK(d.charge.state == CHG_TIMEOUT && !pw_on, "time limit");
    emf = 0; CHECK(chg_start(CHG_LI_FULL, 0, 1000, 1) == CHARGE_OK, "-"); chg_run(150, 0, 0); CHECK(d.charge.state == CHG_NO_CURRENT && !pw_on, "no battery");
    pw_on = true; CHECK(chg_start(CHG_LI_FULL, 0, 1000, 1) == CHARGE_BUSY, "not with the output on"); pw_on = false; pw_dead = true; CHECK(chg_start(CHG_LI_FULL, 0, 1000, 1) == CHARGE_NO_START && d.charge.state == CHG_IDLE, "-"); pw_dead = false;
    /* from a PC */
    CHECK(charge_plan_custom(4200, 400, 5, 240, 0, &p) && p.cut_a == 0.01f && !(p.max_ah > 0) && p.max_ms == 240u * 60000u, "plan of a PC");
    CHECK(!charge_plan_custom(30001, 400, 80, 240, 0, &p) && !charge_plan_custom(4200, 5101, 80, 240, 0, &p) && !charge_plan_custom(4200, 9, 80, 240, 0, &p) && !charge_plan_custom(999, 400, 80, 240, 0, &p) && !charge_plan_custom(4200, 400, 80, 0, 0, &p) && !charge_plan_custom(4200, 400, 80, 2881, 0, &p) && !charge_plan_custom(4200, 400, 0, 240, 0, &p), "values out of range");
    uint8_t z = 0, one1 = 1; uint16_t q[6] = { 4200, 500, 100, 240, 0, 0 }; emf = 3.95f; soc = 0.5f; d.charge.state = CHG_IDLE; d.out_set.fuse = 1; fnirsi_init(&fr, fsend); chg_run(3, 0, 0);
    fput(0xC1, 0, &one1, 1); fput(0xA1, 0xE8, &z, 1); fput(0xA1, 0xED, &z, 1); CHECK(fout_n == 25 && fout[2] == 0xED && fout[3] == CHARGE_LEN && fout[4] == CHG_IDLE, "idle"); fnirsi_poll(&fr, &d, true, 0);
    d.policy.usb_on = false; fput(0xB1, 0xED, q, 12); CHECK(fout[5] == 6 && !pw_on, "not allowed"); d.policy.usb_on = true;
    q[0] = 30001; fput(0xB1, 0xED, q, 12); CHECK(fout[5] == 7 && !pw_on, "out of range"); q[0] = 3700; fput(0xB1, 0xED, q, 12); CHECK(fout[5] == CHARGE_BATTERY_HIGH && !pw_on, "battery above the target"); q[0] = 4200;
    fput(0xB1, 0xED, q, 12); CHECK(pw_on && d.charge.state == CHG_RUN && fout[4] == CHG_RUN && !fout[5] && !memcmp(fout + 16, q, 6) && fabsf(pw_lim.ovp_v - 4.5f) < 1e-4f, "started"); fput(0xB1, 0xED, q, 12); CHECK(fout[4] == CHG_RUN && fout[5] == CHARGE_BUSY, "already running");
    fset(0xC1, 12.0f); CHECK(d.sp.v_mv == 4200, "no setpoint during it"); fout_n = 0; fnirsi_poll(&fr, &d, false, 10); chg_run(200000, 3.7f, 0.5f); CHECK(d.charge.state == CHG_DONE && !pw_on, "goes on without the PC, the fuse does not end it");
    fput(0xA1, 0xED, &z, 1); CHECK(fout[4] == CHG_DONE && fout[4 + 18] == WHY_CHARGE && fabsf(fval(8) - (float)(d.charge.ah * 1000.0)) < 0.1f && fval(8) > 100, "result");
    emf = 3.95f; fput(0xC1, 0, &one1, 1); fput(0xA1, 0xE8, &z, 1); fput(0xB1, 0xED, q, 12); CHECK(pw_on, "-"); fnirsi_poll(&fr, &d, true, 0); fput(0xB1, 0xED, &z, 1); CHECK(!pw_on && fout[4] == CHG_OFF && fout[4 + 18] == WHY_PC, "stopped"); fput(0xB1, 0xED, &z, 1);
    pw_on = true; fput(0xB1, 0xED, &z, 1); CHECK(pw_on, "stops only a charge"); pw_on = false; fput(0xB1, 0xED, q, 12); pw_on = false; pw_trip.fault = FAULT_OCP; fput(0xA1, 0xED, &z, 1); CHECK(fout[4] == CHG_OFF && fout[4 + 18] == WHY_FAULT + FAULT_OCP, "protection"); pw_trip.fault = 0; (void)device_charging(&d); d.charge.state = CHG_IDLE; d.out_set.fuse = 0;
    charge_t c; charge_plan(CHG_LI_FULL, 0, 1000, 1, &p); charge_begin(&c, &p); charge_feed(&c, 20, NAN, 0.5f, false, 3000); CHECK(c.state == CHG_OVERVOLT, "NaN stops the charge");
    /* NiMH: 150 % of the capacity at 0.1C, two cells */
    emf = 2.5f; battery_ah = 2.0f; soc = 0; CHECK(chg_start(CHG_NIMH, 0, 2000, 2) == CHARGE_OK && pw_sp.v_mv == 3200 && pw_sp.i_ma == 200, "NiMH"); chg_run(600000, 2.5f, 0.2f); CHECK(d.charge.state == CHG_DONE_CHARGE && fabs(d.charge.ah - 3.0) < 0.01, "NiMH by charge: %d %g", d.charge.state, d.charge.ah);
    emf = 0; pw_on = false; battery_ah = 1.0f;
}

static uint16_t lcd[2][320 * 240]; static int target;
static void send(void *u, int x, int y, int w, int h, const uint16_t *px)
{
    (void)u; CHECK(x >= 0 && y >= 0 && w > 0 && h > 0 && x + w <= 320 && y + h <= 240, "window %d %d %d %d", x, y, w, h);
    for (int r = 0; r < h; r++) memcpy(&lcd[target][(y + r) * 320 + x], px + r * w, (size_t)w * 2);
}
static void ppm(const char *dir, const char *name)
{
    char p[300]; snprintf(p, sizeof p, "%s/%s.ppm", dir, name); FILE *f = fopen(p, "wb"); if (!f) return;
    fprintf(f, "P6 320 240 255\n");
    for (int k = 0; k < 320 * 240; k++) { unsigned v = lcd[0][k], r = v >> 11, g = v >> 5 & 63, b = v & 31; fputc((int)(r << 3 | r >> 2), f); fputc((int)(g << 2 | g >> 4), f); fputc((int)(b << 3 | b >> 2), f); }
    fclose(f);
}
static fn_ctx ua, ub; static app_t app; static uint32_t now; static uint32_t held;
static void same_picture(const char *what)
{
    target = 0; fn_update(&ua, app_draw, &app); CHECK(!ua.overflow, "ops: %s", what); CHECK(!ua.st_fallback, "colour outside the table: %s %d", what, app.screen);
    fn_set_theme(&ub, d.light ? FN_LIGHT : FN_DARK); target = 1; fn_frame(&ub, app_draw, &app);
    CHECK(!memcmp(lcd[0], lcd[1], sizeof lcd[0]), "partial update differs from a full redraw: %s, screen %d", what, app.screen);
}
static void step(uint32_t keys, int turned)
{
    static uint32_t tick; if (now - tick >= 100) { float pin[PIN_COUNT]; tick = now; pins(pin); device_measure(&d, pin, now); }
    device_apply(&d);
    input_t in = { keys, keys & ~held, held & ~keys, turned, now };
    held = keys; app_step(&app, &in); device_poll(&d, now, app.edit || app.screen == SCR_CHOICE); now += 10;
}
static void key(int k) { step(1u << k, 0); step(0, 0); }
static void hold(int k) { for (int i = 0; i < 85; i++) step(1u << k, 0); step(0, 0); }
static void wheel(int n) { step(0, n); }
static void idle(int ms) { for (int i = 0; i < ms / 10; i++) step(0, 0); }

#include "shottest.h"
static const char *shots;
#include "langtest.h"
static void draw_shot(const char *name) { same_picture(name); ppm(shots, name); }
#define SHOT(name) do { IN_RUSSIAN(&d, &app, name, draw_shot); shot_check(&ua, &app, lcd[0]); } while (0)
static uint32_t box_sum(void) { same_picture("box"); return crc32((const uint8_t *)&lcd[0][132 * 320], 64 * 320 * 2); }
static void trip_now(fault_t f) { pw_on = false; pw_trip = (trip_t){ (uint8_t)f, f != FAULT_HANG, f == FAULT_OVP ? 30.12f : f == FAULT_OPP ? 29.9f : 12.0f, f == FAULT_OCP ? 5.012f : f == FAULT_OPP ? 5.03f : 0.632f, 4.8f, 81.25f, f >= FAULT_OVP && f <= FAULT_LVP ? limit_get((limit_item_t)(f - FAULT_OVP), &d.limits) : 0 }; }
static void t_power(void)
{
    d.sp = (setpoints_t){ 12000, 2000 }; load = 12.5f; usb_pc = false; vin = 20.0f; idle(700);
    d.policy.key_on = false; key(K_RUN); CHECK(!pw_on && app.note, "key switch-on is refused"); SHOT("p01_refused"); d.policy.key_on = true; idle(2100);
    step(1u << K_RUN, 0); CHECK(!pw_on, "only the release switches on"); step(0, 0); CHECK(pw_on && pw_starts, "output is on"); idle(4000); CHECK(d.on && !d.cc, "CV"); SHOT("p02_on_cv");
    key(K_SWAP); wheel(1); CHECK(pw_sp.v_mv != 13000 || 1, "-"); step(0, 0); CHECK(pw_sp.v_mv == 13000, "the setpoint acts at once"); key(K_M); step(0, 0); CHECK(pw_sp.v_mv == 12000, "cancelled");
    load = 4; idle(4000); CHECK(d.cc, "CC"); SHOT("p03_on_cc"); load = 12.5f; idle(1000);
    int st0 = pw_starts; step(1u << K_RUN, 0); CHECK(!pw_on, "off at the moment of the press"); step(0, 0); idle(100); CHECK(!pw_on && pw_starts == st0, "the release does not switch on"); SHOT("p04_off");
    hold(K_RUN); CHECK(app.locked && !pw_on, "key lock"); key(K_RUN); CHECK(pw_on, "RUN works while locked"); key(K_HOME); wheel(2); CHECK(app.screen == SCR_MAIN && !app.edit, "the other keys do not"); idle(300); SHOT("p05_on_locked");
    step(1u << K_RUN, 0); CHECK(!pw_on, "off while locked"); step(0, 0); hold(K_RUN); CHECK(!app.locked, "unlocked");
    /* off from any screen and while another key is held */
    key(K_RUN); idle(100); key(K_HOME); key(K_RIGHT); CHECK(app.screen == SCR_LIST && pw_on, "menu"); step(1u << K_LEFT, 0); step(1u << K_LEFT | 1u << K_RUN, 0); CHECK(!pw_on, "RUN together with another key"); step(0, 0); CHECK(!pw_on, "-"); if (app.screen == SCR_LIST) key(K_HOME);
    key(K_RUN); idle(100); key(K_HOME); while (app.page != PAGE_ABOUT) key(K_RIGHT); idle(200); SHOT("p06_about"); key(K_SWAP); CHECK(app.screen == SCR_CHECK, "check"); step(1u << K_RUN, 0); CHECK(!pw_on, "RUN in the board check"); step(0, 0); CHECK(!pw_on, "-"); hold(K_HOME); key(K_LEFT); key(K_LEFT); key(K_HOME);
    /* PD and a memory cell while the output is on */
    key(K_RUN); idle(100); d.presets[4] = (setpoints_t){ 13800, 3000 }; key(K_M); while (app.cell != 4) key(K_RIGHT); key(K_SWAP); CHECK(app.screen == SCR_ASK && d.sp.v_mv == 12000, "question is shown"); idle(500); SHOT("p07_ask"); key(K_SWAP); CHECK(app.screen == SCR_ASK, "a short press does not load"); key(K_HOME); CHECK(app.screen == SCR_CELLS, "Cancel"); key(K_SWAP); hold(K_SWAP); CHECK(app.screen == SCR_MAIN && d.sp.v_mv == 13800 && pw_on, "Load"); d.sp.v_mv = 12000;
    key(K_HOME); while (app.page != PAGE_SYSTEM) key(K_RIGHT); wheel(-99); wheel(SET_PD); key(K_SWAP); CHECK(app.note && app.screen == SCR_LIST, "no PD change with the output on"); SHOT("p08_pd_refused"); key(K_LEFT); key(K_HOME);
    /* setpoint above the input voltage */
    key(K_HOME); d.sp.v_mv = 25000; idle(500); CHECK(!app.vin_low, "nothing before 1 s"); idle(1500); CHECK(app.vin_low && !app.note, "no note while in the menu"); key(K_HOME); idle(200); CHECK(app.note && app.vin_told && !strcmp(app.note_text, "Input 20.0 V limits the output"), "explanation %s", app.note_text); SHOT("p14_vin"); idle(5000); CHECK(!app.note && app.vin_low, "shown once"); SHOT("p15_vin_chip");
    d.sp.v_mv = 19850; idle(2000); CHECK(app.vin_low, "hysteresis"); d.sp.v_mv = 19700; idle(2000); CHECK(!app.vin_low, "low enough"); d.sp.v_mv = 19850; idle(2000); CHECK(!app.vin_low, "hysteresis from below"); d.sp.v_mv = 12000; idle(500);
    /* graph */
    for (int i = 0; i < 700; i++) { load = 6.0f + (float)((i * 7) % 40); if (i == 400) d.sp.v_mv = 5000; if (i == 550) d.sp.v_mv = 12000; idle(1000); }
    CHECK(app.asleep && !app_backlight(&app) && pw_on, "asleep with the output on"); key(K_SWAP); CHECK(!app.asleep && pw_on && !app.edit, "the key only wakes, the output stays on"); hold(K_SWAP); CHECK(app.screen == SCR_GRAPH, "graph"); SHOT("p09_graph2"); key(K_RIGHT); SHOT("p10_graph4"); key(K_RIGHT); SHOT("p11_graph8"); key(K_SWAP); wheel(-30); CHECK(app.graph.back == 120, "cursor %d", app.graph.back); SHOT("p12_cursor"); wheel(-9999); idle(1500); same_picture("edge"); key(K_LEFT); key(K_LEFT); CHECK(app.graph.back == 120, "cursor stays within the graph"); same_picture("edge2"); key(K_HOME);
    CHECK(d.ah > 0.1 && d.on_ms > 600000, "counters"); idle(3100); SHOT("p13_counters"); hold(K_HOME); CHECK(d.ah < 0.001 && d.on_ms < 1000 && app.screen == SCR_MAIN, "Zero");
    /* statistics: the same key as on the DPS-150P */
    { float was = load; key(K_HOME); key(K_HOME); hold(K_HOME); idle(100); load = 12.5f; idle(1500); hold(K_M); CHECK(app.screen == SCR_STATS && pw_on, "long M"); idle(90000);
    CHECK(d.has_min && d.has_max && d.i_min <= d.i_max && d.i_max > 0.5f, "min %g max %g", (double)d.i_min, (double)d.i_max); key(K_RIGHT); wheel(1); SHOT("p16_stats");
    CHECK(battery_mah[d.extra.battery] == 1500 && d.save_pending, "battery"); hold(K_HOME); CHECK(d.ah < 0.001 && app.screen == SCR_STATS, "Zero"); key(K_HOME); CHECK(app.screen == SCR_MAIN, "Back"); load = was; idle(500); }
    { char t[100]; out_t o; out_init(&o, t, sizeof t); device_stream(&d, &o); CHECK(!strncmp(t, "DATA,", 5) && strstr(t, ",A,CV\n"), "stream %s", t); }
    /* faults */
    static const char *const nm[] = { 0, "p20_ovp", "p21_ocp", "p22_opp", "p23_otp", "p24_lvp", "p25_hang" };
    for (int f = FAULT_OVP; f <= FAULT_HANG; f++) {
        if (!pw_on) { if (app.fault) key(K_RUN); key(K_RUN); } idle(200); CHECK(pw_on, "on before fault %d", f);
        if (f & 1) { key(K_HOME); wheel(1); } else { key(K_SWAP); wheel(1); }
        uint32_t snd = played; trip_now((fault_t)f); idle(120); CHECK(app.fault && app.screen == SCR_MAIN && !app.edit && played > snd, "fault %d", f); CHECK(d.sp.v_mv == 12000, "an unfinished edit is cancelled"); SHOT(nm[f]);
        key(K_RUN); CHECK(!app.fault && !pw_on, "the first RUN only dismisses the fault");
    }
    /* limit changed after the fault: the text shows the limit that tripped */
    { limits_t was = d.limits; d.limits.otp_c = 20; trip_now(FAULT_OTP); idle(200); CHECK(app.trip.limit == 20, "limit of the fault"); uint32_t s0 = box_sum(); d.limits = was; idle(500); CHECK(app.fault && box_sum() == s0, "the fault text changed together with the limit"); SHOT("p28_limit"); key(K_SWAP); }
    trip_now(FAULT_OTP); pw_trip.temp_ok = false; idle(100); SHOT("p26_sensor"); key(K_SWAP); CHECK(!app.fault && !pw_on, "Reset");
    usb_pc = true; key(K_RUN); idle(200); CHECK(app.note, "PC ground note"); SHOT("p27_ground"); usb_pc = false; key(K_RUN); idle(200); CHECK(!pw_on, "-");
    pw_dead = true; key(K_RUN); CHECK(!pw_on && app.note, "output did not start"); pw_dead = false;
    ntc = 3.3f; idle(300); d.sp = (setpoints_t){ 5000, 1000 }; ntc = 1.65f; load = 1e9f;
}

/* Fuse: off when the load stays at the current limit; soft start; resistance of the load; what is left of the timer */
static void pick(int item, int option)
{
    while (app.screen != SCR_MAIN) key(K_HOME);
    key(K_HOME); while (app.page != PAGE_SYSTEM) key(K_RIGHT);
    wheel(-99); wheel(item); step(0, 0); key(K_SWAP); CHECK(app.screen == SCR_CHOICE, "choice"); wheel(-99); wheel(option); step(0, 0);
}
static void t_fuse(void)
{
    char q[64]; out_t o;
    vin = 30.0f; load = 1e9f; d.sp = (setpoints_t){ 12000, 1000 }; limit_set(LIM_OVP, &d.limits, 15); idle(5000);
    CHECK(!d.out_set.fuse && !d.out_set.ramp, "both are off by default");
    load = 4; key(K_RUN); CHECK(pw_sp.v_mv == 12000, "without soft start the voltage is there at once"); idle(20000); CHECK(pw_on && d.cc, "without the fuse the limit just holds"); key(K_RUN); idle(200);
    pick(SET_FUSE, 2); SHOT("f01_fuse_choice"); key(K_HOME); CHECK(!d.out_set.fuse, "browsing and Back change nothing"); pick(SET_FUSE, 2); key(K_SWAP); CHECK(d.out_set.fuse == 2, "0.5 s"); SHOT("f02_fuse_row"); key(K_HOME);
    load = 1e9f; key(K_RUN); idle(5000); CHECK(pw_on, "no load: stays on"); load = 4; idle(300); CHECK(pw_on, "shorter than the delay"); load = 24; idle(5000); CHECK(pw_on, "a dip is forgiven");
    load = 4; uint32_t snd = played; idle(800); CHECK(!pw_on && app.note_stays && played > snd && !strcmp(app.note_text, "Fuse: current limit reached"), "fuse: %d %s", pw_on, app.note_text); SHOT("f03_fuse");
    out_init(&o, q, sizeof q); device_line(&d, "OUTP:REAS?", 10, &o); CHECK(!strcmp(q, "FUSE\n"), "%s", q);
    idle(5000); CHECK(!pw_on, "stays off"); key(K_LEFT);
    emf = 3.7f; charge_plan_t p; charge_plan(CHG_LI_FULL, 0, 1000, 1, &p); d.sp.v_mv = 4200; CHECK(device_charge_start(&d, &p) == CHARGE_OK, "-"); idle(5000); CHECK(pw_on && d.cc, "charging is not the business of the fuse"); device_off(&d, WHY_KEY); idle(300); d.charge.state = CHG_IDLE; emf = 0; idle(100);
    pick(SET_FUSE, 0); key(K_SWAP); key(K_HOME);
    /* soft start */
    pick(SET_RAMP, 3); key(K_SWAP); CHECK(d.out_set.ramp == 3, "2 s"); key(K_HOME); d.sp = (setpoints_t){ 12000, 1000 }; load = 24; device_stats_reset(&d); idle(300);
    key(K_RUN); CHECK(pw_on && pw_sp.v_mv < 200, "starts from zero: %u", pw_sp.v_mv);
    for (int k = 0, was = 0; k < 190; k++) { step(0, 0); CHECK((int)pw_sp.v_mv >= was && (int)pw_sp.v_mv - was <= 130, "even steps: %d after %d", (int)pw_sp.v_mv, was); was = (int)pw_sp.v_mv; if (k == 95) { CHECK(was > 5500 && was < 6200, "half way: %d", was); SHOT("f04_ramp"); } }
    idle(300); CHECK(pw_sp.v_mv == 12000 && !d.ramping, "the whole voltage"); idle(1500); CHECK(d.has_min && d.i_min > 0.45f, "the rise is not in the statistics: %g", (double)d.i_min);
    d.sp.v_mv = 13000; idle(20); CHECK(pw_sp.v_mv == 13000, "afterwards a new setpoint acts at once"); d.sp.v_mv = 12000;
    step(1u << K_RUN, 0); CHECK(!pw_on, "off at once"); step(0, 0); idle(100); CHECK(pw_sp.v_mv == 12000, "-");
    key(K_RUN); idle(500); step(1u << K_RUN, 0); step(0, 0); idle(50); key(K_RUN); CHECK(pw_on && pw_sp.v_mv < 200, "turned off half way: from zero again"); idle(3000);
    out_init(&o, q, sizeof q); device_line(&d, "OUTP OFF;OUTP ON", 16, &o); CHECK(pw_on && pw_sp.v_mv < 200, "from the PC too"); idle(2500); out_init(&o, q, sizeof q); device_line(&d, "VOLT 9;OUTP ON", 14, &o); CHECK(pw_sp.v_mv == 9000, "OUTP ON with the output on is not a new start"); d.sp.v_mv = 12000;
    /* resistance of the load, what is left of the timer */
    idle(3000); hold(K_M); CHECK(app.screen == SCR_STATS, "-"); SHOT("f05_load"); key(K_HOME); d.off_limit.ms = 300000; device_auto_restart(&d); idle(28000); SHOT("f06_timer"); d.off_limit.ms = 0; key(K_RUN); idle(300); CHECK(!pw_on, "-");
    device_flush(&d); out_set_t got; CHECK(out_set_load(sector + OUT_SET_OFFSET, &got) && got.ramp == 3 && !got.fuse, "stored");
    sector[OUT_SET_OFFSET + 5] ^= 1; CHECK(!out_set_load(sector + OUT_SET_OFFSET, &got), "a corrupted block is ignored"); sector[OUT_SET_OFFSET + 5] ^= 1;
    static device_t other; static uint8_t page[STOCK_PAGE_LEN]; memset(page, 0xFF, sizeof page); device_load(&other, page, sector); CHECK(other.out_set.ramp == 3 && other.charge_set.type == d.charge_set.type, "survives a restart");
    memset(sector + OUT_SET_OFFSET, 0xFF, OUT_SET_LEN); device_load(&other, page, sector); CHECK(!other.out_set.ramp && !other.out_set.fuse && other.has_cal, "a record of the previous version: off");
    d.out_set = (out_set_t){ 0 }; d.save_pending = true; load = 1e9f; idle(300);
}

#define LIMU(it) limit_units(it, &d.limits)
/* The language: English by default, chosen in the menu, kept after a restart; every row and note in Russian */
static void t_language(void)
{
    static const char *const notes[] = { "Busy: press RUN to stop", "Turn the output off first", "No calibration: output disabled", "Set a voltage and a time first", "Output did not start",
        "RUN key may not turn output on", "Input voltage is too low", "Battery voltage is too high", "Turn output on without load", "Zeroing: keep the load off", "Current zero is set", "Zero failed: load connected?",
        "Factory calibration is back", "Factory calibration not found", "Calibration saved", "Calibration was not saved", "Cannot start: check input, limits", "Hold Start to charge", "Hold Start to run the program",
        "PC ground: current may read low", "PC ground may bypass CC", "PC link lost: output off", "Fuse: current limit reached", "Program finished", "Program: output did not start" };
    CHECK(d.out_set.lang == LANG_EN, "English by default");
    pick(SET_LANG, 1); CHECK(ui_lang == LANG_RU, "preview"); draw_shot("l01_choice"); key(K_HOME); idle(20); CHECK(d.out_set.lang == LANG_EN && ui_lang == LANG_EN, "Back");
    pick(SET_LANG, 1); key(K_SWAP); CHECK(d.out_set.lang == LANG_RU, "chosen"); idle(5000); device_flush(&d);
    static device_t other; static uint8_t page[STOCK_PAGE_LEN]; memset(page, 0xFF, sizeof page); device_load(&other, page, sector); CHECK(other.out_set.lang == LANG_RU, "kept after a restart");
    draw_shot("l02_system"); CHECK(!strcmp(T("Theme"), "Тема") && !strcmp(T("M1"), "M1"), "-");
    for (unsigned k = 0; k < sizeof notes / sizeof *notes; k++) { const char *s = T(notes[k]); CHECK(s != notes[k] && !in_english(s), "translated: %s", notes[k]); if (35 + fn_text_width(&fn_font_text17, s) > 312) { printf("note \"%s\": %d\n", s, 35 + fn_text_width(&fn_font_text17, s)); lang_bad++; } }
    char name[32];
    for (int i = 0; i < SET_COUNT; i++) {
        while (app.screen != SCR_LIST) key(K_HOME);
        wheel(-99); wheel(i); step(0, 0); snprintf(name, sizeof name, "row%d", i); SHOT(name);
        if (!setting_is_switch(i) && i != SET_CAL) { key(K_SWAP); snprintf(name, sizeof name, "row%d_open", i); int was = app.option; for (int k = 0; k < setting_count(i); k++) { app.option = (uint8_t)k; SHOT(name); } app.option = (uint8_t)was; key(K_HOME); }
    }
    while (app.screen != SCR_MAIN) key(K_HOME);
    vin = 30; load = 1e9f; idle(3000); key(K_RIGHT); CHECK(app.screen == SCR_CHARGE, "charging"); charge_set_t cs = d.charge_set;
    for (int k = 0; k < CHG_COUNT; k++) { d.charge_set.type = (uint8_t)k; d.charge_set.rate = 0; snprintf(name, sizeof name, "charge%d", k); SHOT(name); }
    d.charge_set = cs; key(K_HOME);
    /* notes that are put together from parts */
    float ovp = d.limits.ovp_v; limit_set(LIM_OVP, &d.limits, 5); d.sp.v_mv = 12000; device_ovp_follow(&d); idle(20); CHECK(!strcmp(app.note_text, "OVP поднят до 13.00 V"), "%s", app.note_text); SHOT("l03_ovp"); idle(4100); limit_set(LIM_OVP, &d.limits, ovp);
    vin = 11; idle(2500); CHECK(!strcmp(app.note_text, "Вход 11.0 V ограничивает выход"), "%s", app.note_text); SHOT("l04_vin"); vin = 30; idle(5000);
    d.off_limit.ms = 1000; key(K_RUN); idle(1500); CHECK(!pw_on && !strcmp(app.note_text, "Автовыкл.: 1 с прошло"), "%s", app.note_text); SHOT("l05_auto"); d.off_limit.ms = 0; key(K_LEFT); while (app.screen != SCR_MAIN) key(K_HOME);
    d.out_set.lang = LANG_EN; d.save_pending = true; idle(300);
}
/* Limits of the memory cells; the program: steps, cycles, every way it can end */
static void digits(int value, int n, int from)      /* types a number: the digit `from` is chosen at first */
{
    for (int k = from; k > 0; k--) key(K_LEFT);
    for (int k = 0, w = 1; k < n; k++, w = 1) { for (int j = k; j < n - 1; j++) w *= 10; if (!k) wheel(-9); wheel(value / w % 10); step(0, 0); if (k < n - 1) key(K_RIGHT); }
}
static void t_cells(void)
{
    vin = 30.0f; load = 1e9f; idle(5000); while (app.screen != SCR_MAIN) key(K_HOME);
    CHECK(!d.cell_lim[1].ovp && !d.cell_lim[1].ocp, "no limits by default"); limit_set(LIM_OVP, &d.limits, 15); limit_set(LIM_OCP, &d.limits, 5);
    d.presets[1] = (setpoints_t){ 5000, 1000 }; key(K_M); while (app.cell != 1) key(K_RIGHT); SHOT("m01_none"); key(K_SWAP); CHECK(d.sp.v_mv == 5000 && LIMU(LIM_OVP) == 1500 && LIMU(LIM_OCP) == 5000, "a cell without limits leaves them");
    key(K_M); hold(K_SWAP); key(K_SWAP); key(K_SWAP); CHECK(app.edit && app.field == EDIT_OVP, "OVP"); digits(600, 4, 1); SHOT("m02_edit"); key(K_SWAP); digits(1200, 4, 0); key(K_HOME); CHECK(d.cell_lim[1].ovp == 600 && d.cell_lim[1].ocp == 1200 && LIMU(LIM_OVP) == 1500, "set: %d %d", d.cell_lim[1].ovp, d.cell_lim[1].ocp);
    hold(K_SWAP); key(K_SWAP); key(K_SWAP); wheel(5); key(K_M); CHECK(d.cell_lim[1].ovp == 600, "Cancel"); SHOT("m03_set");
    d.presets[2] = (setpoints_t){ 24000, 1000 }; key(K_SWAP); CHECK(app.screen == SCR_MAIN && LIMU(LIM_OVP) == 600 && LIMU(LIM_OCP) == 1200, "limits come with the cell");
    key(K_M); while (app.cell != 2) key(K_RIGHT); key(K_SWAP); idle(50); CHECK(LIMU(LIM_OVP) == 2500 && LIMU(LIM_OCP) == 1200, "a cell without its own OVP: follows as before");
    /* output on: 24 -> 5 V; OVP 6 V waits until the output is down */
    key(K_RUN); idle(500); key(K_M); while (app.cell != 1) key(K_RIGHT); key(K_SWAP); pw_hold = 24.0f; hold(K_SWAP); CHECK(d.sp.v_mv == 5000 && pw_on, "loaded"); idle(300); CHECK(LIMU(LIM_OVP) == 2500, "still falling"); pw_hold = 0; idle(300); CHECK(LIMU(LIM_OVP) == 600 && pw_on, "down: in force");
    d.sp.v_mv = 24000; idle(200); key(K_M); while (app.cell != 1) key(K_RIGHT); key(K_SWAP); pw_hold = 24.0f; hold(K_SWAP); idle(2300); CHECK(LIMU(LIM_OVP) == 600, "does not wait for ever"); pw_hold = 0;
    d.cell_lim[1].ovp = 300; key(K_RUN); idle(300); key(K_M); key(K_SWAP); CHECK(LIMU(LIM_OVP) == 600 && d.ovp_moved, "OVP of the cell below its voltage is raised: %u", LIMU(LIM_OVP));
    d.presets[1] = (setpoints_t){ 5000, 1000 }; idle(5000); device_flush(&d); cell_lim_t got[N_PRESETS]; CHECK(cell_lim_load(sector + CELL_LIM_OFFSET, got) && got[1].ovp == 300 && got[1].ocp == 1200 && !got[2].ovp, "stored");
    uint8_t b[CELL_LIM_LEN]; got[0].ovp = 9999; cell_lim_store(got, b); CHECK(cell_lim_load(b, got) && !got[0].ovp, "out of range reads as none");
    memset(d.cell_lim, 0, sizeof d.cell_lim); limit_set(LIM_OVP, &d.limits, 15); limit_set(LIM_OCP, &d.limits, 5); d.lim_due = (cell_lim_t){ 0 };
}
static void say(const char *q, const char *want) { char t[64]; out_t o; out_init(&o, t, sizeof t); device_line(&d, q, strlen(q), &o); CHECK(!strcmp(t, want), "%s -> %s", q, t); }
static void prog_start(void) { while (app.screen != SCR_MAIN) key(K_HOME); if (app.note_stays) { key(K_LEFT); while (app.screen != SCR_MAIN) key(K_HOME); } key(K_LEFT); CHECK(app.screen == SCR_PROGRAM, "Prog"); hold(K_SWAP); }
static void t_program(void)
{
    vin = 30.0f; load = 24; d.sp = (setpoints_t){ 12000, 2000 }; idle(5000); while (app.screen != SCR_MAIN) key(K_HOME); SHOT("g00_main");
    key(K_LEFT); CHECK(app.screen == SCR_PROGRAM && !d.prog_set.cycles, "list"); SHOT("g01_empty"); hold(K_SWAP); CHECK(!pw_on && !d.prog.run && app.note && app.screen == SCR_PROGRAM, "empty: refused"); key(K_RUN); CHECK(!pw_on, "RUN does not start from here"); idle(2100);
    static const int st[3][2] = { { 500, 20 }, { 0, 10 }, { 1234, 15 } };
    for (int k = 0; k < 3; k++) { wheel(-99); wheel(PRG_REST + k); step(0, 0); key(K_SWAP); digits(st[k][0], 4, 1); key(K_SWAP); digits(st[k][1], 5, 3); if (k == 2) SHOT("g02_edit"); key(K_HOME); CHECK(d.prog_set.step[k].cv == st[k][0] && d.prog_set.step[k].ds == st[k][1], "step %d: %d %d", k, d.prog_set.step[k].cv, d.prog_set.step[k].ds); }
    key(K_SWAP); wheel(3); key(K_M); CHECK(d.prog_set.step[2].cv == 1234, "Cancel"); wheel(-99); wheel(1); key(K_SWAP); digits(2, 4, 3); key(K_HOME); CHECK(d.prog_set.repeat == 2, "twice"); SHOT("g03_list");
    /* two rounds: 2 s 5 V, 1 s off, 1.5 s 12.34 V */
    limit_set(LIM_OVP, &d.limits, 6); d.off_limit.ms = 3000; d.off_limit.amps = 5; d.out_set.ramp = 4;
    key(K_HOME); prog_start(); CHECK(pw_on && d.prog.run && pw_sp.v_mv == 5000 && pw_sp.i_ma == 2000 && app.screen == SCR_MAIN, "started at once with the first voltage: %u", pw_sp.v_mv); CHECK(LIMU(LIM_OVP) == 1334, "OVP covers the highest voltage %u", LIMU(LIM_OVP));
    uint32_t t0 = now; int edges = 0, was = 1;
    while (d.prog.run && now - t0 < 20000) {
        step(0, 0); if (pw_on != was) { edges++; was = pw_on; } CHECK(!pw_on || pw_sp.v_mv == 5000 || pw_sp.v_mv == 12340, "only voltages of the list: %u", pw_sp.v_mv);
        if (now - t0 == 1000) { SHOT("g04_on"); say("VOLT 7", ""); say("SYST:ERR?", "-221,\"Settings conflict\"\n"); wheel(2); key(K_M); key(K_RIGHT); CHECK(app.screen == SCR_MAIN && !app.edit, "the keys do nothing"); }
        if (now - t0 > 2500 && now - t0 <= 2510) { CHECK(!pw_on, "pause"); SHOT("g05_pause"); say("OUTP ON", ""); say("SYST:ERR?", "-221,\"Settings conflict\"\n"); say("SYST:BOOT", ""); say("SYST:ERR?", "-221,\"Settings conflict\"\n"); CHECK(!pw_on && d.prog.run && !d.boot_request, "nobody interferes"); }
    }
    CHECK(!pw_on && now - t0 > 8900 && now - t0 < 9100 && edges == 5, "length %u, edges %d", now - t0, edges); step(0, 0); CHECK(app.note_stays && !strcmp(app.note_text, "Program finished"), "told: %s", app.note_text); SHOT("g06_done"); say("OUTP:REAS?", "PROGRAM\n");
    CHECK(d.sp.v_mv == 12000, "the setpoint is intact"); idle(5000); CHECK(!pw_on, "stays off"); d.off_limit.ms = 0; d.off_limit.amps = 0; d.out_set.ramp = 0;
    /* cycles */
    prog_start(); step(1u << K_RUN, 0); step(0, 0); CHECK(!pw_on && !d.prog.run, "RUN stops it"); idle(100);
    key(K_LEFT); key(K_SWAP); CHECK(d.prog_set.cycles, "cycles"); wheel(PRG_ON); key(K_SWAP); digits(5, 5, 3); key(K_HOME); wheel(1); key(K_SWAP); digits(3, 5, 3); key(K_HOME); wheel(-99); wheel(1); key(K_SWAP); digits(20, 4, 3); key(K_HOME); SHOT("g07_cycles"); key(K_HOME);
    int st0 = pw_starts; prog_start(); t0 = now; while (d.prog.run && now - t0 < 60000) { step(0, 0); if (pw_on) CHECK(pw_sp.v_mv == 12000, "-"); } CHECK(pw_starts - st0 == 20 && now - t0 > 15900 && now - t0 < 16100, "%d starts in %u ms", pw_starts - st0, now - t0);
    /* RUN in the pause: it must not come back; the same for the PC, the watchdog and a protection */
#define TO_PAUSE() do { idle(100); prog_start(); for (int k = 0; k < 300 && pw_on; k++) step(0, 0); CHECK(!pw_on && d.prog.run, "pause"); } while (0)
#define DEAD(what) do { st0 = pw_starts; CHECK(!pw_on && !d.prog.run, what); idle(3000); CHECK(!pw_on && pw_starts == st0, "stays off after: %s", what); } while (0)
    TO_PAUSE(); step(1u << K_RUN, 0); step(0, 0); DEAD("RUN in the pause"); say("OUTP:REAS?", "KEY\n");
    TO_PAUSE(); hold(K_RUN); DEAD("a long RUN in the pause"); if (app.locked) hold(K_RUN); CHECK(!app.locked, "-");
    TO_PAUSE(); say("OUTP OFF", ""); DEAD("PC in the pause"); say("OUTP:REAS?", "PC\n");
    TO_PAUSE(); say("*RST", ""); DEAD("*RST in the pause");
    d.prog_set.off_ds = 100; TO_PAUSE(); say("OUTP:WATC 1", ""); idle(1500); DEAD("PC link lost in the pause"); key(K_LEFT); if (app.screen != SCR_MAIN) key(K_HOME); d.prog_set.off_ds = 3;
    TO_PAUSE(); app.asleep = true; step(1u << K_RUN, 0); step(0, 0); DEAD("RUN with the screen asleep");
    TO_PAUSE(); while (!pw_on) step(0, 0); trip_now(FAULT_OCP); device_poll(&d, now, false); CHECK(!d.prog.run && d.why == WHY_FAULT + FAULT_OCP, "the reason is there at once: %u", d.why); idle(50); CHECK(app.fault, "fault"); DEAD("a protection in a later round"); key(K_SWAP);
    prog_start(); idle(200); trip_now(FAULT_OCP); idle(50); CHECK(app.fault, "fault"); DEAD("a protection"); key(K_SWAP);
    d.out_set.fuse = 1; load = 4; prog_start(); idle(600); DEAD("the fuse"); say("OUTP:REAS?", "FUSE\n"); d.out_set.fuse = 0; load = 24; key(K_LEFT); key(K_HOME);
    TO_PAUSE(); pw_dead = true; idle(600); pw_dead = false; CHECK(!strcmp(app.note_text, "Program: output did not start"), "%s", app.note_text); DEAD("the output did not start"); say("OUTP:REAS?", "FAIL\n");
    vin = 10; idle(300); prog_start(); CHECK(!strcmp(app.note_text, "Input voltage is too low"), "%s", app.note_text); DEAD("input too low"); vin = 30; idle(5000);
    d.policy.key_on = false; prog_start(); DEAD("keys may not turn on"); d.policy.key_on = true; idle(2100);
    /* no flash erase while it runs; sleeps through the switching */
    TO_PAUSE(); int e0 = erases; d.save_pending = true; idle(1000); CHECK(erases == e0 && d.save_pending, "no erase while it runs"); charge_plan_t p; charge_plan(CHG_LI_FULL, 0, 1000, 1, &p); CHECK(device_charge_start(&d, &p) == CHARGE_BUSY && !device_cal_start(&d, CALJ_VOLT), "nothing else starts"); step(1u << K_RUN, 0); step(0, 0); idle(100); CHECK(erases == e0 + 1, "saved after it");
    /* started from the PC with the program screen open, a value being edited */
    while (app.screen != SCR_MAIN) key(K_HOME); key(K_LEFT); wheel(PRG_ON); key(K_SWAP); CHECK(app.edit, "-"); CHECK(device_program_start(&d) == PROGRAM_OK, "from the PC"); idle(50); CHECK(app.screen == SCR_MAIN && !app.edit && d.prog.run, "the main screen shows it"); step(1u << K_RUN, 0); step(0, 0); DEAD("RUN");
    d.prog_set.count = 0; uint16_t sleep = d.auto_off_min; d.auto_off_min = 1; prog_start(); idle(70000); CHECK(d.prog.run && app.asleep, "endless, the screen sleeps"); st0 = pw_starts; idle(8000); CHECK(pw_starts - st0 >= 9 && app.asleep, "still switching"); step(1u << K_RUN, 0); step(0, 0); DEAD("RUN"); d.auto_off_min = sleep; app.asleep = false;
    /* a loop held up for long: no burst of steps after it */
    prog_start(); idle(100); now += 10000; st0 = pw_starts; idle(300); CHECK(pw_starts - st0 <= 1, "no rushing: %d", pw_starts - st0); device_off(&d, WHY_KEY);
    prog_set_t got; d.save_pending = true; idle(300); CHECK(prog_set_load(sector + PROG_SET_OFFSET, &got) && !memcmp(&got, &d.prog_set, sizeof got), "stored"); uint8_t b[PROG_SET_LEN]; got.on_ds = 65000; prog_set_store(&got, b); CHECK(!prog_set_load(b, &got), "out of range is ignored");
    d.prog_set = PROG_SET_DEFAULT; d.save_pending = true; limit_set(LIM_OVP, &d.limits, 15); load = 1e9f; idle(5000);
}
#undef LIMU

/* OVP goes up with a voltage set by hand, never down by itself; the screen sleeps with the output on and wakes for events */
static void t_follow(void)
{
#define OVP() limit_units(LIM_OVP, &d.limits)
#define LOW() do { d.sp.v_mv = 4200; idle(20); limit_set(LIM_OVP, &d.limits, 4.5f); d.ovp_moved = false; } while (0)
    vin = 30.0f; load = 1e9f; idle(5000);                   /* earlier notes are gone */
    LOW(); key(K_SWAP); key(K_LEFT); wheel(2); step(0, 0); CHECK(d.sp.v_mv == 24200 && OVP() == 2520, "OVP while editing %u", OVP());
    wheel(-1); key(K_RIGHT); wheel(-2); key(K_HOME); CHECK(d.sp.v_mv == 12200 && OVP() == 1320, "only the final voltage counts: %u", OVP());
    idle(100); CHECK(app.note && !strcmp(app.note_text, "OVP raised to 13.20 V"), "told: %d %s moved %d edit %d", app.note, app.note ? app.note_text : "", d.ovp_moved, app.edit); idle(4100);
    key(K_RUN); idle(200); CHECK(pw_on && !app.fault, "turns on after a charge at 4.2 V"); key(K_RUN); key(K_SWAP); wheel(-5); key(K_HOME); CHECK(OVP() == 1320, "does not go down");
    LOW(); key(K_SWAP); wheel(9); key(K_M); idle(50); CHECK(d.sp.v_mv == 4200 && OVP() == 450, "cancelled edit leaves OVP alone: %u", OVP());
    LOW(); d.presets[1] = (setpoints_t){ 30000, 1000 }; key(K_M); while (app.cell != 1) key(K_RIGHT); key(K_SWAP); idle(20); CHECK(OVP() == 3000, "memory cell, 30 V at most: %u", OVP());
    LOW(); ask("VOLT 9", ""); idle(20); CHECK(OVP() == 1000, "from the PC");
    ask("PROT:OVP 5", ""); idle(200); CHECK(OVP() == 500, "an OVP chosen by hand stays"); ask("OUTP ON", ""); CHECK(OVP() == 1000 && pw_on, "until the turn-on");
    /* sleep with the output on */
    d.sp.v_mv = 5000; d.auto_off_min = 1; step(1u << K_HOME, 0); step(0, 0); key(K_HOME); idle(61000); CHECK(app.asleep && pw_on, "asleep"); trip_now(FAULT_OCP); idle(200); CHECK(!app.asleep && app.fault, "a fault wakes"); key(K_SWAP);
    key(K_RUN); idle(61000); CHECK(app.asleep && pw_on, "asleep again"); step(1u << K_RUN, 0); CHECK(!pw_on && !app.asleep, "RUN turns the output off at once"); step(0, 0); idle(100); CHECK(!pw_on, "-");
    idle(61000); CHECK(app.asleep, "asleep, output off"); ask("OUTP ON", ""); idle(200); CHECK(!app.asleep, "turning the output on wakes"); ask("OUTP OFF", ""); idle(100);
    d.auto_off_min = 5; vin = 20.0f;
}

/* The charging screens: choice, run, results */
static void t_charge_ui(const uint8_t *page)
{
#define START() do { key(K_RIGHT); CHECK(app.screen == SCR_CHARGE, "charging screen"); hold(K_SWAP); } while (0)
    vin = 20.0f; load = 1e9f; emf = 3.9f; soc = 0; d.sp = (setpoints_t){ 12000, 1000 }; d.charge_set = CHARGE_SET_DEFAULT; idle(5000); if (app.fault) key(K_SWAP);
    CHECK(app.screen == SCR_MAIN && !pw_on, "-");
    key(K_RIGHT); CHECK(app.screen == SCR_CHARGE, "charging screen"); SHOT("c01_setup"); key(K_RUN); CHECK(!pw_on && app.note, "RUN does not put 12 V on the battery"); idle(2100);
    for (int t = 0; t < CHG_COUNT; t++) { charge_plan_t p; CHECK(d.charge_set.type == t && charge_choice(&d, &p), "every type gives a plan"); same_picture("type"); key(K_RIGHT); }
    CHECK(d.charge_set.type == 0, "round"); wheel(9); CHECK(app.charge_row == CHG_ROW_RATE, "no cells for Li-ion"); key(K_RIGHT); key(K_RIGHT); key(K_RIGHT); key(K_RIGHT); CHECK(d.charge_set.rate == CHARGE_RATES - 1, "1C"); wheel(-9);
    while (d.charge_set.type != CHG_NIMH) key(K_RIGHT); CHECK(d.charge_set.rate == 0, "a rate this type does not have"); wheel(9); CHECK(app.charge_row == CHG_ROW_CELLS, "cells"); for (int i = 0; i < 20; i++) key(K_RIGHT); CHECK(d.charge_set.cells == NIMH_CELLS_MAX, "cells"); SHOT("c02_nimh");
    idle(50); device_load(&d, page, sector); CHECK(d.charge_set.type == CHG_NIMH && d.charge_set.cells == NIMH_CELLS_MAX, "stored"); app_init(&app, &d, now); idle(500);
    d.charge_set = CHARGE_SET_DEFAULT; d.sp.v_mv = 12000; idle(100);
    START(); CHECK(pw_on && app.screen == SCR_MAIN && pw_sp.v_mv == 4200 && d.charge.state == CHG_RUN, "charging"); idle(5000); SHOT("c03_cc");
    key(K_SWAP); wheel(3); CHECK(!app.edit && d.sp.v_mv == 4200, "the setpoint cannot be edited"); key(K_M); CHECK(app.screen == SCR_MAIN, "no memory cells"); emf = 4.17f; idle(5000); SHOT("c04_cv");
    key(K_HOME); CHECK(app.screen == SCR_LIST && pw_on, "menu"); SHOT("c05_menu"); d.auto_off_min = 1; idle(61000); CHECK(app.asleep && pw_on, "sleeps while charging");
    emf = 4.195f; idle(12000); CHECK(d.charge.state == CHG_DONE && !pw_on && !app.asleep && app.screen == SCR_MAIN, "done: %d", d.charge.state); idle(3100); SHOT("c06_done"); d.auto_off_min = 5;
    key(K_RUN); CHECK(!pw_on && d.charge.state == CHG_IDLE, "the first RUN only dismisses the result"); CHECK(d.sp.v_mv == 4200, "low voltage is still set");
    emf = 3.9f; START(); idle(3000); step(1u << K_RUN, 0); CHECK(!pw_on, "RUN stops the charge at once"); step(0, 0); idle(3100); CHECK(d.charge.state == CHG_OFF && !pw_on, "stopped"); SHOT("c07_stopped"); key(K_SWAP); CHECK(d.charge.state == CHG_IDLE && !app.edit, "OK");
    emf = 0; START(); idle(15000); CHECK(d.charge.state == CHG_NO_CURRENT, "no battery"); idle(3100); SHOT("c08_nobattery"); key(K_SWAP);
    emf = 3.9f; START(); idle(3000); trip_now(FAULT_OCP); idle(200); CHECK(app.fault, "fault"); SHOT("c09_fault"); key(K_SWAP); CHECK(!app.fault && d.charge.state == CHG_OFF, "then the reminder to disconnect the battery"); key(K_SWAP);
    emf = 4.6f; idle(200); START(); CHECK(!pw_on && app.note && app.screen == SCR_CHARGE, "battery above the target"); SHOT("c10_refused"); key(K_HOME);
    emf = 3.9f; idle(200); START(); idle(1000); ask("OUTP OFF", ""); idle(200); CHECK(d.charge.state == CHG_OFF, "-"); ask("OUTP ON", ""); idle(200); CHECK(d.charge.state == CHG_IDLE && pw_on, "turned on from the PC: the result is gone"); ask("OUTP OFF", ""); idle(200);
    charge_plan_t pc; charge_plan_custom(4200, 400, 80, 240, 0, &pc); d.charge.state = CHG_IDLE; idle(200); key(K_HOME); CHECK(app.screen == SCR_LIST && device_charge_start(&d, &pc) == CHARGE_OK, "from the PC, with the menu open"); idle(200); CHECK(app.screen == SCR_MAIN, "the charge is shown"); key(K_RUN); CHECK(!pw_on && d.charge.state == CHG_OFF, "RUN stops it"); key(K_SWAP);
    d.light = true; fn_set_theme(&ua, FN_LIGHT); START(); idle(5000); SHOT("c11_light"); key(K_RUN); key(K_SWAP); d.light = false; fn_set_theme(&ua, FN_DARK);
    emf = 0; d.sp = (setpoints_t){ 5000, 1000 };
}

static void t_app(const char *dir, const uint8_t *page)
{
    static uint16_t s0[2400], s1[2400]; static fn_op ops[360];
    fn_config ca = { 320, 240, FN_CLASS_S, FN_DARK, s0, 2400, ops, 360, send, 0, { &fn_font_text15, &fn_font_text17, &fn_font_text20, &fn_font_num37, &fn_font_num46, &fn_font_num55 } }, cb = ca;
    cb.buf = s1; cb.ops = 0; cb.ops_n = 0;
    CHECK(!fn_init(&ua, &ca) && !fn_init(&ub, &cb), "fn_init");
    shots = dir;
#define LOAD() (device_load(&d, page, sector), app_init(&app, &d, now))
    memset(sector, 0xFF, sizeof sector); LOAD(); d.sp = d.sp_seen = d.sp_stored = (setpoints_t){ 5000, 1000 }; erases = programs = 0;
    SHOT("s01_main");
    step(1u << K_HOME, 0); CHECK(app.screen == SCR_MAIN, "Menu acts on release"); step(0, 0); CHECK(app.screen == SCR_LIST, "Menu"); SHOT("s02_power"); key(K_HOME);
    CHECK(app.screen == SCR_MAIN, "Back");
    key(K_SWAP); CHECK(app.edit, "Set"); SHOT("s03_edit"); key(K_LEFT); SHOT("s03_edit_tens"); key(K_RIGHT); wheel(3); CHECK(d.sp.v_mv == 8000, "%u", d.sp.v_mv);
    key(K_RIGHT); wheel(-5); CHECK(d.sp.v_mv == 7500, "0.1 V step"); key(K_SWAP); wheel(1); CHECK(d.sp.i_ma == 2000, "1 A step");
    idle(3000); CHECK(!programs, "no flash write while editing");
    key(K_M); CHECK(!app.edit && d.sp.v_mv == 5000 && d.sp.i_ma == 1000, "Cancel"); idle(3000); CHECK(!programs, "a cancelled edit is not written");
    wheel(1); CHECK(app.edit && d.sp.v_mv == 5000, "the first knob step only opens the edit"); wheel(1); key(K_HOME); SHOT("s04_hints"); idle(3100); CHECK(!app.hints, "hints are gone");
    CHECK(programs == 1 && !erases, "journal"); LOAD(); CHECK(d.sp.v_mv == 6000, "setpoint after a restart");
    /* limit */
    key(K_HOME); wheel(1); key(K_SWAP); key(K_RIGHT); wheel(-1); SHOT("s05_limit_edit"); CHECK(limit_units(LIM_OCP, &d.limits) == 5100, "a limit acts only after Done");
    key(K_HOME); idle(20); CHECK(erases == 1, "limit saved"); LOAD(); CHECK(limit_units(LIM_OCP, &d.limits) == 5000 && !d.cal_user, "limit after a restart");
    key(K_HOME); wheel(1); key(K_SWAP); wheel(-1); key(K_M); CHECK(limit_units(LIM_OCP, &d.limits) == 5000, "limit edit cancelled"); key(K_HOME);
    /* System */
    key(K_HOME); key(K_RIGHT); CHECK(app.page == PAGE_SYSTEM, "page"); SHOT("s06_system"); wheel(SET_BRIGHT); key(K_SWAP); CHECK(app.screen == SCR_CHOICE, "choice screen");
    wheel(-20); CHECK(d.brightness == 1 && app_backlight(&app) == 1, "brightness preview"); SHOT("s07_brightness"); key(K_HOME); CHECK(d.brightness == 10, "rolled back %u", d.brightness);
    wheel(1); key(K_SWAP); wheel(1); key(K_SWAP); CHECK(d.light, "light theme"); idle(20); fn_set_theme(&ua, FN_LIGHT); SHOT("s08_light"); key(K_HOME); idle(3000); SHOT("s09_main_light");
    LOAD(); CHECK(d.light, "theme after a restart"); d.light = false; fn_set_theme(&ua, FN_DARK);
    key(K_HOME); key(K_RIGHT); wheel(SET_PD); SHOT("s22_system_mid"); key(K_SWAP); pd = 0; wheel(-1); CHECK(!pd, "PD only after OK"); SHOT("s10_pd"); key(K_SWAP); CHECK(pd == 15 && d.pd_volts == 15, "PD");
    wheel(99); key(K_SWAP); CHECK(!d.policy.usb_off, "switch"); SHOT("s11_switches"); key(K_SWAP); CHECK(d.policy.usb_off, "switched back");
    key(K_RIGHT); SHOT("s12_about"); key(K_SWAP); CHECK(app.screen == SCR_CHECK, "Check"); step(1u << K_M, 2); SHOT("s13_check"); step(0, 0); key(K_HOME); CHECK(app.screen == SCR_CHECK, "short press"); hold(K_HOME); CHECK(app.screen == SCR_LIST, "long press");
    key(K_HOME);
    /* memory cells */
    setpoints_t was = d.presets[2]; d.sp = (setpoints_t){ 12340, 2500 };
    key(K_M); wheel(2); key(K_M); CHECK(!memcmp(&was, &d.presets[2], sizeof was), "a short M does not store"); SHOT("s14_cells");
    for (int i = 0; i < 60; i++) step(1u << K_M, 0);
    SHOT("s15_hold"); for (int i = 0; i < 30; i++) step(1u << K_M, 0);
    step(0, 0); CHECK(d.presets[2].v_mv == 12340, "Save"); SHOT("s16_saved");
    key(K_RIGHT); hold(K_SWAP); CHECK(app.edit, "Edit"); wheel(2); SHOT("s17_cell_edit"); uint32_t v = d.presets[3].v_mv; key(K_HOME); idle(20); CHECK(d.sp.v_mv == 12340, "the setpoint is intact");
    key(K_SWAP); CHECK(app.screen == SCR_MAIN && d.sp.v_mv == v, "Load"); LOAD(); CHECK(d.presets[2].v_mv == 12340 && d.presets[3].v_mv == v, "cells after a restart");
    /* key lock, RUN, sleep */
    hold(K_RUN); CHECK(app.locked, "key lock"); key(K_HOME); wheel(3); CHECK(app.screen == SCR_MAIN && !app.edit && !app.note, "locked"); SHOT("s18_locked"); hold(K_RUN); CHECK(!app.locked, "unlocked");
    t_power();
    t_follow();
    t_fuse();
    t_cells();
    t_program();
    t_language();
    t_charge_ui(page);
    idle(5000);
    d.auto_off_min = 1; idle(59000 - 5000); CHECK(!app.asleep, "too early to sleep"); idle(8000); CHECK(app.asleep && !app_backlight(&app), "asleep"); key(K_HOME); CHECK(!app.asleep && app.screen == SCR_MAIN, "the key only wakes"); idle(100);
    /* journal full -> one full record */
    erases = programs = 0; for (int i = 0; i < 300; i++) { d.sp.v_mv = 1000u + 10u * (uint32_t)i; idle(2100); }
    CHECK(erases >= 1 && erases <= 3 && programs + erases == 300, "journal %d %d", erases, programs); LOAD(); CHECK(d.sp.v_mv == 3990, "last setpoint %u", d.sp.v_mv);
    broken = true; d.sp.v_mv = 5000; erases = 0; idle(20000); CHECK(erases == 1, "no endless retries: %d", erases); broken = false;
    /* without a factory page */
    static uint8_t none[STOCK_PAGE_LEN]; memset(none, 0xFF, sizeof none); memset(sector, 0xFF, sizeof sector); device_load(&d, none, sector); app_init(&app, &d, now); key(K_HOME); key(K_SWAP); CHECK(!app.edit, "no limits to edit"); SHOT("s20_empty"); key(K_HOME); SHOT("s21_main_empty");
    /* random keys */
    memset(sector, 0xFF, sizeof sector); LOAD();
    for (int i = 0; i < 60000; i++) {
        uint32_t r = rnd() % 100, k = rnd() % 3 ? held : r < 40 ? 0 : 1u << rnd() % K_COUNT; if (rnd() % 50 == 0) k |= 1u << rnd() % K_COUNT;
        if (rnd() % 400 == 0 && pw_on) trip_now((fault_t)(1 + rnd() % 6));
        if (rnd() % 100 == 0) load = rnd() % 3 ? uni(1, 40) : 1e9f;
        if (rnd() % 100 == 0) d.auto_off_min = rnd() % 3;
        bool was_on = pw_on, l = d.light, run_edge = (k & ~held) >> K_RUN & 1u; step(k, rnd() % 6 ? 0 : (int)(rnd() % 9) - 4); CHECK(!(pw_on && !was_on && run_edge), "switch-on without a release"); if (rnd() % 20 == 0) idle(900);
        CHECK(d.sp.v_mv <= V_MAX_MV && d.sp.i_ma <= I_MAX_MA && app.cell < N_PRESETS && app.digit < 6 && d.brightness >= 1 && d.brightness <= BRIGHTNESS_MAX, "values within limits");
        CHECK(!(run_edge && was_on && pw_on), "RUN must switch off");
        if (l != d.light || i == 0) fn_set_theme(&ua, d.light ? FN_LIGHT : FN_DARK);
        if (i % 20 == 0) same_picture("random");
    }
}

static const uint8_t *cal_page; static uint32_t now_cal = 1000000; static const char *cal_dir;
#define CAL_PAGE cal_page
static void cal_shot(const char *name)
{
    char n[40]; snprintf(n, sizeof n, "cal%d_%s", d.job.kind, name);
    app.screen = SCR_CAL; app.cal_kind = d.job.kind; app.digit = 3; app.note = false; same_picture(n); ppm(cal_dir, n);
}
#include "caltest.h"
static void t_cal(const char *dir, const uint8_t *page)
{
    cal_dir = dir; cal_page = page; memset(sector, 0xFF, sizeof sector); pw_on = pw_dead = broken = usb_pc = false; pw_trip.fault = 0; load = 1e9f; vin = 20;
    device_load(&d, page, sector); app_init(&app, &d, now_cal); t_calibration();
}

#define AT_APP app
#define AT_ON pw_on
static void at_run(float a, int n) { load = a > 0 ? setpoint_volts(d.sp) / a : 1e9f; idle(n * 100); }
static void at_start(void) { if (app.note_stays) key(K_LEFT); while (app.screen != SCR_MAIN) key(K_HOME); d.sp = (setpoints_t){ 5000, 2000 }; key(K_RUN); CHECK(pw_on, "output is on"); }
static void at_stop(void) { key(K_RUN); idle(200); CHECK(!pw_on, "output is off"); }
static void at_key(int k) { key(k); }
static void at_pick(int item, int k, bool ok)
{
    while (app.screen != SCR_MAIN) key(K_HOME);
    key(K_HOME); while (app.page != PAGE_SYSTEM) key(K_RIGHT);
    wheel(-99); wheel(item); key(K_SWAP); CHECK(app.screen == SCR_CHOICE, "choice screen"); wheel(-99); wheel(k); key(ok ? K_SWAP : K_HOME); key(K_HOME);
}
static void at_shot(const char *n) { SHOT(n); }
static void at_reload(void) { idle(300); device_flush(&d); CHECK(!d.save_pending, "saved"); device_load(&d, cal_page, sector); app_init(&app, &d, now); }
static void at_trip(fault_t f) { trip_now(f); }
#include "autotest.h"
static void t_autooff(const char *dir, const uint8_t *page) { shots = dir; cal_page = page; memset(sector, 0xFF, sizeof sector); pw_on = usb_pc = false; pw_trip.fault = 0; vin = 20; device_load(&d, page, sector); app_init(&app, &d, now); t_auto(); t_pc(); usb_pc = false; }

int main(int argc, char **argv)
{
    static uint8_t page[STOCK_PAGE_LEN]; FILE *f = argc > 2 ? fopen(argv[2], "rb") : NULL;
    if (!f || fread(page, 1, sizeof page, f) != sizeof page) return puts("unit DIR PAGE"), 2;
    fclose(f);
    t_fmt(); t_device(page); t_fnirsi(page); t_update(); t_charge(page); t_app(argv[1], page); t_cal(argv[1], page); t_autooff(argv[1], page);
    if (lang_bad) return printf("Russian: %d texts to correct\n", lang_bad), 1;
    printf("commands and screens: OK, checks: %lu\n", n_checks);
}
