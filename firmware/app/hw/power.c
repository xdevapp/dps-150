/* Power stage. The switch-on and switch-off order is that of the factory firmware (via opendps150 v0.2.1).
 *   PB14/PB15 TMR9  7.2 kHz: voltage and current;  PA1 TMR2 400 kHz: switch clock;  PB8 TMR10 20 kHz: 50 % / 69 %, purpose unknown
 *   PB11, PB12: enable.
 * 150P: PB8 is a level, 1 while the terminals carry more than 0.2 V (after switch-off: 3 s later); PC6/PC7 select the current range, PC0/PC1 are the comparators
 *   that widen it; PF4 TMR5 is the reference of the hardware protection, PC8 its trip signal, PC9 its reset.
 * Unlike opendps150:
 *  - a protection that trips in the middle of switch-on stops it: every step checks `on` with interrupts disabled;
 *  - the output goes off if there are no measurements for 50 ms or the main loop is dead for 2 s (power_watch from SysTick). */
#include "at32.h"
#include "board.h"
#include "device.h"

#define GATE_ON 180u
#define PB8_OFF 1800u                  /* DPS-150 only */
#define PB8_ON 2491u
#define ISET_OFF 600u                   /* 150P: a constant of the factory firmware, not calibration */
#define CC_STATUS 2.8f                  /* PB1 below this: constant current */
#define BLANKING_MS 800u                /* OCP and OPP are silent after switch-on: the load capacitors are charging */
#define DOWN_V_PER_S 50.0f              /* a faster fall without a load returns energy and makes the PD source shut down */
#define ADC_LOST_MS 50u
#define LOOP_LOST_MS 2000u

static struct { calibration_t cal; limits_t lim; float v, i; uint32_t v_q8, i_q8, v0_q8, i0_q8; bool ready; } p;
static volatile bool on;
static uint32_t on_since, adc_seen, adc_at;
static volatile uint32_t loop_at;
static trip_t trip;
static volatile uint32_t vset, vset_now, iset, ramp;    /* 1/256 of a PWM step */

void TMR9_Handler(void);
void TMR9_Handler(void)
{
    static uint32_t av, ai;                             /* sigma-delta: alternating N and N+1 gives the fraction of a step */
    TMR9->ists = 0;
    uint32_t cur = vset_now, t = vset;
    cur = cur > t && cur - t > ramp ? cur - ramp : t;
    vset_now = cur;
    av += cur & 0xFFu; ai += iset & 0xFFu;
    uint32_t v = (cur >> 8) + (av >> 8), i = (iset >> 8) + (ai >> 8);
    av &= 0xFFu; ai &= 0xFFu;
    TMR9->c1dt = v > SET_PWM_MAX ? SET_PWM_MAX : v;
    TMR9->c2dt = i > SET_PWM_MAX ? SET_PWM_MAX : i;
}

#if HAS_RANGES
/* ---- current range. Output off or any doubt = A: a large current must never flow through 100 ohm or 1 ohm.
 * Only power_protect() narrows the range, on the DPS-150P; the comparators widen it (edge on PC0, PC1), and the code follows them. */
#define RANGE_HOLD 2u                                   /* half buffers of 5 ms: settling time, current readings are discarded */
#define PB8_ON_VOLTS 0.2f
static volatile uint8_t range = RANGE_A, hold, range_floor = RANGE_A;    /* floor: no finer range than this */
static uint32_t off_at, i_set_at;
static volatile uint8_t latch_ms;                       /* PC9 = 1 for this many more ms */

static void range_set(range_t r)                        /* interrupts disabled */
{
    if (r == RANGE_A) GPIOC->scr = BIT(6) | BIT(7);     /* both switches at once */
    else if (r == RANGE_MA) { GPIOC->scr = BIT(7); GPIOC->clr = BIT(6); }
    else GPIOC->clr = BIT(6) | BIT(7);
    range = (uint8_t)r; hold = RANGE_HOLD;
    EXINT->inten &= ~(BIT(0) | BIT(1));                 /* in A the comparators are not needed: ripple would cause a storm of interrupts */
    if (r == RANGE_A) return;
    EXINT->intsts = BIT(0) | BIT(1);
    EXINT->inten |= r == RANGE_MA ? BIT(0) : BIT(0) | BIT(1);
    if (GPIOC->idt & (r == RANGE_MA ? BIT(0) : BIT(0) | BIT(1))) range_set(RANGE_A);    /* the level is already high: there is no edge to come */
}
void hw_range_floor(range_t r)
{
    uint32_t k = irq_lock();
    range_floor = !HAS_RANGES || p.cal.i_ma.k <= 0.0f || p.cal.i_ua.k <= 0.0f ? RANGE_A : (uint8_t)r;
    if (range < range_floor) range_set((range_t)range_floor);
    irq_unlock(k);
}
range_t power_range(bool *steady) { *steady = !hold; return (range_t)range; }

