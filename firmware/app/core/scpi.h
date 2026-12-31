/* Parser of SCPI commands from USB. The commands of opendps150 v0.2.1 and a few more. */
#ifndef SCPI_H
#define SCPI_H
#include "melody.h"
#include "model.h"

typedef enum {
    CMD_IDN, CMD_RESET, CMD_SET_VOLT, CMD_GET_VOLT, CMD_SET_CURR, CMD_GET_CURR, CMD_SET_OUTPUT, CMD_GET_OUTPUT,
    CMD_GET_MODE, CMD_MEAS_VOLT, CMD_MEAS_CURR, CMD_MEAS_POWER, CMD_MEAS_VIN, CMD_MEAS_TEMP, CMD_MEAS_ALL,
    CMD_SET_STREAM, CMD_GET_STREAM, CMD_SET_PD, CMD_GET_PD, CMD_GET_ERROR, CMD_SET_SEQ, CMD_SET_DITHER, CMD_SET_RAMP,
    CMD_BOOTLOADER, CMD_READ_FLASH, CMD_SET_CAL, CMD_GET_CAL, CMD_CAL_SAVE, CMD_CAL_RESET, CMD_GET_CAL_SOURCE,
    CMD_GET_CAL_VIN, CMD_GET_CAL_VIN_STORED, CMD_CLEAR_CAL_VIN, CMD_SET_PERM, CMD_GET_PERM, CMD_SAVE, CMD_BEEP,
    CMD_SET_BEEP_VOL, CMD_GET_BEEP_VOL, CMD_PLAY, CMD_SET_PRESET, CMD_GET_PRESET, CMD_LOAD_PRESET, CMD_SET_LIMIT, CMD_GET_LIMIT,
    CMD_GET_REASON, CMD_SET_WATCHDOG, CMD_GET_WATCHDOG, CMD_SET_AUTO, CMD_GET_AUTO, CMD_GET_STATS, CMD_RESET_STATS, CMD_SCREEN,   /* not in opendps150 */
#if HAS_RANGES
    CMD_SET_RANGE, CMD_GET_RANGE, CMD_MEAS_RANGE, CMD_SET_CAL_LOW, CMD_GET_CAL_LOW,
#endif
    CMD_NONE = 0xFF
} cmd_id_t;

enum { CAL_VSET, CAL_VMEAS, CAL_ISET, CAL_IMEAS };
enum { PERM_KEY_ON, PERM_USB_ON, PERM_USB_OFF };
enum { LIMIT_TIME, LIMIT_CHARGE, LIMIT_CURRENT };          /* auto off: s, mAh, A */
enum { PRESET_HAS_V = 1, PRESET_HAS_I = 2 };                /* u in CMD_SET_PRESET and CMD_GET_PRESET */

typedef struct {
    uint8_t id;             /* cmd_id_t */
    uint8_t index;          /* preset 0..5, limit_item_t, CAL_*, PERM_* */
    uint32_t u;             /* 0/1, PD volts, address, Hz, volume, segment, sequence */
    uint32_t u2;            /* ms in CMD_BEEP */
    float a, b;             /* value; calibration k and d; preset V and A */
    melody_t melody;        /* CMD_PLAY only */
} scpi_cmd_t;

typedef enum {
    SCPI_OK = 0, SCPI_PARAM_NOT_ALLOWED = -108, SCPI_MISSING_PARAM = -109, SCPI_UNDEFINED_HEADER = -113,
    SCPI_SUFFIX_RANGE = -114, SCPI_DATA_TYPE = -104, SCPI_EXECUTION = -200, SCPI_PROTECTED = -203,
    SCPI_CONFLICT = -221, SCPI_OUT_OF_RANGE = -222
} scpi_error_t;

#define READ_FLASH_LEN 64u
bool scpi_next(str_t *line, str_t *cmd);                    /* next non-empty command of the line (separated by ';') */
scpi_error_t scpi_parse(str_t cmd, scpi_cmd_t *out);
const char *scpi_message(scpi_error_t e);
#endif
