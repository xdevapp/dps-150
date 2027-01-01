#include "text.h"

static bool is_space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

str_t str_trim(str_t s)
{
    while (s.n && is_space(s.p[0])) { s.p++; s.n--; }
    while (s.n && is_space(s.p[s.n - 1])) s.n--;
    return s;
}

bool str_ieq(str_t s, const char *z, size_t n)
{
    if (s.n != n) return false;
    for (size_t i = 0; i < n; i++)
        if (to_lower(s.p[i]) != to_lower(z[i])) return false;
    return true;
}

bool str_split(str_t *rest, char sep, str_t *part)
{
    if (!rest->p) return false;
    size_t i = 0;
    while (i < rest->n && rest->p[i] != sep) i++;
    *part = (str_t){ rest->p, i };
    if (i == rest->n) rest->p = NULL;
    else { rest->p += i + 1; rest->n -= i + 1; }
    return true;
}

bool str_float(str_t s, float *out)
{
    static const double p10[] = { 1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
                                  1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22 };
    size_t i = 0;
    bool neg = false, any = false, frac = false;
    uint64_t m = 0;
    int e = 0;
    if (i < s.n && (s.p[i] == '-' || s.p[i] == '+')) neg = s.p[i++] == '-';
    for (; i < s.n; i++) {
        char c = s.p[i];
        if (c == '.' && !frac) { frac = true; continue; }
        if (!is_digit(c)) break;
        any = true;
        if (m < 100000000000000000u) { m = m * 10 + (uint64_t)(c - '0'); e -= frac; }
        else if (!frac) e++;                            /* beyond 18 digits: only the exponent counts */
    }
    if (!any) return false;
    if (i < s.n) {
        if (to_lower(s.p[i++]) != 'e') return false;
        bool eneg = false;
        int x = 0;
        if (i < s.n && (s.p[i] == '-' || s.p[i] == '+')) eneg = s.p[i++] == '-';
        if (i == s.n) return false;
        for (; i < s.n; i++) {
            if (!is_digit(s.p[i])) return false;
            if (x < 1000) x = x * 10 + s.p[i] - '0';
        }
        e += eneg ? -x : x;
    }
    double v = (double)m;
    if (m) {
        while (e > 0 && v < 1e40) { int k = e > 22 ? 22 : e; v *= p10[k]; e -= k; }
        while (e < 0 && v > 1e-60) { int k = e < -22 ? 22 : -e; v /= p10[k]; e += k; }
    }
    if (v > 3.4028234e38) return false;
    *out = (float)(neg ? -v : v);
    return true;
}
