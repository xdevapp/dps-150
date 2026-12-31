/* The device model is chosen at build time: -DBOARD_DPS150P, otherwise DPS-150. */
#ifndef MODEL_H
#define MODEL_H

#ifdef BOARD_DPS150P
#define MODEL_NAME "DPS-150P"
#define HAS_RANGES 1                    /* three current ranges: µA, mA, A */
#define CURR_DIGITS 7                   /* digits in MEAS replies: 0.1 µA, 1 µW */
#define POWER_DIGITS 6
#define HAS_FAST_OCP 1                  /* hardware overcurrent protection: PF4 -> PC8 -> PC9 */
#define PD_LEVELS 9, 12, 20, 28         /* CH224A */
#define PD_LEVEL_NAMES "9", "12", "20", "28"
#define PD_IS_LEVEL(v) ((v) == 9 || (v) == 12 || (v) == 20 || (v) == 28)
#define PD_DEFAULT 28                   /* the factory firmware always requests 28 V */
#define VIN_DIVIDER 12.0f
#define I_MEAS_PIN_THRESHOLD 0.5127f    /* voltage on PA3 from which the second segment applies */
#define STOCK_PAGE_ADDR 0x0803F000u     /* calibration; +0x800: settings. READ ONLY, both sectors */
#define STOCK_PAGE_LEN 0x990u
#define SECTOR_ADDR 0x0803E800u         /* this firmware's settings: a sector that is empty in the factory image */

#else
#define MODEL_NAME "DPS-150"
#define HAS_RANGES 0
#define CURR_DIGITS 4
#define POWER_DIGITS 3
#define HAS_FAST_OCP 0
#define PD_LEVELS 9, 12, 15, 20         /* CH224K */
#define PD_LEVEL_NAMES "9", "12", "15", "20"
#define PD_IS_LEVEL(v) ((v) == 9 || (v) == 12 || (v) == 15 || (v) == 20)
#define PD_DEFAULT 20
#define VIN_DIVIDER 14.3f
#define I_MEAS_PIN_THRESHOLD 0.5958f
#define STOCK_PAGE_ADDR 0x0803FC00u
#define STOCK_PAGE_LEN 400u
#define SECTOR_ADDR 0x0803F000u
#endif
#endif
