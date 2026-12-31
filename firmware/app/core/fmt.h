/* Reply text without printf. Numbers print exactly as "%.Nf" would. */
#ifndef FMT_H
#define FMT_H
#include <stddef.h>
#include <stdint.h>
typedef struct { char *p; size_t cap, n; } out_t;       /* p is always zero-terminated; text that does not fit is dropped */
void out_init(out_t *o, char *buf, size_t cap);
void out_ch(out_t *o, char c);
void out_str(out_t *o, const char *s);
void out_u32(out_t *o, uint32_t v);
void out_i32(out_t *o, int32_t v);
void out_hex(out_t *o, uint32_t v, int digits);
void out_float(out_t *o, float v, int frac);            /* frac 0..6 */
#endif
