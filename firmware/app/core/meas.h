/* Voltages at the ADC pins -> physical values. */
#ifndef MEAS_H
#define MEAS_H
#include "calib.h"

#if HAS_RANGES
/* PA0 PA2 PA3 PA4 PB1 PC4 PC5. Each current channel is averaged only over the time spent in its own range;
 * PIN_W_* are the shares of that time (they add up to 1), so the average stays valid when the range changed. */
enum { PIN_VIN, PIN_VOUT, PIN_IOUT, PIN_TEMP, PIN_STATUS, PIN_UA, PIN_MA, ADC_COUNT, PIN_W_UA = ADC_COUNT, PIN_W_MA, PIN_W_A, PIN_COUNT };
#else
enum { PIN_VIN, PIN_VOUT, PIN_IOUT, PIN_TEMP, PIN_STATUS, PIN_COUNT, ADC_COUNT = PIN_COUNT };  /* PA0 PA2 PA3 PA4 PB1 */
#endif

typedef struct {
    float v_in;
    bool has_out;                   /* false without calibration: v_out and i_out are not valid */
    float v_out, i_out;
    float temp_pin, status_pin;
} measurements_t;

measurements_t meas_convert(const float pin[PIN_COUNT], const calibration_t *cal, float v_setpoint);
static inline float meas_power(const measurements_t *m) { return m->v_out * m->i_out; }

/* Smoothing: exponential, but a step larger than jump passes at once. */
typedef struct { bool valid; float y; } smooth_t;
float smooth_update(smooth_t *s, float x, float alpha, float jump);
#endif
