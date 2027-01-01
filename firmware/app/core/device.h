/* Device state and execution of SCPI commands. No hardware access here: hardware is behind the hw_* functions. */
#ifndef DEVICE_H
#define DEVICE_H
#include "config.h"
#include "caljob.h"
#include "charge.h"
#include "program.h"
#include "fmt.h"
#include "limits.h"
#include "protect.h"
#include "scpi.h"
#include "range.h"

#define FW_VERSION "0.8.0"
#define BRIGHTNESS_MAX 14

typedef struct { uint8_t fault; bool temp_ok; float v, i, vin, temp, limit; } trip_t;  /* fault_t, the values measured at that moment and the limit in force */

typedef struct {
    setpoints_t sp;
    setpoints_t presets[N_PRESETS];
    bool has_limits, has_cal, cal_user;     /* cal_user: calibration comes from this firmware's record */
#if HAS_RANGES
    bool a_only;                            /* never switch to the mA and µA ranges; tests/emulate.py relies on the offset of this field */
#endif
    limits_t limits;
    uint32_t ovp_for_mv; bool ovp_moved;    /* voltage setpoint OVP was last checked against; OVP has just been raised: for the ui */
    calibration_t cal, cal_stock, cal_now;  /* main; factory; in force for the present input level */
    bool has_stock_cal;
    int8_t cal_level, level_next; uint8_t level_count;  /* PD input level, or -1 */
    bool has_vin_cal[VIN_LEVEL_COUNT];
    volt_cal_t vin_cal[VIN_LEVEL_COUNT];
    uint32_t pd_volts;
    /* measured (every 100 ms) */
    bool measured, temp_ok, on, cc;         /* cc: constant-current mode */
    float v_in, v_out, i_out, temp;
#if HAS_RANGES
    uint8_t i_range, min_range, max_range;  /* range_t in which i_out, i_min, i_max were measured */
#endif
    /* statistics; reset together with the counters. Average = ah / on_ms */
    bool has_min, has_max;
    float i_min, i_max;                     /* averages over 0.1 s */
    uint8_t stat_skip;
    extra_t extra;
#if HAS_RANGES
    uint8_t zero;                           /* zero_step_t: progress of the zero measurement */
    uint8_t zero_n; float zero_sum, zero_got; uint32_t zero_at;
#endif
    double wh, ah;
    /* auto off: the ui sets the limits (0 = none); counting starts when the output turns on or the limits change */
    struct { uint32_t ms; float ah, amps; } off_limit;
    uint32_t off_ms, off_low_ms; double off_ah;
    uint8_t off_seen;                       /* consecutive measurements with the current at or above the limit; at AUTO_ARM the fall is awaited */
    uint8_t why;                            /* WHY_*: reason of the last switch-off */
    uint32_t link_s, link_at; bool heard;   /* PC watchdog: timeout, s; time of the last command; a command arrived since the last measurement */
    uint8_t off_reason;                     /* auto_off_t: why the output has just switched itself off; cleared by the ui */
    uint32_t on_ms, meas_at;
    output_policy_t policy;
    sound_t sound;
    uint8_t brightness;
    uint16_t auto_off_min;
    uint32_t flags;                         /* record bits this firmware does not change */
    bool light;                             /* light theme */
    setpoints_t sp_stored, sp_seen;         /* what is in flash; last value seen */
    uint32_t sp_changed_at;
    bool save_pending;                      /* save the whole record as soon as it is allowed */
    scpi_error_t error;                     /* last error, for SYST:ERR? */
    bool on_event;                          /* the output has just turned on */
    caljob_t job;                           /* multimeter calibration; while it runs, it supplies the setpoint instead of sp */
    int8_t job_level;
    charge_set_t charge_set;
    out_set_t out_set;
    cell_lim_t cell_lim[N_PRESETS], lim_due;    /* lim_due: limits of a cell loaded with the output on wait until V and I are below them */
    uint32_t lim_at;
    prog_set_t prog_set;
    prog_t prog;                            /* while it runs, it supplies the setpoint and switches the output */
    uint32_t cc_ms;                         /* how long the output has been at the current limit */
    uint32_t now, ramp_from; bool ramping;  /* now: time of the last device_poll; soft start: the voltage goes up from 0 since ramp_from */
    charge_t charge;                        /* while it runs, it supplies the setpoint and OVP, OCP instead of sp and limits */
    bool stream;                            /* a DATA line after every measurement */
    bool shot_request;                      /* send a screenshot after the reply */
    bool boot_request;                      /* jump to the bootloader after the reply */
    bool update_request;                    /* start the updater; the answer follows once it is ready */
} device_t;

#if HAS_RANGES
typedef enum { ZERO_IDLE, ZERO_UA, ZERO_MA, ZERO_DONE, ZERO_FAILED } zero_step_t;
bool device_zero_start(device_t *d, uint32_t now);      /* needs the output on and the load disconnected; takes up to 5 s */
void device_zero_clear(device_t *d);                    /* back to the factory zero */
void hw_range_floor(range_t r);             /* finest range allowed */
#endif
typedef enum { AUTO_NONE, AUTO_TIME, AUTO_CHARGE, AUTO_CURRENT, AUTO_LINK, AUTO_FUSE, AUTO_PROGRAM, AUTO_NO_START } auto_off_t;   /* LINK: the PC went silent; FUSE: the load stayed at the current limit;
                                             * PROGRAM: it has finished; NO_START: the output did not start in the middle of it */