void EXINT0_Handler(void), EXINT1_Handler(void), EXINT9_5_Handler(void);
void EXINT0_Handler(void) { uint32_t k = irq_lock(); EXINT->intsts = BIT(0); range_set(RANGE_A); irq_unlock(k); }
void EXINT1_Handler(void) { uint32_t k = irq_lock(); EXINT->intsts = BIT(1); if (range == RANGE_UA) range_set(RANGE_MA); irq_unlock(k); }

static void latch_reset(void) { pin_set(GPIOC, 9, true); latch_ms = 2; }
static bool latch_set(void) { return GPIOC->idt & BIT(8); }

static void pb8_set(bool high) { pin_set(GPIOB, 8, high); }
#else
static void pb8_set(bool high) { TMR10->c1dt = high ? PB8_ON : PB8_OFF; }
#endif

static void set_vi(uint32_t v, uint32_t i) { vset = vset_now = v; iset = i; TMR9->c1dt = v >> 8; TMR9->c2dt = i >> 8; }

static void off_locked(void)
{
    set_vi(p.v0_q8, p.i0_q8);
    TMR2->c2dt = 0;
    pin_set(GPIOB, 11, false);
    pb8_set(false);
    pin_set(GPIOB, 12, false);
#if HAS_RANGES
    EXINT->inten &= ~BIT(8);
    range_set(RANGE_A);
#endif
    on = false;
#if HAS_RANGES
    off_at = millis();
#endif
}
void hw_output_off(void) { uint32_t k = irq_lock(); if (p.ready) off_locked(); irq_unlock(k); }
bool hw_output_is_on(void) { return on; }

bool hw_output_on(void)
{
    if (!p.ready || on) return on;
    uint32_t k = irq_lock();
#if HAS_RANGES
    if (latch_set() || latch_ms) { if (!latch_ms) latch_reset(); irq_unlock(k); return false; }    /* the protection latch is still set */
    range_set(RANGE_A);
    EXINT->intsts = BIT(8);
    EXINT->inten |= BIT(8);
#endif
    trip.fault = FAULT_NONE;
    on_since = adc_at = loop_at = millis();
    adc_seen = adc_updates();
    on = true;                                          /* protections act from the first step */
    pin_set(GPIOB, 11, true);
    TMR2->c2dt = GATE_ON;
    irq_unlock(k);
    delay_ms(1);
    k = irq_lock();
    if (on) {
        set_vi(p.v_q8, p.i_q8);
        pb8_set(true);
        pin_set(GPIOB, 12, true);
    }
    irq_unlock(k);
    return on;
}

void hw_power_set(setpoints_t s, const limits_t *l, const calibration_t *c)
{
    if (!p.ready) return;
    float v = setpoint_volts(s), i = setpoint_amps(s);
    uint32_t vq = cal_vset_pwm_q8(c, v), iq = cal_iset_pwm_q8(c, i), v0 = cal_vset_pwm_q8(c, 0.0f), i0 = cal_iset_pwm_q8(c, 0.0f);
    uint32_t r = (uint32_t)(DOWN_V_PER_S * c->v_set.seg[1].k * 256.0f / 7200.0f);
    uint32_t k = irq_lock();
#if HAS_RANGES
    if (i != p.i) i_set_at = millis();
#endif
    p.cal = *c; p.lim = *l; p.v = v; p.i = i; p.v_q8 = vq; p.i_q8 = iq; p.v0_q8 = v0; p.i0_q8 = HAS_RANGES ? ISET_OFF << 8 : i0;
    ramp = r ? r : 1;
#if HAS_RANGES
    TMR5->c1dt = ocp_ref_steps(l->ocp_a);
#endif
    if (on) { vset = vq; if (vq > vset_now) vset_now = vq; iset = iq; }     /* up at once, down at the fall rate */
    irq_unlock(k);
}

