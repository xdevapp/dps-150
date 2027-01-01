/* User interface: state, reaction to keys and the encoder (app_step) and drawing (app_draw). Does not touch hardware.
 * app_hints() in app.c is the single source of what each key does. */
#ifndef APP_H
#define APP_H
#include "device.h"
#include "fn_calm.h"
#include "screen_check.h"

enum { K_HOME, K_M, K_LEFT, K_RIGHT, K_SWAP, K_RUN, K_COUNT };
typedef enum { SCR_MAIN, SCR_LIST, SCR_CHOICE, SCR_CELLS, SCR_ASK, SCR_GRAPH, SCR_CHECK, SCR_STATS, SCR_CAL, SCR_CHARGE, SCR_PROGRAM } screen_t;
enum { PAGE_POWER, PAGE_SYSTEM, PAGE_ABOUT, PAGE_COUNT };
enum { SET_CLICK, SET_SOUND, SET_ALARM, SET_TONE, SET_SCREEN_OFF, SET_BRIGHT, SET_THEME, SET_LANG, SET_PD, SET_CAL,
       SET_OFF_TIME, SET_OFF_CHARGE, SET_OFF_CURRENT, SET_FUSE,       /* auto off of the output */
       SET_RAMP,
#if HAS_RANGES
       SET_RANGE, SET_ZERO,
#endif
       SET_RUN_ON, SET_PC_ON, SET_PC_OFF, SET_COUNT };

/* Graph: one sample per second, 240 intervals for 2, 4 or 8 minutes */
#define HIST 481
#define GRAPH_W 241
#define GRAPH_Y 52
#define GRAPH_H 129
#if HAS_RANGES
typedef uint32_t sample_t;                              /* 0.1 uA */
typedef int64_t wide_t;
#define GRAPH_SCALES 10
#define RANGE_OFF 3                                     /* sample taken with the output off */
#else
typedef uint16_t sample_t;                              /* mA */
typedef int wide_t;
#define GRAPH_SCALES 6
#endif
typedef struct {
    sample_t v[HIST], i[HIST];                          /* v: 0.01 V */
#if HAS_RANGES
    uint8_t r[HIST];                                    /* range_t or RANGE_OFF */
#endif
    int16_t head, count;                                /* head: where the next sample goes */
    int16_t lo[2][GRAPH_W], hi[2][GRAPH_W], first, n;   /* ready columns for V and I */
    uint8_t top[2];                                     /* scale index */
    uint8_t span;                                       /* 0..2 */
    bool cursor; int16_t back;                          /* cursor: seconds back */
    uint32_t next;
} graph_t;

typedef struct {
    device_t *d;
    uint8_t screen, page, focus[PAGE_COUNT], first;     /* first: top row of the list */
    uint8_t option, option_old, opt_first;              /* SCR_CHOICE: highlighted option, option in effect */
    bool edit;                                          /* a setpoint, limit or memory cell is being edited */
    uint8_t digit;                                      /* 0 = most significant */
    uint8_t field;                                      /* field_t; memory cell: also EDIT_OVP, EDIT_OCP; program step: 0 voltage, 1 time */
    uint8_t cell;                                       /* 0..5 */
    uint8_t charge_row, charge_was;                     /* SCR_CHARGE: row in focus; charge_state_t at the previous step */
    uint8_t prog_row, prog_first;                       /* SCR_PROGRAM: row in focus, top row */
    cell_lim_t lim_undo; prog_set_t prog_undo;
    uint8_t cal_kind;                                   /* SCR_CAL: cal_kind_t or CAL_RESTORE */
    float ovp_undo;                                     /* OVP before the setpoint was edited */
    setpoints_t undo; limits_t work;                    /* limits while being edited: they take effect only after Done */
    int8_t key;                                         /* key that is down, or -1 */
    bool key_done;
    uint16_t hold;                                      /* 0 or 1..256: fraction of the hold time */
    uint32_t key_at, hint_until, note_until, toast_until, active_at;
    bool hints, note, toast, locked, asleep;
    bool note_stays, ground_due;                        /* note stays until the first key press; tell about PC ground as soon as the note row is free */
    uint32_t now;
    const char *note_text;
    char ovp_text[48], vin_text[64], off_text[80];
    bool vin_low, vin_told; uint8_t vin_count;           /* the setpoint is above what the input can give (the device only steps down) */
    bool fault, run_off;                                /* a fault is on the screen; this RUN press turned the output off */
    trip_t trip;
    fn_calm calm[3];                                    /* V, A, W */
    uint32_t meas_seen;
#if HAS_RANGES
    bool ground_told;                                   /* the PC ground note for small currents has been shown */
    uint8_t i_view, i_finer, p_view;                    /* i_view: range_t on the screen; i_finer: how many readings in a row were finer */
#endif
    graph_t graph;
    check_t check;
} app_t;

typedef struct { uint32_t held, pressed, released; int32_t turned; uint32_t now; } input_t;

void app_init(app_t *a, device_t *d, uint32_t now);
void app_step(app_t *a, const input_t *in);
void app_draw(fn_ctx *c, void *app);
void update_draw(fn_ctx *c, void *app);     /* stays on the screen while the updater works; the updater adds a bar below the text */
uint32_t app_backlight(const app_t *a);                 /* 0 = screen asleep */
const note_t *alarm_tone(uint8_t index, int *count);

/* For app_draw */
int setting_count(int item);
int setting_get(const device_t *d, int item);
void setting_text(int item, int option, out_t *o);
void off_limit_text(const device_t *d, int item, out_t *o);
const char *setting_name(int item);
bool setting_is_switch(int item);
void app_hints(const app_t *a, fn_hint h[5]);
typedef struct { sample_t top; const char *half, *full; } scale_t;
extern const scale_t graph_scale[2][GRAPH_SCALES];
#if HAS_RANGES
/* Four digits: ints + frac; scale: from A or W to units of the last digit */
typedef struct { uint8_t ints, frac; const char *unit; float scale; } view_t;
extern const view_t i_views[3], p_views[6];             /* current: by measuring range; power: by magnitude */
#endif
int graph_index(const graph_t *g, int back);
#define CAL_KINDS (HAS_RANGES ? 4 : 2)
#define CAL_RESTORE CAL_KINDS                           /* last option: factory calibration */
#define BATTERY_COUNT 18
extern const uint16_t battery_mah[BATTERY_COUNT];
#define LIST_ROWS 6
enum { CHG_ROW_TYPE, CHG_ROW_BATTERY, CHG_ROW_RATE, CHG_ROW_CELLS, CHG_ROWS };
bool charge_choice(const device_t *d, charge_plan_t *p);   /* the plan of what is chosen on the charging screen */
enum { EDIT_OVP = FIELD_CURRENT + 1, EDIT_OCP, EDIT_COUNT };
enum { PRG_KIND, PRG_TIMES, PRG_REST, PRG_ON = PRG_REST, PRG_OFF, PRG_CYCLE_ROWS };     /* PRG_REST: the steps, or the two times of a cycle */
static inline int prog_rows(const device_t *d) { return d->prog_set.cycles ? PRG_CYCLE_ROWS : PRG_REST + PROG_STEPS; }
/* The main screen shows a charge: it runs, or its result has not been dismissed yet */
static inline bool charge_shown(const device_t *d) { return d->charge.state != CHG_IDLE; }
#endif
