/* Program: the output goes through a list of voltages, or on and off, by the clock. Pure logic; device.c drives the output. */
#ifndef PROGRAM_H
#define PROGRAM_H
#include "config.h"

typedef struct {
    bool run, live;                         /* live: the output is on in this step */
    uint8_t n, at;
    uint16_t round, rounds;                 /* rounds: 0 = until stopped */
    uint32_t i_ma, due;                     /* due: when the present step ends, ms */
    struct { uint16_t mv; uint32_t ms; } step[PROG_STEPS];
} prog_t;

/* sp: the setpoint; cycles use its voltage, both use its current. false: nothing to do */
bool prog_begin(prog_t *p, const prog_set_t *s, setpoints_t sp, uint32_t now);
uint32_t prog_top_mv(const prog_t *p);      /* the highest voltage of the program */
typedef enum { PROG_WAIT, PROG_STEP, PROG_END } prog_event_t;
prog_event_t prog_tick(prog_t *p, uint32_t now);    /* STEP: `at` has moved on; END: the last round is over */
#endif
