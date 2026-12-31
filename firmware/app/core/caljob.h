/* Calibration against a multimeter: plan of points, averaging, least-squares line. Touches no hardware:
 * device.c feeds the setpoint of the current point to the power stage and the measurements to this module. */
#ifndef CALJOB_H
#define CALJOB_H
#include "meas.h"
#include "setpoint.h"

typedef enum { CALJ_VOLT, CALJ_AMP, CALJ_MA, CALJ_UA } cal_kind_t;      /* the last two: DPS-150P only */
typedef enum { CALJ_IDLE, CALJ_SETTLE, CALJ_ENTRY, CALJ_RESULT, CALJ_REJECTED, CALJ_STOPPED } cal_state_t;
#define CALJ_POINTS 8

typedef struct {
    uint8_t kind, state, step, count, n;
    setpoints_t plan[CALJ_POINTS];
    float ref[CALJ_POINTS], pin[CALJ_POINTS], pwm[CALJ_POINTS];     /* multimeter reading; V at the ADC pin; setpoint PWM step */
    float avg;
    int32_t entry, entry0;              /* multimeter reading in units of its last digit; the value the entry started from */
    linear_t set[3], meas[3];           /* fitted lines */
    bool has_set[3], has_meas[3];
    float worst;                        /* largest display error before calibration, V or A */
} caljob_t;

typedef struct { uint8_t ints, frac; const char *unit; float scale, near; } cal_format_t;   /* near: correction allowed on top of 5 % */
extern const cal_format_t cal_format[4];

/* false: these limits leave room for fewer than two points */
bool caljob_start(caljob_t *j, cal_kind_t kind, float vin, float ovp, float ocp);
static inline bool caljob_active(const caljob_t *j) { return j->state == CALJ_SETTLE || j->state == CALJ_ENTRY; }
void caljob_feed(caljob_t *j, const float pin[PIN_COUNT], bool cc, const calibration_t *cal);   /* every 100 ms */
void caljob_turn(caljob_t *j, int digit, int32_t n);
void caljob_next(caljob_t *j, const calibration_t *cal);    /* reading entered; after the last point the state becomes RESULT or REJECTED */
#endif
