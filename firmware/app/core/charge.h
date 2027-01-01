/* Battery charging: what to set for a battery type and when to stop. Pure logic; device.c drives the output.
 * The stops are those of ChargeController in DPS-150 Control: do not weaken them. */
#ifndef CHARGE_H
#define CHARGE_H
#include "setpoint.h"
#include "stock.h"

typedef enum { CHG_LI_FULL, CHG_LI_GENTLE, CHG_LI_STORE, CHG_LFP_FULL, CHG_LFP_GENTLE, CHG_NIMH, CHG_PB_6V, CHG_PB_12V, CHG_PB_12V_GEL, CHG_COUNT } charge_type_t;
#define CHARGE_RATES 4
#define NIMH_CELLS_MAX 12
typedef struct {
    const char *name;
    uint16_t mv;                            /* final voltage; NiMH: the voltage ceiling of one cell */
    uint16_t rate[CHARGE_RATES];            /* permille of the capacity per hour; 0 = no such option; the first one is the default */
    uint8_t cut;                            /* the charge is complete below this current, permille of the capacity; 0 = stop by charge instead */
    uint16_t max_min;                       /* time limit; longer if the rate needs it */
} charge_profile_t;
extern const charge_profile_t charge_profile[CHG_COUNT];

typedef struct {
    setpoints_t sp;
    float cut_a, max_ah;                    /* max_ah: normal stop by charge, 0 = none */
    uint32_t max_ms;
} charge_plan_t;
/* rate: index; mah: capacity; cells: NiMH only. false: impossible combination */
bool charge_plan(charge_type_t type, int rate, uint32_t mah, int cells, charge_plan_t *p);
/* The same from a PC, which has its own list of batteries. cut_ma, max_mah: 0 = no such stop, but one of them is needed */
bool charge_plan_custom(uint32_t mv, uint32_t ma, uint32_t cut_ma, uint32_t minutes, uint32_t max_mah, charge_plan_t *p);

typedef enum { CHG_IDLE, CHG_RUN,
    CHG_DONE, CHG_DONE_CHARGE,              /* success: the current fell; the charge is delivered */
    CHG_OFF,                                /* the output was turned off: key, PC or a protection */
    CHG_OVERVOLT, CHG_TIMEOUT, CHG_NO_CURRENT, CHG_NO_INPUT } charge_state_t;

typedef struct {
    uint8_t state;                          /* charge_state_t; the result stays until the next start or charge_clear */
    charge_plan_t plan;
    uint32_t ms, low_ms, idle_ms;           /* since the start; current below the threshold; no current at all */
    float peak_a;
    double ah;
} charge_t;

void charge_begin(charge_t *c, const charge_plan_t *p);
/* After every measurement with the output on. Returns the state: anything but CHG_RUN means turn the output off. */
charge_state_t charge_feed(charge_t *c, float v_in, float v, float i, bool cc, uint32_t dt);
/* Limits in force during a charge: OVP and OCP just above the target, the others as the user set them */
limits_t charge_limits(const charge_plan_t *p, const limits_t *user);
#endif