static void trip_off(fault_t f, const measurements_t *m, bool temp_ok, float t)
{
    off_locked();
    trip = (trip_t){ .fault = f, .temp_ok = temp_ok, .temp = t };
    if (f >= FAULT_OVP && f <= FAULT_LVP) trip.limit = limit_get((limit_item_t)(f - FAULT_OVP), &p.lim);
    if (m) { trip.v = m->v_out; trip.i = m->i_out; trip.vin = m->v_in; }
}

#if HAS_RANGES
void EXINT9_5_Handler(void)                             /* falling edge on PC8: a pulse shorter than a millisecond */
{
    uint32_t k = irq_lock();
    EXINT->intsts = BIT(8);
    if (on) { trip_off(FAULT_FAST_OCP, 0, false, 0); latch_reset(); }
    irq_unlock(k);
}
static uint8_t calm, lost;
static void range_step(const measurements_t *m, float amps_a, bool settling)    /* interrupts disabled, output on */
{
    pb8_set(m->v_out >= PB8_ON_VOLTS);
    if (range != RANGE_A && amps_a > RANGE_A_ALWAYS) { calm = 0; range_set(RANGE_A); return; }
    if (settling || hold || millis() - on_since < RANGE_START_MS) { calm = 0; return; }                       /* hold: a comparator has just widened the range */
    range_t r = range_next((range_t)range, m->i_out);
    if (r < range_floor) r = (range_t)range_floor;
    if (r >= range) calm = 0;
    else if (++calm < RANGE_CALM) return;
    if (r != range) { calm = 0; range_set(r); }
}
#endif

void power_protect(const float pin[PIN_COUNT])         /* from the DMA interrupt, every 5 ms */
{
#if HAS_RANGES
    uint32_t h = irq_lock();
    bool settling = hold;                               /* count with the output off too, otherwise the current would not be measured */
    if (hold) hold--;
    irq_unlock(h);
#endif
#if HAS_RANGES
    if (!on) {                                          /* as the factory firmware: after 3 s PB8 follows the voltage at the terminals (battery) */
        calm = lost = 0;
        if (millis() - off_at < 3000u) return;
        uint32_t o = irq_lock();
        if (!on) pb8_set(p.ready && meas_convert(pin, &p.cal, p.v).v_out >= PB8_ON_VOLTS);
        irq_unlock(o);
        return;
    }
#endif
    if (!on) return;
    uint32_t k = irq_lock();
    measurements_t m = meas_convert(pin, &p.cal, p.v);
#if HAS_RANGES
    if (on) range_step(&m, cal_output_current(&p.cal, pin[PIN_IOUT]), settling);
#endif
    irq_unlock(k);
    float t = 0;
    bool ok = ntc_celsius(pin[PIN_TEMP], &t);
    fault_t f = protect_check(&m, ok, t, &p.lim);
    if ((f == FAULT_OCP || f == FAULT_OPP) && millis() - on_since < BLANKING_MS) {
        /* while these two are blanked, the others stay active */
        limits_t l = p.lim;
        l.ocp_a = l.opp_w = 1e9f;
        f = protect_check(&m, ok, t, &l);
    }
#if HAS_RANGES
    if (f == FAULT_NONE && m.status_pin < CC_STATUS && cc_lost(cal_output_current(&p.cal, pin[PIN_IOUT]), p.i) && millis() - on_since >= BLANKING_MS && millis() - i_set_at >= CC_LOST_QUIET_MS) { if (++lost >= CC_LOST_COUNT) f = FAULT_CC_LOST; }
    else lost = 0;
#endif
    if (f == FAULT_NONE) return;
    k = irq_lock();
    if (on) trip_off(f, &m, ok, t);
    irq_unlock(k);
}

void power_alive(void) { loop_at = millis(); }
void power_watch(void)                                  /* call every millisecond */
{
#if HAS_RANGES
    if (latch_ms) {                                     /* EXINT9_5 can cut in and start the pulse again */
        uint32_t l = irq_lock();
        if (latch_ms && !--latch_ms) pin_set(GPIOC, 9, false);
        irq_unlock(l);
    }
    if (on && latch_set()) {
        uint32_t l = irq_lock();
        if (on) { trip_off(FAULT_FAST_OCP, 0, false, 0); latch_reset(); }
        irq_unlock(l);
    }
#endif
    if (!on) return;
    uint32_t now = millis(), n = adc_updates(), k = irq_lock();
    if (n != adc_seen) { adc_seen = n; adc_at = now; }
    if (on && (now - adc_at > ADC_LOST_MS || now - loop_at > LOOP_LOST_MS)) trip_off(FAULT_HANG, 0, false, 0);
    irq_unlock(k);
}

