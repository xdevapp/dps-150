/* Continuous measurement: TMR1 triggers the ADC 10 000 times/s (5 channels; 150P: 8 000 times/s, 7 channels), DMA fills a circular buffer,
 * and the interrupt at every half buffer (5 ms) averages the samples and checks the protections. Chain from opendps150 v0.2.1. */
#include "at32.h"
#include "board.h"

#if HAS_RANGES                          /* 7 channels of 14 us each do not fit into 100 us: 8 000 times/s */
#define SCANS 40u
#define SCAN_US 125u
#else
#define SCANS 50u                       /* per half buffer: 5 ms */
#define SCAN_US 100u
#endif
#define SLOW_HALVES 20u                 /* 100 ms, for the screen and SCPI */
#define LSB (3.3f / 65536.0f)           /* averages are in 1/16 of an ADC count */

static volatile uint16_t buf[2][SCANS][ADC_COUNT];
static volatile uint32_t slow[ADC_COUNT];
static volatile uint32_t updates;
#if HAS_RANGES
static volatile uint8_t slow_cnt[3];
#endif

void DMA1_CH1_Handler(void);
void DMA1_CH1_Handler(void)
{
    static uint32_t acc[ADC_COUNT], n;
    uint32_t sts = DMA1->sts;
    DMA1->clr = 0xF;
    if (!(sts & (BIT(1) | BIT(2)))) return;
    const volatile uint16_t (*b)[ADC_COUNT] = buf[sts & BIT(1) ? 1 : 0];
    float pin[PIN_COUNT];
    n++;
#if HAS_RANGES
    static uint8_t cnt[3];
    static const uint8_t ch[3] = { PIN_UA, PIN_MA, PIN_IOUT };
    bool steady;
    range_t r = power_range(&steady);
    for (int k = 0; k < 3; k++) pin[PIN_W_UA + k] = k == (int)r ? 1.0f : 0.0f;
#endif
    for (int c = 0; c < ADC_COUNT; c++) {
        uint32_t s = 0;
        for (uint32_t k = 0; k < SCANS; k++) s += b[k][c] & 0xFFFu;
        pin[c] = (float)(s * 16u / SCANS) * LSB;
#if HAS_RANGES
        if (c == PIN_UA || c == PIN_MA || c == PIN_IOUT) {          /* current: only in its own range and after the range has settled */
            if (steady && c == ch[r]) { acc[c] += s; cnt[r]++; }
            continue;
        }
#endif
        acc[c] += s;
        if (n == SLOW_HALVES) { slow[c] = acc[c] * 16u / (SCANS * SLOW_HALVES); acc[c] = 0; }
    }
#if HAS_RANGES
    if (n == SLOW_HALVES)
        for (int k = 0; k < 3; k++) {
            slow_cnt[k] = cnt[k];
            slow[ch[k]] = cnt[k] ? acc[ch[k]] * 16u / (SCANS * cnt[k]) : 0;
            acc[ch[k]] = cnt[k] = 0;
        }
#endif
    if (n == SLOW_HALVES) n = 0;
    power_protect(pin);
    updates++;
}

uint32_t adc_updates(void) { return updates; }
void adc_slow(float pin[PIN_COUNT])
{
    uint32_t p = irq_lock(), v[ADC_COUNT];
    for (int c = 0; c < ADC_COUNT; c++) v[c] = slow[c];
#if HAS_RANGES
    uint32_t w[3], sum = 0;
    for (int k = 0; k < 3; k++) sum += w[k] = slow_cnt[k];
#endif
    irq_unlock(p);
    for (int c = 0; c < ADC_COUNT; c++) pin[c] = (float)v[c] * LSB;
#if HAS_RANGES
    for (int k = 0; k < 3; k++) pin[PIN_W_UA + k] = sum ? (float)w[k] / (float)sum : 0.0f;
#endif
}

void adc_init(void)
{
    CRM->apb2en |= BIT(9) | BIT(11);
    CRM->ahben |= BIT(0);
    (void)CRM->ahben;
    pin_analog(0, 0); pin_analog(0, 2); pin_analog(0, 3); pin_analog(0, 4); pin_analog(1, 1);
#if HAS_RANGES
    pin_mode(GPIOC, 4, 0); pin_mode(GPIOC, 5, 0);
    ADC1->spt1 = 0x3F000;                                           /* PC4, PC5 */
    ADC1->osq2 = 15u;
#endif

    ADC1->ctrl2 = 0;
    ADC1->ctrl1 = BIT(8);                                           /* scan mode */
    ADC1->spt2 = 0x3FFFFFFF;                                        /* 239.5 clocks per channel */
    ADC1->osq1 = (ADC_COUNT - 1u) << 20;
    ADC1->osq3 = 0u | 2u << 5 | 3u << 10 | 4u << 15 | 9u << 20     /* PA0 PA2 PA3 PA4 PB1 */
        | (HAS_RANGES ? 14u << 25 : 0u);                            /* PC4, then PC5 in osq2 */
    ADC1->ctrl2 = BIT(0);
    delay_ms(2);
    ADC1->ctrl2 |= BIT(3); while (ADC1->ctrl2 & BIT(3)) { }
    ADC1->ctrl2 |= BIT(2); while (ADC1->ctrl2 & BIT(2)) { }

    DMA1->ch1_ctrl = 0;
    DMA1->ch1_paddr = (uint32_t)&ADC1->odt;
    DMA1->ch1_maddr = (uint32_t)buf;
    DMA1->ch1_dtcnt = sizeof buf / 2u;
    DMA1->clr = 0xF;
    DMA1->ch1_ctrl = 2u << 12 | 1u << 10 | 1u << 8 | BIT(7) | BIT(5) | BIT(2) | BIT(1) | BIT(0);
    irq_on(IRQ_DMA1_CH1);
    ADC1->ctrl2 = BIT(0) | BIT(8) | BIT(20);                        /* DMA, triggered by TMR1 CH1 */

    TMR1->ctrl1 = 0; TMR1->div = 143; TMR1->pr = SCAN_US - 1u; TMR1->c1dt = 50; TMR1->cm1 = 0x60; TMR1->cctrl = 1; TMR1->brk = BIT(15); TMR1->ctrl1 = 1;
}