/* Why the output is off. The first values match auto_off_t; WHY_FAULT + fault_t is a protection trip */
enum { WHY_NONE, WHY_KEY = AUTO_NO_START + 1, WHY_PC, WHY_CAL, WHY_CHARGE, WHY_FAULT };
#define AUTO_ARM 10                         /* 1 s: charging the capacitors does not count as a load */
#define AUTO_LOW_MS 10000u                  /* the current must stay below the limit for this long */
void device_off(device_t *d, uint8_t why);  /* switch off and remember the reason, if the output was on */
#define FUSE_COUNT 5
#define RAMP_COUNT 5
extern const uint16_t fuse_ms[FUSE_COUNT], ramp_ms[RAMP_COUNT];     /* the index is what gets stored: add new options only at the end */
bool device_on(device_t *d);                /* the usual turn-on, with soft start; false: refused by the power stage */
scpi_error_t device_output(device_t *d, bool on);       /* the PC switches the output, by either protocol */
void device_auto_restart(device_t *d);      /* start counting again */
void device_stats_reset(device_t *d);       /* counters, time, min and max */

/* page: factory page (STOCK_PAGE_LEN), sector: this firmware's sector (JOURNAL_END bytes). */
void device_load(device_t *d, const uint8_t *page, const uint8_t *sector);
/* A line of commands; replies joined with ';' and ended with '\n', or nothing. */
void device_line(device_t *d, const char *line, size_t len, out_t *reply);

/* Full save. Erases this firmware's sector and stalls the core for tens of ms: only with the output off. */
bool device_save(device_t *d);
/* After 2 s without changes the setpoint is appended to the journal; busy: editing is in progress. */
void device_poll(device_t *d, uint32_t now, bool busy);
void device_flush(device_t *d);

void device_measure(device_t *d, const float pin[PIN_COUNT], uint32_t now);       /* every 100 ms */
/* Calibration. Only this firmware's sector is written: the factory table stays intact, so any firmware can go back to it. */
bool device_cal_start(device_t *d, cal_kind_t kind);    /* turns the output on; false: refused */
void device_cal_next(device_t *d);          /* reading entered; after the last point turns the output off */
bool device_cal_end(device_t *d, bool save);    /* save: only from the CALJ_RESULT state */
bool device_cal_reset(device_t *d);         /* back to factory calibration */
void device_cal_update(device_t *d);        /* call after the calibration changes: updates the one in force and cal_user */
/* Charging. The setpoint becomes that of the charge and stays so afterwards: the battery may still be connected.
 * The user's limits are not touched at all, so nothing has to be restored, even after a power loss. */
typedef enum { CHARGE_OK, CHARGE_BUSY, CHARGE_NO_CAL, CHARGE_LOW_INPUT, CHARGE_BATTERY_HIGH, CHARGE_NO_START } charge_start_t;
charge_start_t device_charge_start(device_t *d, const charge_plan_t *p);
bool device_charging(device_t *d);          /* also notices that the output has been turned off behind the back of the charge */
typedef enum { PROGRAM_OK, PROGRAM_BUSY, PROGRAM_NO_CAL, PROGRAM_EMPTY, PROGRAM_LOW_INPUT, PROGRAM_NO_START } program_start_t;
program_start_t device_program_start(device_t *d);
bool device_active(const device_t *d);      /* the output is on, or a program will turn it on by itself */
bool device_busy(device_t *d);              /* a charge or a program supplies the setpoint */
void device_cell_load(device_t *d, int k);  /* setpoint and, if the cell has them, limits */
/* OVP below the setpoint would trip as soon as the output is on: raise it. Never lowers it. */
void device_ovp_follow(device_t *d);
/* Setpoints, limits, calibration -> power stage (if changed). */
void device_apply(device_t *d);
/* DATA,<ms>,<V>,<A>,<UA|MA|A>,<OFF|CV|CC> */
void device_stream(const device_t *d, out_t *o);

/* Implemented by app/hw (on a PC: by the test). */
void hw_uid(uint32_t uid[3]);
const uint8_t *hw_flash(uint32_t addr);
bool hw_sector_write(const uint8_t *data, uint32_t len);                /* erase this firmware's sector and write it */
bool hw_sector_program(uint32_t offset, const uint8_t *data, uint32_t len);     /* program into erased space */
bool hw_bootloader_known(void);
bool hw_updater_known(void);
bool hw_output_on(void);                    /* false: the output did not turn on */
void hw_output_off(void);
bool hw_output_is_on(void);
void hw_power_set(setpoints_t s, const limits_t *l, const calibration_t *c);
trip_t hw_trip(void);
void hw_trip_clear(void);
bool hw_usb_host(void);                     /* a PC is connected: its ground can bypass the shunts */
void hw_pd_request(uint32_t volts);
void hw_play(const note_t *notes, int count, uint8_t volume);
#endif