trip_t hw_trip(void) { uint32_t k = irq_lock(); trip_t t = trip; irq_unlock(k); return t; }
void hw_trip_clear(void) { uint32_t k = irq_lock(); trip.fault = FAULT_NONE; irq_unlock(k); }

/* Call power_stage_off() before this: GPIO holds the pins. The timers start with their "off" values and only then get the pins. */
void power_init(setpoints_t s, const limits_t *l, const calibration_t *c)
{
    CRM->apb2en |= BIT(19) | BIT(20);
    CRM->apb1en |= BIT(0);
    (void)CRM->apb1en;
    IOMUX->remap3 = (IOMUX->remap3 & ~0xFu) | 2u;                   /* TMR9 on PB14, PB15 */
    TMR9->ctrl1 = 0; TMR9->div = 0; TMR9->pr = SET_PWM_MAX; TMR9->cm1 = 0x7878; TMR9->cctrl = 0x33; TMR9->ctrl1 = 0x81;
    TMR2->ctrl1 = 0; TMR2->div = 0; TMR2->pr = 360; TMR2->cm1 = 0x7800; TMR2->cctrl = 0x30; TMR2->ctrl1 = 0x81;
#if HAS_RANGES
    CRM->apb1en |= BIT(3);
    (void)CRM->apb1en;
    IOMUX->remap4 = (IOMUX->remap4 & ~(7u << 16)) | 1u << 16;       /* TMR5 CH1 on PF4 */
    TMR5->ctrl1 = 0; TMR5->div = 1; TMR5->pr = OCP_REF_PERIOD - 1u; TMR5->cm1 = 0x78; TMR5->cctrl = 0x03;
    TMR5->c1dt = OCP_REF_PERIOD; TMR5->swevt = 1; TMR5->ctrl1 = 0x81;
    pin_mode(GPIOF, 4, 0xB);
    static const uint8_t in[3] = { 0, 1, 8 };                       /* PC0, PC1, PC8: pull-down */
    for (int n = 0; n < 3; n++) { pin_set(GPIOC, in[n], false); pin_mode(GPIOC, in[n], 0x8); }
    IOMUX->exintc[0] = (IOMUX->exintc[0] & ~0xFFu) | 0x22u;
    IOMUX->exintc[2] = (IOMUX->exintc[2] & ~0xFu) | 2u;
    EXINT->inten &= ~(BIT(0) | BIT(1) | BIT(8));
    EXINT->polcfg1 |= BIT(0) | BIT(1);
    EXINT->polcfg2 |= BIT(8);
    EXINT->intsts = BIT(0) | BIT(1) | BIT(8);
    latch_reset();                                                  /* as the factory firmware: a pulse at start, ended by SysTick */
#else
    TMR10->ctrl1 = 0; TMR10->div = 1; TMR10->pr = 3600; TMR10->cm1 = 0x78; TMR10->cctrl = 0x03; TMR10->ctrl1 = 0x81;
#endif
    p.ready = true;
    hw_power_set(s, l, c);
    uint32_t k = irq_lock();
    off_locked();
    irq_unlock(k);
    TMR9->iden = 1;
    irq_priority(IRQ_TMR9, 0x00); irq_priority(IRQ_DMA1_CH1, 0x40); irq_priority(IRQ_OTGFS1, 0x80); irq_priority(IRQ_EXINT15_10, 0x80);
    irq_on(IRQ_TMR9);
    pin_af(1, 14); pin_af(1, 15); pin_af(0, 1);
#if HAS_RANGES
    irq_priority(IRQ_EXINT0, 0x00); irq_priority(IRQ_EXINT1, 0x00); irq_priority(IRQ_EXINT9_5, 0x00);
    irq_on(IRQ_EXINT0); irq_on(IRQ_EXINT1); irq_on(IRQ_EXINT9_5);
#else
    pin_af(1, 8);
#endif
}
