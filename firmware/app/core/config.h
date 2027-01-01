/* This firmware's settings in the flash sector SECTOR_ADDR. Format compatible with opendps150 v0.2.1 (versions 1..5):
 * "DPSC", u16 version, u16 length, data, u32 CRC-32. Never write to the factory sectors. */
#ifndef CONFIG_H
#define CONFIG_H
#include <stddef.h>
#include "setpoint.h"
#include "stock.h"
#include "range.h"

#define CONFIG_VERSION 5
#define CONFIG_RECORD_LEN 476u
#define AUTO_OFF_DEFAULT_MIN 5

typedef struct {
    calibration_t cal;
    setpoints_t setpoint;
    uint32_t pd_volts;                      /* one of PD_LEVELS */
    uint32_t flags;
    bool has_presets;
    setpoints_t presets[N_PRESETS];
    bool has_vin_cal[VIN_LEVEL_COUNT];
    volt_cal_t vin_cal[VIN_LEVEL_COUNT];
    bool has_limits;                        /* false: limits come from the factory page */
    limits_t limits;
    uint8_t brightness;                     /* 1..14, 0 = default */
    uint16_t auto_off_min;                  /* 0 = never */
} config_t;

typedef enum { CONFIG_OK, CONFIG_NO_RECORD, CONFIG_BAD_VERSION, CONFIG_BAD_CRC } config_result_t;
config_result_t config_load(const uint8_t *b, size_t len, config_t *out);
void config_store(const config_t *c, uint8_t out[CONFIG_RECORD_LEN]);
uint32_t crc32(const uint8_t *data, size_t len);

/* flags: 0 always means the default behaviour */
typedef struct { bool key_on, usb_on, usb_off; } output_policy_t;
output_policy_t policy_from_flags(uint32_t flags);
uint32_t policy_to_flags(output_policy_t p, uint32_t flags);
static inline uint8_t ui_from_flags(uint32_t f) { return (f >> 8) & 0xF; }
static inline uint32_t ui_to_flags(uint32_t f, uint8_t ui) { return (f & ~0xF00u) | (ui & 0xFu) << 8; }
#define FLAG_NO_USB_GROUND_NOTICE (1u << 19)

#define VOLUME_STEP_COUNT 10
extern const uint8_t volume_steps[VOLUME_STEP_COUNT];
int volume_index(uint8_t v);
typedef struct { uint8_t volume, click, alarm, alarm_tone; } sound_t;
sound_t sound_from_flags(uint32_t flags);
uint32_t sound_to_flags(sound_t s, uint32_t flags);

/* Extra block after the main record, in the same sector, so the opendps150 record format stays unchanged. "DPSR", data, CRC-32 */
#define EXTRA_OFFSET 0x200u
/* battery and off_*: indexes into the tables in ui/app.c (off_*: 0 = never) */
typedef struct { float zero_ua, zero_ma; uint8_t battery, off_time, off_charge, off_current; linear_t i_ua, i_ma; } extra_t;
/* zero offset, A; battery capacity index; own calibration of the low ranges, k = 0: factory. Zero offsets and k,d pairs: DPS-150P only */
#define EXTRA_DEFAULT (extra_t){ .battery = 7 }                         /* 1000 mAh */
#define EXTRA_LEN (4u + 28u + 4u)
/* What was last chosen on the charging screen; a block of its own right after the extra one. "DPSB", data, CRC-32 */
#define CHARGE_SET_OFFSET (EXTRA_OFFSET + EXTRA_LEN)
#define CHARGE_SET_LEN 12u
typedef struct { uint8_t type, rate, battery, cells; } charge_set_t;    /* charge_type_t; index of the rate; index into battery_mah in ui/app.c; NiMH cells */
#define CHARGE_SET_DEFAULT (charge_set_t){ .battery = 7, .cells = 1 }
/* Behaviour of the output; one more block of its own. "DPSO", data, CRC-32. Zeros: off */
#define OUT_SET_OFFSET (CHARGE_SET_OFFSET + CHARGE_SET_LEN)
#define OUT_SET_LEN 12u
typedef struct { uint8_t fuse, ramp, lang, spare; } out_set_t;          /* lang: of the screens; indexes into fuse_ms and ramp_ms in device.c */
void out_set_store(const out_set_t *s, uint8_t out[OUT_SET_LEN]);
bool out_set_load(const uint8_t *b, out_set_t *s);
/* The memory cells' own limits: 0 = loading the cell leaves the limit as it is. "DPSL", data, CRC-32 */
#define CELL_LIM_OFFSET (OUT_SET_OFFSET + OUT_SET_LEN)
#define CELL_LIM_LEN (8u + 4u * N_PRESETS)
typedef struct { uint16_t ovp, ocp; } cell_lim_t;                       /* units of limit_format: 0.01 V, mA */
void cell_lim_store(const cell_lim_t s[N_PRESETS], uint8_t out[CELL_LIM_LEN]);
bool cell_lim_load(const uint8_t *b, cell_lim_t s[N_PRESETS]);          /* values out of range read as 0 */
/* Program: a list of voltages, or on-off cycles. Times in 0.1 s. "DPSP", data, CRC-32 */
#define PROG_SET_OFFSET (CELL_LIM_OFFSET + CELL_LIM_LEN)
#define PROG_SET_LEN 52u
#define PROG_STEPS 8
#define PROG_DS_MAX 60000u                                              /* 100 min */
#define PROG_TIMES_MAX 9999u
typedef struct {
    uint8_t cycles, spare[3];                                           /* cycles: on-off instead of the list */
    uint16_t repeat, count, on_ds, off_ds;                              /* repeat: runs of the list; count: of the cycle; 0 = until stopped */
    struct { uint16_t cv, ds; } step[PROG_STEPS];                       /* 0.01 V, 0 = output off; ds = 0: step not used */
} prog_set_t;
#define PROG_SET_DEFAULT (prog_set_t){ .repeat = 1, .count = 100, .on_ds = 10, .off_ds = 10 }
void prog_set_store(const prog_set_t *s, uint8_t out[PROG_SET_LEN]);
bool prog_set_ok(const prog_set_t *s);
bool prog_set_load(const uint8_t *b, prog_set_t *s);
void charge_set_store(const charge_set_t *s, uint8_t out[CHARGE_SET_LEN]);
bool charge_set_load(const uint8_t *b, charge_set_t *s);
void extra_store(const extra_t *e, uint8_t out[EXTRA_LEN]);
bool low_range_ok(const linear_t *l, bool ma);              /* 100..400 µA/V or 10..40 mA/V; offset within the same bound as the zero offset */
bool extra_load(const uint8_t *b, extra_t *e);
#if HAS_RANGES
#define UI_LIGHT 1u
#define UI_A_ONLY 2u
#endif

/* Setpoint journal after the record: appended without erasing, so it works with the output on. */
#define JOURNAL_OFFSET 0x400u
#define JOURNAL_END 0x800u
#define JOURNAL_ENTRY 8u
void journal_entry(setpoints_t s, uint8_t out[JOURNAL_ENTRY]);
/* Last valid setpoint (true if there is one) and the offset of free space in the sector (0 = full). */
bool journal_scan(const uint8_t *area, size_t len, setpoints_t *last, uint32_t *free_off);
#endif
