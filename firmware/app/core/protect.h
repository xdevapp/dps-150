/* Software protections. Current limiting (CC) is analogue; this code only chooses when to switch the output off. */
#ifndef PROTECT_H
#define PROTECT_H
#include "meas.h"
#include "stock.h"

typedef enum { FAULT_NONE, FAULT_OVP, FAULT_OCP, FAULT_OPP, FAULT_OTP, FAULT_LVP, FAULT_HANG, FAULT_FAST_OCP, FAULT_CC_LOST } fault_t;

/* FAULT_HANG: measurements or the main loop stopped; raised only by power.c.
 * FAULT_FAST_OCP: the hardware overcurrent protection tripped (DPS-150P only); there are no measured values.
 * FAULT_CC_LOST: current above the setpoint in CC mode (DPS-150P only). */
/* The first limit exceeded. temp_ok = false (sensor open or shorted) gives OTP. */
fault_t protect_check(const measurements_t *m, bool temp_ok, float temp_c, const limits_t *l);
/* NTC 10 kΩ / B3950 on PA4. false outside -40..150 °C. */
bool ntc_celsius(float pin_v, float *temp_c);
#endif
