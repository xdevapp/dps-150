/* Current ranges of the DPS-150P and the reference of the hardware protection. Pure logic; the pins are in hw/power.c. */
#ifndef RANGE_H
#define RANGE_H
#include <stdbool.h>
#include <stdint.h>

typedef enum { RANGE_UA, RANGE_MA, RANGE_A } range_t;

/* Range after measuring amps in range r. Down one step at a time, as the factory firmware does (0.4 mA and 40 mA).
 * Up: at the second threshold, above the PC0/PC1 comparators, straight to A, from 0.6 mA and 60 mA. NaN -> A. */
range_t range_next(range_t r, float amps);

/* Largest zero offset, A: anything more is a load */
#define ZERO_MAX_UA 20.0e-6f
#define ZERO_MAX_MA 0.5e-3f

/* The A channel measures in every range: above this value in a narrower range, go straight to A whatever the µA and mA channels and the comparators show */
#define RANGE_A_ALWAYS 0.1f

/* Narrow the range only after this many consecutive measurements (5 ms each) */
#define RANGE_CALM 10

/* and no sooner than this many ms after the output turns on: the load is still starting */
#define RANGE_START_MS 500u

/* Current regulation does not hold the setpoint (REP in the factory firmware): above 1.1 of the setpoint, or above twice the setpoint when it is under 0.5 A; for 50 ms in a row;
 * ignored for a while after the setpoint changes */
static inline bool cc_lost(float amps, float set) { return set > 0.08f && amps > (set < 0.5f ? 2.0f : 1.1f) * set; }
#define CC_LOST_QUIET_MS 500u
#define CC_LOST_COUNT 10

#define OCP_REF_PERIOD 18000u           /* TMR5 period */
uint32_t ocp_ref_steps(float ocp_a);    /* PF4 duty for the OCP limit, as in the factory firmware */
#endif
