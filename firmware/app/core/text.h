/* Text slices without memory allocation, and number parsing. */
#ifndef TEXT_H
#define TEXT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct { const char *p; size_t n; } str_t;
str_t str_trim(str_t s);
bool str_ieq(str_t s, const char *z, size_t n);         /* case-insensitive */
/* Cuts off the part up to sep; false when no parts are left (an empty string gives one empty part). */
bool str_split(str_t *rest, char sep, str_t *part);
bool str_float(str_t s, float *out);                    /* finite decimals only; nan/inf -> false */
static inline bool is_digit(char c) { return c >= '0' && c <= '9'; }
static inline char to_lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
#endif
