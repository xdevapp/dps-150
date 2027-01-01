/* Factory settings and calibration. READ ONLY: never write to sector 0x0803F800 (on the DPS-150P also 0x0803F000). */
#ifndef STOCK_H
#define STOCK_H
#include <stddef.h>
#include "calib.h"

typedef struct { float ovp_v, ocp_a, opp_w, otp_c, lvp_v; } limits_t;
typedef struct { float v, i; } preset_t;

typedef struct {
    uint8_t boot_flag;              /* 0 = start the application */
    limits_t limits;
    float v_set, i_set;
    calibration_t cal;
    preset_t presets[6];
} stock_settings_t;

#define STOCK_OK (-1)
#define STOCK_TOO_SHORT (-2)
/* STOCK_OK, STOCK_TOO_SHORT or the index of an implausible value (>= 0); unless OK, *out is not valid. */
int stock_parse(const uint8_t *page, size_t len, stock_settings_t *out);
#endif
