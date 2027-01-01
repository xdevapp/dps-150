/* After start the output is always off; only RUN or OUTPut ON turns it on. */
#include "at32.h"
#include "board.h"
#include "device.h"
#include "fnirsi.h"
#include "fn_fonts.h"
#include "input.h"
#include "app.h"
#include "shot.h"
#include <string.h>

void hw_uid(uint32_t uid[3]) { memcpy(uid, UID, 12); }
const uint8_t *hw_flash(uint32_t addr) { return (const uint8_t *)addr; }
bool hw_bootloader_known(void) { return bootloader_known(); }
void hw_play(const note_t *n, int count, uint8_t volume) { buzzer_play(n, count, volume); }

bool hw_usb_host(void) { return usb_configured(); }

static device_t dev;
static app_t app;
static fn_ctx ui;
static fnirsi_t fnirsi;

static void frame_send(const uint8_t *p, uint32_t n, bool must)
{
    if (must) usb_write((const char *)p, n); else usb_write_try((const char *)p, n);
}
static bool frame_byte(uint8_t c) { return fnirsi_feed(&fnirsi, &dev, c, millis()); }

static void lcd_state(bool sleep)
{
    if (sleep) { backlight(0); lcd_sleep(); return; }
    lcd_refresh();
    fn_frame(&ui, app_draw, &app);
}

/* A screenshot takes a fraction of a second and the screen state stands still meanwhile. Protections run in the interrupt; a key press aborts the screenshot, so the press is not lost */
static uint32_t shot_at;
static bool shot_stop(void)
{
    power_alive();
    return (keys_raw() & (BIT(KEY_VBUS) - 1u)) || millis() - shot_at > 1000;
}

int main(void)
{
    static const note_t startup[3] = { { 1319, 70 }, { 1568, 70 }, { 2093, 110 } };
    static uint16_t strip[FN_STRIP_BYTES / 2];
    static fn_op ops[360];
    static debouncer_t keys;
    static char line[320], text[256];

    board_init();
    device_load(&dev, (const uint8_t *)STOCK_PAGE_ADDR, (const uint8_t *)SECTOR_ADDR);
    hw_pd_request(dev.pd_volts);
    adc_init();
    if (dev.has_cal && dev.has_limits) power_init(dev.sp, &dev.limits, &dev.cal_now);
    lcd_init();                             /* 0.35 s of delays: USB is started after them */
    usb_init();
    fn_config cfg = { 320, 240, FN_CLASS_S, FN_DARK, strip, FN_STRIP_BYTES / 2, ops, 360, lcd_write, 0,
                      { &fn_font_text15, &fn_font_text17, &fn_font_text20, &fn_font_num37, &fn_font_num46, &fn_font_num55 } };
    bool light = dev.light, asleep = false;
    cfg.theme = light ? FN_LIGHT : FN_DARK;
    if (fn_init(&ui, &cfg)) for (;;) usb_poll();
    app_init(&app, &dev, millis());
    fnirsi_init(&fnirsi, frame_send);
    fn_frame(&ui, app_draw, &app);
    lcd_refresh();
    buzzer_play(startup, 3, dev.sound.volume);

    uint32_t drawn = 0, measured = millis(), refreshed = millis();
    int32_t enc = encoder_steps();
    for (;;) {
        power_alive();
        usb_poll();
        uint32_t now = millis();
        if (now - measured >= 100) {
            float pin[PIN_COUNT];
            measured = now;
            adc_slow(pin);
            device_measure(&dev, pin, now);
            if (!usb_open()) dev.stream = false;        /* port closed: the next program starts without the stream */
            if (dev.stream) {
                out_t o;
                out_init(&o, text, sizeof text);
                device_stream(&dev, &o);
                usb_write_try(text, (uint32_t)o.n);
            }
        }
        key_events_t ev = debounce_update(&keys, keys_raw() & (BIT(KEY_VBUS) - 1u), now);
        int32_t e = encoder_steps();
        input_t in = { ev.held, ev.pressed, ev.released, e - enc, now };
        enc = e;
        app_step(&app, &in);

        for (int n; (n = usb_line(line, sizeof line, frame_byte)) > 0; ) {
            out_t o;
            out_init(&o, text, sizeof text);
            device_line(&dev, line, (size_t)n, &o);
            usb_write(text, (uint32_t)o.n);
        }
        fnirsi_poll(&fnirsi, &dev, usb_open(), now);
        if (dev.shot_request) {
            dev.shot_request = false;
            shot_at = millis();
            shot_send(&ui, &app, usb_write, shot_stop);
        }
        device_apply(&dev);
        device_poll(&dev, now, app.edit || app.screen == SCR_CHOICE);
        if (dev.boot_request) {
            hw_output_off();
            device_flush(&dev);
            for (uint32_t t = millis(); millis() - t < 100; ) usb_poll();   /* let the reply go out */
            bootloader_enter();
        }

        if (dev.update_request) {
            dev.update_request = false;
            hw_output_off();
            device_flush(&dev);
            if (asleep) lcd_refresh();
            backlight(app_backlight(&app) ? app_backlight(&app) : 8);
            fn_frame(&ui, update_draw, &app);
            const bool ok = updater_store();
            fnirsi_update_reply(&fnirsi, ok ? UPDATER_READY : UPDATER_FAILED);
            for (uint32_t t = millis(); millis() - t < 100; ) usb_poll();
            if (ok) { usb_detach(); delay_ms(50); updater_enter(); }
            asleep = false; app.asleep = false;
            fn_frame(&ui, app_draw, &app);
        }

        if (app.asleep != asleep) { asleep = app.asleep; lcd_state(asleep); }
        if (asleep) { __asm volatile("wfi"); continue; }
        backlight(app_backlight(&app));
        if (dev.light != light) { light = dev.light; fn_set_theme(&ui, light ? FN_LIGHT : FN_DARK); }
        if (ev.pressed || ev.released || in.turned || now - drawn >= 50) {
            drawn = now;
            app.check.usb = usb_configured();
            app.check.port = usb_open();
            fn_update(&ui, app_draw, &app);
        }
        if (now - refreshed >= 10000) { refreshed = now; lcd_refresh(); }
    }
}
