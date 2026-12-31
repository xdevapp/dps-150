/* Pins and modes: as in opendps150 v0.2.1. */
#include "board.h"
#include "at32.h"

enum { ANALOG = 0x0, IN_PULL = 0x8, OUT_SLOW = 0x2, OUT_FAST = 0x3, AF = 0xB };

void pin_mode(gpio_t *g, uint32_t pin, uint32_t mode)
{
    volatile uint32_t *r = pin < 8 ? &g->cfglr : &g->cfghr;
    uint32_t s = (pin & 7u) * 4u;
    *r = (*r & ~(0xFu << s)) | mode << s;
}
void pin_set(gpio_t *g, uint32_t pin, bool high) { if (high) g->scr = BIT(pin); else g->clr = BIT(pin); }

void pin_analog(int port, uint32_t pin) { pin_mode(port ? GPIOB : GPIOA, pin, ANALOG); }
void pin_af(int port, uint32_t pin) { pin_mode(port ? GPIOB : GPIOA, pin, AF); }

/* Output off: PA1 (switch clock), PB11/PB12 (enable), PB14/PB15 (voltage/current PWM) driven low.
 * PB8 on the DPS-150 is left alone: its purpose is unknown and the bootloader does not touch it either.
 * 150P: also PB8 = 0, PC9 = 0 and range A (PC6 = PC7 = 1): only that range can carry the full current. */
void power_stage_off(void)
{
    static const uint8_t pb[4] = { 11, 12, 14, 15 };
    CRM->apb2en |= BIT(0) | BIT(2) | BIT(3) | BIT(4) | BIT(7);     /* IOMUX, GPIO A B C F */
    (void)CRM->apb2en;
#if HAS_RANGES
    GPIOC->scr = BIT(6) | BIT(7);
    pin_mode(GPIOC, 6, OUT_SLOW); pin_mode(GPIOC, 7, OUT_SLOW);
    pin_set(GPIOC, 9, false); pin_mode(GPIOC, 9, OUT_SLOW);
    pin_set(GPIOB, 8, false); pin_mode(GPIOB, 8, OUT_SLOW);
#endif
    pin_set(GPIOA, 1, false);
    for (int i = 0; i < 4; i++) pin_set(GPIOB, pb[i], false);
    pin_mode(GPIOA, 1, OUT_SLOW);
    for (int i = 0; i < 4; i++) pin_mode(GPIOB, pb[i], OUT_SLOW);
}

/* ---- clocks: HICK 8 MHz / 2 * 36 = 144 MHz; APB 72 MHz (timers 144), ADC 18, USB 48 */
#define CFG_MASK (0xFu << 4 | 7u << 8 | 7u << 11 | 3u << 14 | BIT(16) | BIT(17) | 0xFu << 18 | 3u << 22 | BIT(27) | BIT(28) | 3u << 29)
#define CFG_VALUE (4u << 8 | 4u << 11 | 1u << 14 | 3u << 18 | 2u << 29 | BIT(22) | BIT(27))

void clock_init(void)
{
    FLASH_PSR = (FLASH_PSR & ~7u) | 4u | BIT(4);                    /* 4 wait cycles, prefetch */
    CRM->ctrl |= BIT(0);
    while (!(CRM->ctrl & BIT(1))) { }
    CRM->misc2 &= ~BIT(9);
    CRM->cfg &= ~3u;
    while (CRM->cfg & 0xCu) { }
    CRM->ctrl &= ~BIT(24);
    while (CRM->ctrl & BIT(25)) { }
    CRM->cfg = (CRM->cfg & ~CFG_MASK) | CFG_VALUE;
    CRM->ctrl |= BIT(24);
    while (!(CRM->ctrl & BIT(25))) { }
    CRM->misc2 |= 3u << 4;                                          /* smooth frequency switch */
    CRM->cfg = (CRM->cfg & ~3u) | 2u;
    while ((CRM->cfg & 0xCu) != 0x8u) { }
    CRM->misc2 &= ~(3u << 4);
    SYST_RVR = SYSCLK_HZ / 1000u - 1u;
    SYST_CVR = 0;
    SYST_CSR = 7;
}

