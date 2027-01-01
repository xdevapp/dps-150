/* Board check screen: keys, encoder, USB, the settings read from flash. */
#ifndef SCREEN_CHECK_H
#define SCREEN_CHECK_H
#include <stdbool.h>
#include "fn.h"
typedef struct {
    uint8_t held, seen;             /* bits KEY_HOME..KEY_RUN: down now; pressed at least once */
    int32_t encoder;
    int32_t v_set, i_set;           /* 0.01 V; mA */
    uint32_t pd_volts, brightness, seconds;
    bool usb, port, cal_user, page_ok;
} check_t;
void screen_check(fn_ctx *c, void *state);
#endif
