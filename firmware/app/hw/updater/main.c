/* The updater: a program of its own, linked to run from RAM (updater.ld) and carried inside the firmware as data.
 * It takes the new image over USB (core/update.h) and writes it over the application. It can write only from APP_ADDR
 * up to UPDATER_ADDR: the factory bootloader, the settings and the factory calibration are out of its reach.
 * All interrupt handlers and constants are in RAM: the flash is being erased while it runs. */
#include "board.h"
#include "update.h"
#include "flash_ops.h"
#include <string.h>

void Fault_Handler(void), DMA1_CH1_Handler(void), TMR9_Handler(void);
void DMA1_CH1_Handler(void) { Fault_Handler(); }
void TMR9_Handler(void) { Fault_Handler(); }
void power_watch(void) { }                                          /* board.c: nothing to watch, the power stage is off */

bool hw_app_write(uint32_t off, const uint8_t *d, uint32_t n)
{
    if (off % UPD_SECTOR || off >= APP_ROOM || n > UPD_SECTOR) return false;
    return flash_sector(APP_ADDR + off, d, n);
}
const uint8_t *hw_app(uint32_t off) { return (const uint8_t *)(APP_ADDR + off); }

enum { GUARD_AT = 8, GUARD_LEN = 64 };
static void guard(uint8_t g[GUARD_AT + GUARD_LEN])
{
    const uint32_t v[2] = { 0x20007FF0u, (APP_ADDR + GUARD_AT) | 1u };
    memcpy(g, v, sizeof v);
    memcpy(g + GUARD_AT, (const uint8_t *)((uintptr_t)updater_start & ~1u), GUARD_LEN);
}
static bool guarded(void)
{
    uint8_t g[GUARD_AT + GUARD_LEN];
    guard(g);
    return !memcmp(hw_app(0), g, sizeof g);
}
bool hw_app_guard(void)
{
    uint8_t g[GUARD_AT + GUARD_LEN];
    guard(g);
    return guarded() || hw_app_write(0, g, sizeof g);
}

static void send(const uint8_t *p, uint32_t n) { (void)usb_write((const char *)p, n); }

/* The bar on the screen that main.c of the firmware has drawn; after a power loss, on a black screen */
static void bar(uint32_t done, uint32_t all)
{
    static uint16_t px[UPDATE_BAR_W];
    const int w = all ? (int)(done * UPDATE_BAR_W / all) : 0;
    for (int i = 0; i < UPDATE_BAR_W; i++) px[i] = i < w ? 0xF507 : 0x2945;
    for (int y = 0; y < UPDATE_BAR_H; y++) lcd_write(0, UPDATE_BAR_X, UPDATE_BAR_Y + y, UPDATE_BAR_W, 1, px);
}
static void screen(void)
{
    static uint16_t black[320];
    board_init();
    lcd_init();
    for (int y = 0; y < 240; y++) lcd_write(0, 0, y, 320, 1, black);
    lcd_refresh();
    backlight(10);
}

int main(void)
{
    static update_t u;
    const bool again = guarded();
    update_init(&u, send);
    if (again) screen();                                            /* 0.35 s of delays: USB is started after them */
    bar(0, 0);
    usb_init();
    for (uint32_t shown = 0, done_at = 0;;) {
        usb_poll();
        for (int c; (c = usb_read()) >= 0; ) update_feed(&u, (uint8_t)c, millis());
        if (u.begun && u.next != shown) { shown = u.next; bar(shown, u.size); }
        if (!u.done) { done_at = millis(); continue; }
        if (millis() - done_at > 300) { usb_detach(); delay_ms(50); SCB_AIRCR = 0x05FA0004u; for (;;) { } }    /* the answer has gone out */
    }
}
