/* The device without hardware, for checking PC programs: the real core/ code behind a virtual serial port.
 * sim FILE [ohms]: FILE is a 256 KB flash image (DPS-150P) or the factory settings page (DPS-150);
 * ohms is the load. The first line printed is the path of the port.
 * A third argument is a file for the image a PC program installs (core/update.c); after that the device starts again, unchanged.
 * Lines starting with '!' are bench events: "!LOAD ohms", "!KEY" (output off by key), "!TRIP n" (fault_t). */
#define _GNU_SOURCE
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <math.h>
#include "device.h"
#include "fnirsi.h"
#include "range.h"
#include "shot.h"
#include "fn_fonts.h"
#include "appflash.h"

static uint8_t rom[0x40000], sector[0x800];
static bool on; static trip_t trip; static setpoints_t sp; static calibration_t cal; static float load = 100.0f;
void hw_uid(uint32_t u[3]) { u[0] = 0x51300000u; u[1] = HAS_RANGES; u[2] = 1; }
const uint8_t *hw_flash(uint32_t a) { return a >= SECTOR_ADDR && a < SECTOR_ADDR + 0x800 ? sector + (a - SECTOR_ADDR) : rom + (a - 0x08000000u); }
bool hw_sector_program(uint32_t off, const uint8_t *p, uint32_t n) { memcpy(sector + off, p, n); return true; }
bool hw_sector_write(const uint8_t *p, uint32_t n) { memset(sector, 0xFF, sizeof sector); memcpy(sector, p, n); return true; }
bool hw_bootloader_known(void) { return false; }
bool hw_updater_known(void) { return !HAS_RANGES; }
void hw_pd_request(uint32_t v) { (void)v; }
void hw_play(const note_t *n, int c, uint8_t v) { (void)n; (void)c; (void)v; }
bool hw_output_on(void) { trip.fault = 0; return on = true; }
void hw_output_off(void) { on = false; }
bool hw_output_is_on(void) { return on; }
void hw_power_set(setpoints_t s, const limits_t *l, const calibration_t *c) { (void)l; sp = s; cal = *c; }
trip_t hw_trip(void) { return trip; }
void hw_trip_clear(void) { trip.fault = 0; }
#if HAS_RANGES
void hw_range_floor(range_t r) { (void)r; }
#endif
bool hw_usb_host(void) { return true; }

static uint32_t ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }
static float unmap(const linear_t *l, float y) { return (y - l->d) / l->k; }
static void pins(float pin[PIN_COUNT])
{
    float v = on ? setpoint_volts(sp) : 0, lim = setpoint_amps(sp), i = v / load; bool cc = i > lim;
    if (cc) { i = lim; v = i * load; }
    float vs = setpoint_volts(sp); int s = vs < cal.v_meas.t1 ? 0 : vs < cal.v_meas.t2 ? 1 : 2;
    memset(pin, 0, sizeof(float) * PIN_COUNT);
    pin[PIN_VIN] = 20.0f / VIN_DIVIDER; pin[PIN_VOUT] = unmap(&cal.v_meas.seg[s], v);
    pin[PIN_IOUT] = unmap(&cal.i_meas.seg[0], i);
    if (pin[PIN_IOUT] >= I_MEAS_PIN_THRESHOLD) pin[PIN_IOUT] = unmap(&cal.i_meas.seg[1], i);
    pin[PIN_TEMP] = 1.65f; pin[PIN_STATUS] = on && !cc ? 3.3f : 0.1f;
#if HAS_RANGES
    static range_t r = RANGE_A;
    r = on ? range_next(r, i) : RANGE_A;
    pin[PIN_UA] = unmap(&cal.i_ua, i); pin[PIN_MA] = unmap(&cal.i_ma, i); pin[PIN_W_UA + r] = 1.0f;
#endif
}

static int m;
static bool put(const char *s, uint32_t n)
{
    while (n) {
        struct pollfd p = { m, POLLOUT, 0 };
        if (poll(&p, 1, 100) <= 0) return false;
        ssize_t k = write(m, s, n);
        if (k <= 0) return false;
        s += k; n -= (uint32_t)k;
    }
    return true;
}
static void frame_send(const uint8_t *p, uint32_t n, bool must) { (void)must; (void)put((const char *)p, n); }
static void upd_send(const uint8_t *p, uint32_t n) { (void)put((const char *)p, n); }
static int cut;                                             /* "!CUT n": a key press aborts the next n screenshots */
static bool stop(void) { return cut > 0; }
static void lcd(void *u, int x, int y, int w, int h, const uint16_t *px) { (void)u; (void)x; (void)y; (void)w; (void)h; (void)px; }