static volatile uint32_t ms;
void SysTick_Handler(void);
void SysTick_Handler(void) { ms++; buzzer_tick(); power_watch(); }
uint32_t millis(void) { return ms; }
void delay_ms(uint32_t n) { uint32_t t = ms; while (ms - t <= n) { } }     /* at least n */
void delay_us(uint32_t us)
{
    uint32_t n = us * (SYSCLK_HZ / 3000000u);                       /* one loop pass takes at least 3 clocks */
    __asm volatile("1: subs %0, #1\n bne 1b" : "+r"(n) : : "cc");
}

/* ---- keys, encoder */
static gpio_t *const key_port[KEY_COUNT] = { GPIOB, GPIOB, GPIOB, GPIOB, GPIOB, GPIOC, GPIOF };
static const uint8_t key_pin[KEY_COUNT] = { 3, 4, 5, 13, 7, 15, 6 };

uint32_t keys_raw(void)
{
    uint32_t m = 0;
    for (int i = 0; i < KEY_COUNT; i++) if (!(key_port[i]->idt & BIT(key_pin[i]))) m |= BIT(i);
    return m;
}

static volatile int32_t enc_quarter;
static uint8_t enc_state;
static uint8_t enc_ab(void) { uint32_t c = GPIOC->idt; return (uint8_t)((c >> 13 & 1u) << 1 | (c >> 14 & 1u)); }

void EXINT15_10_Handler(void);
void EXINT15_10_Handler(void)
{
    static const int8_t step[16] = { 0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0 };  /* contact bounce gives 0 */
    EXINT->intsts = BIT(13) | BIT(14);
    uint8_t s = enc_ab();
    enc_quarter += step[enc_state << 2 | s];
    enc_state = s;
}
int32_t encoder_steps(void)                                         /* two transitions per detent, rounded down */
{
    int32_t q = enc_quarter;
    return (q - (q & 1)) / 2;
}

void backlight(uint32_t level) { TMR4->c1dt = (level > 15 ? 15 : level) * 30u; }

void board_init(void)
{
    /* SWD only: frees PB3, PB4, PA15 */
    IOMUX->remap = (IOMUX->remap & ~(7u << 24)) | 2u << 24;
    IOMUX->remap7 = (IOMUX->remap7 & ~(7u << 16)) | 2u << 16;
    for (int i = 0; i < KEY_COUNT; i++) { pin_set(key_port[i], key_pin[i], true); pin_mode(key_port[i], key_pin[i], IN_PULL); }

    for (uint32_t p = 13; p <= 14; p++) { pin_set(GPIOC, p, false); pin_mode(GPIOC, p, IN_PULL); }
    IOMUX->exintc[3] = (IOMUX->exintc[3] & ~(0xFFu << 4)) | 2u << 4 | 2u << 8;
    enc_state = enc_ab();
    EXINT->polcfg1 |= BIT(13) | BIT(14);
    EXINT->polcfg2 |= BIT(13) | BIT(14);
    EXINT->intsts = BIT(13) | BIT(14);
    EXINT->inten |= BIT(13) | BIT(14);
    irq_on(IRQ_EXINT15_10);

    /* backlight PB6: TMR4 CH1, 2 kHz, inverted, as in the factory firmware */
    CRM->apb1en |= BIT(2);
    (void)CRM->apb1en;
    TMR4->ctrl1 = 0; TMR4->div = 143; TMR4->pr = 500; TMR4->cm1 = 0x78; TMR4->c1dt = 0; TMR4->cctrl = 3; TMR4->ctrl1 = 0x81;
    pin_mode(GPIOB, 6, AF);

    /* buzzer PB9: TMR11 CH1, 1 MHz timer clock */
    CRM->apb2en |= BIT(21);
    (void)CRM->apb2en;
    IOMUX->remap3 &= ~(0xFu << 8);
    TMR11->ctrl1 = 0; TMR11->div = 143; TMR11->pr = 499; TMR11->c1dt = 0; TMR11->cm1 = 0x68; TMR11->cctrl = 1;
    TMR11->swevt = 1; TMR11->ctrl1 = 0x81;
    pin_mode(GPIOB, 9, AF);
}

