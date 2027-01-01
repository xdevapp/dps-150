/* DPS-150 or DPS-150P board (core/model.h): clocks, safe state of the power stage, keys, encoder, backlight, buzzer, display. */
#ifndef BOARD_H
#define BOARD_H
#include <stdbool.h>
#include <stdint.h>
#include "at32.h"
#include "meas.h"
#include "melody.h"
#include "range.h"
#include "setpoint.h"
#include "stock.h"

#define SYSCLK_HZ 144000000u

/* Bit order of keys_raw(). VBUS (PF6) is not a key. */
enum { KEY_HOME, KEY_M, KEY_LEFT, KEY_RIGHT, KEY_SWAP, KEY_RUN, KEY_VBUS, KEY_COUNT };

void power_stage_off(void);             /* first thing after reset and on any fault */
void clock_init(void);
uint32_t millis(void);
void delay_ms(uint32_t ms);
void delay_us(uint32_t us);

void pin_mode(gpio_t *g, uint32_t pin, uint32_t mode);
void pin_set(gpio_t *g, uint32_t pin, bool high);
void pin_analog(int port, uint32_t pin);    /* port: 0 = A, 1 = B */
void pin_af(int port, uint32_t pin);

#if HAS_RANGES
range_t power_range(bool *steady);          /* active range; steady: the settling time has passed */
#endif

void adc_init(void);
uint32_t adc_updates(void);
void adc_slow(float pin[PIN_COUNT]);        /* 100 ms average, V at the pins */

void power_init(setpoints_t s, const limits_t *l, const calibration_t *c);
void power_protect(const float pin[PIN_COUNT]);
void power_watch(void);
void power_alive(void);                     /* call on every pass of the main loop */

void board_init(void);
uint32_t keys_raw(void);                /* 1 = pressed */
int32_t encoder_steps(void);            /* detents since start */
void backlight(uint32_t level);         /* 0..15 */

void buzzer_play(const note_t *n, int count, uint8_t volume);
bool buzzer_busy(void);
void buzzer_tick(void);                 /* call every millisecond */

void lcd_init(void);
void lcd_refresh(void);                 /* re-sends the settings without a reset: recovery after a glitch */
void lcd_sleep(void);                   /* lcd_refresh() wakes it */
void lcd_write(void *user, int x, int y, int w, int h, const uint16_t *px);

void usb_init(void);
void usb_poll(void);
int usb_line(char *buf, int cap, bool (*binary)(uint8_t c));       /* length of a complete line, or -1 */
bool usb_write(const char *s, uint32_t n);
void usb_write_try(const char *s, uint32_t n);          /* does not wait; data that does not fit is dropped */
bool usb_configured(void), usb_open(void);

int usb_read(void);                     /* a byte, or -1 */
void usb_detach(void);

bool updater_store(void);               /* the copy of the updater in its place in flash; stalls the core, output off */
void updater_enter(void) __attribute__((noreturn));
enum { UPDATE_BAR_X = 16, UPDATE_BAR_Y = 150, UPDATE_BAR_W = 288, UPDATE_BAR_H = 12 };     /* drawn by the updater on the screen the firmware leaves */

bool bootloader_known(void);
void bootloader_enter(void) __attribute__((noreturn));
#endif
