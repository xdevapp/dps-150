/* Random inputs and checks for comparing the C port with the reference (opendps150 dps-core). */
#ifndef COMMON_H
#define COMMON_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
static __attribute__((unused)) uint64_t st = 0x9E3779B97F4A7C15u;
static __attribute__((unused)) uint32_t rnd(void) { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return (uint32_t)(st >> 16); }
static __attribute__((unused)) float uni(float a, float b) { return a + (b - a) * (float)(rnd() / 4294967296.0); }
static __attribute__((unused)) float wild(void) { union { uint32_t u; float f; } x = { rnd() }; return x.f; }
static __attribute__((unused)) float val(float a, float b)
{
    static __attribute__((unused)) const float e[] = { 0, -0.0f, 5, 15, 2, 3, 0.5958f, NAN, INFINITY, -INFINITY, 0.01f, 3.29f, 7.5f, 10.5f, 1e9f };
    uint32_t r = rnd() % 20;
    return r == 0 ? wild() : r == 1 ? e[rnd() % (sizeof e / sizeof *e)] : uni(a, b);
}
static __attribute__((unused)) bool same(float a, float b) { return a == b || (a != a && b != b); }
#define CHECK(c, ...) do { n_checks++; if (!(c)) { printf("MISMATCH %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); puts(""); exit(1); } } while (0)
static __attribute__((unused)) unsigned long n_checks;

#endif