/* ---- USB-PD voltage request: CFG2 = PA15, CFG3 = PF7. CH224K: 9 V = 00, 12 V = 01, 15 V = 11, 20 V = 10; CH224A (150P): 20 V = 11, 28 V = 10 */
void hw_pd_request(uint32_t volts);
void hw_pd_request(uint32_t volts)
{
#if HAS_RANGES
    const bool a = volts == 20 || volts == 28, f = volts == 12 || volts == 20;
#else
    const bool a = volts == 15 || volts == 20, f = volts == 12 || volts == 15;
#endif
    /* raise PA15 last and lower it first: then no code of a higher voltage appears between the two writes */
    if (!a) pin_set(GPIOA, 15, false);
    pin_set(GPIOF, 7, f);
    if (a) pin_set(GPIOA, 15, true);
    pin_mode(GPIOA, 15, OUT_SLOW);
    pin_mode(GPIOF, 7, OUT_SLOW);
}

/* ---- buzzer: SysTick steps through the notes, volume = duty cycle */
static struct { note_t note[MELODY_MAX_NOTES]; int len, idx; uint16_t left, gap; uint8_t vol; } seq;

static void tone(uint32_t hz, uint32_t vol)
{
    if (!hz || !vol) { TMR11->c1dt = 0; return; }
    uint32_t period = 1000000u / (hz < 20 ? 20 : hz), duty = period * (vol > 100 ? 100 : vol) / 200u;
    TMR11->pr = period - 1u;
    TMR11->c1dt = duty ? duty : 1u;
    if (TMR11->cval >= period) TMR11->cval = 0;
}
void buzzer_play(const note_t *n, int count, uint8_t volume)
{
    uint32_t p = irq_lock();
    if (count > MELODY_MAX_NOTES) count = MELODY_MAX_NOTES;
    for (int i = 0; i < count; i++) seq.note[i] = n[i];
    seq.len = count; seq.idx = 0; seq.left = 0; seq.vol = volume;
    irq_unlock(p);
}
bool buzzer_busy(void) { uint32_t p = irq_lock(); bool b = seq.idx < seq.len || seq.left; irq_unlock(p); return b; }
void buzzer_tick(void)
{
    if (seq.left) {
        seq.left--;
        if (seq.gap && seq.left == seq.gap) tone(0, 0);
        if (seq.left) return;
    }
    if (seq.idx >= seq.len) { TMR11->c1dt = 0; return; }
    note_t n = seq.note[seq.idx++];
    seq.left = n.ms ? n.ms : 1;
    seq.gap = seq.len > 1 ? (n.ms / 8 < 15 ? n.ms / 8 : 15) : 0;    /* keeps equal notes from merging */
    tone(n.hz, seq.vol);
}

/* ---- ST7789 display, SPI1 36 MHz transmit only: PA5 SCK, PA7 MOSI, PB0 RST, PB2 CS, PB10 DC */
enum { SPI_EN = BIT(6), SPI_16 = BIT(11), SPI_BASE = BIT(15) | BIT(14) | BIT(9) | BIT(8) | BIT(2) | BIT(1) | BIT(0) };