int main(int argc, char **argv)
{
    static device_t d; static char line[320], text[256]; static app_t app; static fn_ctx ui;
    static uint16_t strip[FN_STRIP_BYTES / 2]; static fn_op ops[360];
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    memset(rom, 0xFF, sizeof rom); memset(sector, 0xFF, sizeof sector);
#if HAS_RANGES
    if (!f || fread(rom, 1, sizeof rom, f) != sizeof rom) return fputs("need a 256 KB flash image\n", stderr), 2;
#else
    if (!f || fread(rom + (STOCK_PAGE_ADDR - 0x08000000u), 1, STOCK_PAGE_LEN, f) != STOCK_PAGE_LEN) return fputs("need a factory settings page\n", stderr), 2;
#endif
    fclose(f);
    if (argc > 2) load = strtof(argv[2], NULL);
    m = posix_openpt(O_RDWR | O_NOCTTY);
    if (m < 0 || grantpt(m) || unlockpt(m)) return perror("pty"), 2;
    int keep = open(ptsname(m), O_RDWR | O_NOCTTY);         /* keeps the port alive while no program has it open */
    struct termios t; tcgetattr(keep, &t); cfmakeraw(&t); tcsetattr(keep, TCSANOW, &t);
    fcntl(m, F_SETFL, O_NONBLOCK);
    puts(ptsname(m)); fflush(stdout);
    device_load(&d, hw_flash(STOCK_PAGE_ADDR), sector);
    if (!d.has_cal || !d.has_limits) return fputs("no calibration in the file\n", stderr), 2;
    fn_config cfg = { 320, 240, FN_CLASS_S, FN_DARK, strip, FN_STRIP_BYTES / 2, ops, 360, lcd, 0, { &fn_font_text15, &fn_font_text17, &fn_font_text20, &fn_font_num37, &fn_font_num46, &fn_font_num55 } };
    if (fn_init(&ui, &cfg)) return 2;
    app_init(&app, &d, ms());
    static fnirsi_t fn; fnirsi_init(&fn, frame_send);
    size_t n = 0;
    for (uint32_t seen = ms();;) {
        struct pollfd p = { m, POLLIN, 0 };
        poll(&p, 1, 5);
        uint32_t now = ms(); out_t o;
        if (now - seen >= 100) {
            float pin[PIN_COUNT];
            seen += 100; pins(pin); device_measure(&d, pin, now);
            if (d.stream) { out_init(&o, text, sizeof text); device_stream(&d, &o); if (write(m, text, o.n) < 0) d.stream = false; }
        }
        for (char c; read(m, &c, 1) == 1;) {
            if (fnirsi_feed(&fn, &d, (uint8_t)c, now)) { n = 0; continue; }
            if (c != '\n' && c != '\r') { if (n < sizeof line - 1) line[n++] = c; continue; }
            line[n] = 0;
            if (line[0] == '!') {
                if (!strncmp(line, "!LOAD ", 6)) load = strtof(line + 6, NULL);
                else if (!strncmp(line, "!CUT ", 5)) cut = atoi(line + 5);
                else if (!strcmp(line, "!KEY")) device_off(&d, WHY_KEY);
                else if (!strncmp(line, "!TRIP ", 6)) { on = false; trip = (trip_t){ .fault = (uint8_t)atoi(line + 6) }; }
            } else if (n) {
                out_init(&o, text, sizeof text); device_line(&d, line, n, &o);
                if (o.n && write(m, text, o.n) < 0) return perror("write"), 1;
            }
            if (d.shot_request) { d.shot_request = false; shot_send(&ui, &app, put, stop); if (cut) cut--; }
            n = 0;
        }
        if (d.update_request) {
            static update_t up; update_init(&up, upd_send);
            d.update_request = false; device_flush(&d); fnirsi_update_reply(&fn, UPDATER_READY);
            while (!up.done) { struct pollfd q = { m, POLLIN, 0 }; poll(&q, 1, 5); for (char c; read(m, &c, 1) == 1;) update_feed(&up, (uint8_t)c, ms()); }
            FILE *w = argc > 3 ? fopen(argv[3], "wb") : NULL;
            if (w) { fwrite(app_rom, 1, up.size, w); fclose(w); }
            device_load(&d, hw_flash(STOCK_PAGE_ADDR), sector); fnirsi_init(&fn, frame_send); n = 0; seen = ms();
        }
        input_t in = { 0, 0, 0, 0, now };
        app_step(&app, &in);
        fnirsi_poll(&fn, &d, true, now);
        device_apply(&d); device_poll(&d, now, false);
    }
}
