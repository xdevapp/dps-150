/* Calibration: piecewise linear, y = x * k + d, as in the factory firmware.
 * Ported from opendps150 (MIT OR Apache-2.0). */
#ifndef CALIB_H
#define CALIB_H
#include <stdbool.h>
#include <stdint.h>
#include "model.h"

typedef struct { float k, d; } linear_t;

/* Three segments: r < t1 -> 0, r < t2 -> 1, otherwise 2. */
typedef struct { linear_t seg[3]; float t1, t2; } segmented_t;

typedef struct {
    segmented_t v_meas;  /* V on PA2 -> output V; segment chosen by the voltage setpoint */
    segmented_t v_set;   /* V -> TMR9 CH1 compare value */
    segmented_t i_meas;  /* V on PA3 -> A (segments 0 and 1) */
    segmented_t i_set;   /* A -> TMR9 CH2 compare value */
    linear_t v_meas_single, i_meas_single, v_set_single, i_set_single;
#if HAS_RANGES
    linear_t i_ua, i_ma; /* V on PC4 / PC5 -> A; k = 0: absent */
#endif
} calibration_t;

/* The voltage part, kept separately for each USB-PD input level. */
typedef struct { linear_t v_set[3], v_meas[3]; } volt_cal_t;

#define VIN_LEVEL_COUNT 4
#define SET_PWM_MAX 20000u          /* TMR9 period */

int vin_level(float vin);           /* index in PD_LEVELS, or -1 */
float cal_input_voltage(float pin_v);
float cal_output_voltage(const calibration_t *c, float pin_v, float v_setpoint);
float cal_output_current(const calibration_t *c, float pin_v);
uint16_t cal_vset_pwm(const calibration_t *c, float volts);
uint16_t cal_iset_pwm(const calibration_t *c, float amps);
uint32_t cal_vset_pwm_q8(const calibration_t *c, float volts);  /* steps of 1/256 */
uint32_t cal_iset_pwm_q8(const calibration_t *c, float amps);
calibration_t cal_with_volt(const calibration_t *c, const volt_cal_t *v);
#endif