/* command, number of parameters, parameters (as in the factory firmware) */
static const uint8_t lcd_setup[] = {
    0x36, 1, 0x60, 0x3A, 1, 0x05, 0xB2, 5, 0x0C, 0x0C, 0x00, 0x33, 0x33, 0xB7, 1, 0x35, 0xBB, 1, 0x28, 0xC0, 1, 0x2C,
    0xC2, 1, 0x01, 0xC3, 1, 0x0B, 0xC4, 1, 0x20, 0xC6, 1, 0x0F, 0xD0, 2, 0xA4, 0xA1,
    0xE0, 14, 0xD0, 0x01, 0x08, 0x0F, 0x11, 0x2A, 0x36, 0x55, 0x44, 0x3A, 0x0B, 0x06, 0x11, 0x20,
    0xE1, 14, 0xD0, 0x02, 0x07, 0x0A, 0x0B, 0x18, 0x34, 0x43, 0x4A, 0x2B, 0x1B, 0x1C, 0x22, 0x1F,
};

static inline void lcd_put(uint32_t v) { while (!(SPI1->sts & BIT(1))) { } SPI1->dt = v; }
static void lcd_idle(void) { while (!(SPI1->sts & BIT(1))) { } while (SPI1->sts & BIT(7)) { } }
static void lcd_cmd(uint8_t cmd)
{
    /* A CS pulse before every command resets the ST7789 bit counter; without it one glitch on SCK
     * shifts everything that follows. The delays are required: without them the screen stays white (noted in opendps150). */
    lcd_idle();
    delay_us(2);
    pin_set(GPIOB, 2, true); delay_us(1);
    pin_set(GPIOB, 2, false); delay_us(1);
    pin_set(GPIOB, 10, false);
    lcd_put(cmd);
    lcd_idle();
    pin_set(GPIOB, 10, true);
}
static void lcd_settings(void)
{
    for (uint32_t i = 0; i < sizeof lcd_setup; ) {
        lcd_cmd(lcd_setup[i++]);
        for (uint32_t n = lcd_setup[i++]; n; n--) lcd_put(lcd_setup[i++]);
    }
}
static void lcd_frame16(bool on)
{
    lcd_idle();
    SPI1->ctrl1 = SPI_BASE | (on ? SPI_16 : 0u);
    SPI1->ctrl1 = SPI_BASE | (on ? SPI_16 : 0u) | SPI_EN;
}
void lcd_write(void *user, int x, int y, int w, int h, const uint16_t *px)
{
    (void)user;
    if (w <= 0 || h <= 0) return;
    int x1 = x + w - 1, y1 = y + h - 1;
    lcd_cmd(0x2A); lcd_put((uint32_t)x >> 8); lcd_put(x & 255); lcd_put((uint32_t)x1 >> 8); lcd_put(x1 & 255);
    lcd_cmd(0x2B); lcd_put((uint32_t)y >> 8); lcd_put(y & 255); lcd_put((uint32_t)y1 >> 8); lcd_put(y1 & 255);
    lcd_cmd(0x2C);
    lcd_frame16(true);
    for (int n = w * h; n; n--) lcd_put(*px++);
    lcd_frame16(false);
    usb_poll();                                                     /* a full frame takes long: USB must keep being served */
}
void lcd_refresh(void)
{
    lcd_cmd(0x11);
    delay_ms(5);
    lcd_settings();
    lcd_cmd(0x13); lcd_cmd(0x20); lcd_cmd(0x38); lcd_cmd(0x29);
}
void lcd_sleep(void) { lcd_cmd(0x28); lcd_cmd(0x10); delay_ms(120); }
void lcd_init(void)
{
    CRM->apb2en |= BIT(12);
    (void)CRM->apb2en;
    pin_set(GPIOB, 2, false); pin_set(GPIOB, 10, true); pin_set(GPIOB, 0, true);
    pin_mode(GPIOB, 0, OUT_FAST); pin_mode(GPIOB, 2, OUT_FAST); pin_mode(GPIOB, 10, OUT_FAST);
    pin_mode(GPIOA, 5, AF); pin_mode(GPIOA, 7, AF);
    lcd_frame16(false);
    delay_ms(120);
    pin_set(GPIOB, 0, false); delay_ms(50);
    pin_set(GPIOB, 0, true); delay_ms(50);
    lcd_cmd(0x11);
    delay_ms(120);
    lcd_settings();
    /* 0x29 (display on) is sent after the first frame: lcd_refresh() in main */
}
