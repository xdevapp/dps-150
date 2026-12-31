#include "model.h"
#include "fmt.h"
#include <math.h>

void out_init(out_t *o, char *buf, size_t cap) { o->p = buf; o->cap = cap; o->n = 0; buf[0] = 0; }
void out_ch(out_t *o, char c)
{
    if (o->n + 1 < o->cap) { o->p[o->n++] = c; o->p[o->n] = 0; }
}
void out_str(out_t *o, const char *s) { while (*s) out_ch(o, *s++); }

static void digits(out_t *o, uint64_t v, int min)
{
    char t[20]; int n = 0;
    do { t[n++] = (char)('0' + (int)(v % 10u)); v /= 10u; } while (v || n < min);
    while (n) out_ch(o, t[--n]);
}
void out_u32(out_t *o, uint32_t v) { digits(o, v, 1); }
void out_i32(out_t *o, int32_t v)
{
    if (v < 0) out_ch(o, '-');
    digits(o, v < 0 ? 0u - (uint32_t)v : (uint32_t)v, 1);
}
void out_hex(out_t *o, uint32_t v, int n)
{
    while (n--) out_ch(o, "0123456789ABCDEF"[(v >> (4 * n)) & 15u]);
}
void out_float(out_t *o, float v, int frac)
{
#if HAS_RANGES
    static const uint32_t p10[8] = { 1, 10, 100, 1000, 10000, 100000, 1000000, 10000000 };
#else
    static const uint32_t p10[7] = { 1, 10, 100, 1000, 10000, 100000, 1000000 };
#endif
    if (isnan(v)) { out_str(o, "NaN"); return; }
    if (signbit(v)) out_ch(o, '-');
    /* 24 mantissa bits * 10^6 fit exactly into a double, so the rounding (to even) is exact */
    double x = fabs((double)v) * (double)p10[frac];
    if (x >= 1e18) { out_str(o, "inf"); return; }
    uint64_t u = (uint64_t)x; double r = x - (double)u;
    if (r > 0.5 || (r == 0.5 && (u & 1u))) u++;
    digits(o, u / p10[frac], 1);
    if (frac) { out_ch(o, '.'); digits(o, u % p10[frac], frac); }
}
