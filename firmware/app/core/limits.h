/* Digit-by-digit editing of the protection limits; the step is counted in whole units of the lowest digit. */
#ifndef LIMITS_H
#define LIMITS_H
#include "stock.h"

typedef enum { LIM_OVP, LIM_OCP, LIM_OPP, LIM_OTP, LIM_LVP, LIM_COUNT } limit_item_t;
typedef struct { uint8_t int_digits, frac_digits; uint32_t max; } num_format_t;

extern const num_format_t limit_format[LIM_COUNT];

float limit_get(limit_item_t it, const limits_t *l);
void limit_set(limit_item_t it, limits_t *l, float v);
uint32_t limit_units(limit_item_t it, const limits_t *l);
void limit_set_units(limit_item_t it, limits_t *l, uint32_t u);
int limit_digits(limit_item_t it);
void limit_step(limit_item_t it, limits_t *l, int digit, int32_t steps);  /* digit 0 = highest */
/* "05.00" and the positions of the digits in the text; returns the length (without the terminating zero). */
int limit_text(limit_item_t it, const limits_t *l, char out[8], uint8_t pos[6]);
#endif
