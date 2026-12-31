/* C port against the Rust reference: results must match bit for bit (except the sign of zero and the kind of NaN). */
#include "common.h"
#include "limits.h"
#include "protect.h"

int ref_parse(const uint8_t *, size_t, float *);
void ref_calc(const uint8_t *, const float *, const float *, size_t, float *, uint32_t *);
int ref_protect(const uint8_t *, const float *, float, bool, const float *, float *);
int ref_limit(size_t, float *, size_t, int32_t, char *, uint8_t *);
void ref_smooth(const float *, size_t, float, float, float *);

static void flat(const stock_settings_t *s, float *o)
{
    *o++ = s->boot_flag; memcpy(o, &s->limits, 20); o += 5; *o++ = s->v_set; *o++ = s->i_set;
    const segmented_t *g[] = { &s->cal.v_meas, &s->cal.v_set, &s->cal.i_meas, &s->cal.i_set };
    for (int i = 0; i < 4; i++) { memcpy(o, g[i], 32); o += 8; }
    const linear_t l[] = { s->cal.v_meas_single, s->cal.i_meas_single, s->cal.v_set_single, s->cal.i_set_single };
    memcpy(o, l, 32); o += 8; memcpy(o, s->presets, 48);
}

static void t_page(const uint8_t *page, int iters)
{
    stock_settings_t s;
    float a[60], b[60];
    for (int k = 0; k < 200000; k++) {
        uint8_t p[STOCK_PAGE_LEN]; memcpy(p, page, sizeof p);
        size_t len = k % 50 ? sizeof p : rnd() % 300;
        if (k) { int i = rnd() % 53; float f = rnd() & 1 ? wild() : val(-1.2e5f, 1.2e5f); memcpy(p + 2 + 4 * i, &f, 4); p[0] = (uint8_t)rnd(); }
        int ra = stock_parse(p, len, &s), rb = ref_parse(p, len, b);
        CHECK(ra == rb, "parse %d %d", ra, rb);
        if (ra == STOCK_OK) { flat(&s, a); for (int i = 0; i < 60; i++) CHECK(same(a[i], b[i]), "field %d: %g %g", i, a[i], b[i]); }
    }
    CHECK(stock_parse(page, STOCK_PAGE_LEN, &s) == STOCK_OK, "factory settings page parses");

    enum { N = 1000 };
    static float x[N], y[N], f[3 * N]; static uint32_t u[5 * N];
    for (int k = 0; k < iters / N; k++) {
        for (int i = 0; i < N; i++) { x[i] = val(-1, 35); y[i] = val(-1, 35); }
        ref_calc(page, x, y, N, f, u);
        for (int i = 0; i < N; i++) {
            const calibration_t *c = &s.cal;
            CHECK(same(cal_output_voltage(c, x[i], y[i]), f[3 * i]), "output voltage %g %g", x[i], y[i]);
            CHECK(same(cal_output_current(c, x[i]), f[3 * i + 1]), "output current %g", x[i]);
            CHECK(same(cal_input_voltage(x[i]), f[3 * i + 2]), "input voltage %g", x[i]);
            CHECK(cal_vset_pwm(c, x[i]) == u[5 * i], "vset %g", x[i]);
            CHECK(cal_iset_pwm(c, x[i]) == u[5 * i + 1], "iset %g", x[i]);
            CHECK(cal_vset_pwm_q8(c, x[i]) == u[5 * i + 2], "vset q8 %g", x[i]);
            CHECK(cal_iset_pwm_q8(c, x[i]) == u[5 * i + 3], "iset q8 %g", x[i]);
            CHECK((uint32_t)vin_level(x[i]) == u[5 * i + 4], "input level %g", x[i]);
        }
    }
    int seen[6] = { 0 };
    for (int k = 0; k < iters; k++) {
        float pin[5] = { val(0, 2.3f), val(0, 3.3f), val(0, 3.3f), val(0, 3.3f), val(0, 3.3f) }, vs = val(0, 30), o[4], t = 0;
        limits_t l = { val(0, 31), val(0, 5.2f), val(0, 151), val(20, 99), val(0, 30) };
        bool has = rnd() % 8 != 0;
        int rb = ref_protect(page, pin, vs, has, &l.ovp_v, o);
        measurements_t m = meas_convert(pin, has ? &s.cal : NULL, vs);
        bool ok = ntc_celsius(m.temp_pin, &t);
        int ra = protect_check(&m, ok, t, &l);
        CHECK(ra == rb, "protection %d %d", ra, rb);
        CHECK(same(m.v_in, o[0]) && same(m.v_out, o[1]) && same(m.i_out, o[2]), "measurements");
        CHECK(same(ok ? t : -999.0f, o[3]), "NTC %g: %.9g %.9g", pin[3], t, o[3]);
        seen[ra]++;
    }
    for (int i = 0; i < 6; i++) CHECK(seen[i] > 100, "protection %d hardly ever occurred", i);
}

static void t_limits(int iters)
{
    limits_t a = { 30, 5.1f, 150, 80, 5 }, b = a;
    for (int k = 0; k < iters; k++) {
        int it = rnd() % LIM_COUNT, d = rnd() % 8; int32_t steps = rnd() % 9 ? (int32_t)(rnd() % 41) - 20 : (int32_t)rnd();
        if (rnd() % 16 == 0) { float v[5]; for (int i = 0; i < 5; i++) v[i] = val(-1, 160); memcpy(&a, v, 20); b = a; }
        char ta[9] = { 0 }, tb[9] = { 0 }; uint8_t pa[6] = { 0 }, pb[6] = { 0 };
        int rb = ref_limit((size_t)it, &b.ovp_v, (size_t)d, steps, tb, pb);
        limit_step(it, &a, d, steps);
        int ra = limit_text(it, &a, ta, pa);
        CHECK(ra == rb && !strcmp(ta, tb) && !memcmp(pa, pb, 6), "text %s %s", ta, tb);
        for (int i = 0; i < 5; i++) CHECK(same((&a.ovp_v)[i], (&b.ovp_v)[i]), "limit %d", i);
    }
    limit_set(LIM_OVP, &a, 12.0f); limit_set(LIM_OVP, &a, NAN);
    CHECK(a.ovp_v == 12.0f, "NaN must not change a limit");
}

static void t_smooth(int rounds)
{
    enum { N = 500 };
    static float x[N], o[N];
    for (int k = 0; k < rounds; k++) {
        float al = uni(0.01f, 1), j = uni(0, 2); smooth_t s = { 0 };
        for (int i = 0; i < N; i++) x[i] = val(0, 3);
        ref_smooth(x, N, al, j, o);
        for (int i = 0; i < N; i++) CHECK(same(smooth_update(&s, x[i], al, j), o[i]), "smoothing %d", i);
    }
}

int main(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        uint8_t p[STOCK_PAGE_LEN]; FILE *f = fopen(argv[i], "rb");
        long off = 0;
        if (!f) { printf("%s: no such file, skipped\n", argv[i]); continue; }
        fseek(f, 0, SEEK_END); if (ftell(f) == 4096) off = 0xC00;     /* a 4 KB copy that starts at 0x0803F000 */
        fseek(f, off, SEEK_SET); size_t n = fread(p, 1, sizeof p, f); fclose(f);
        CHECK(n == sizeof p, "%s: %zu bytes", argv[i], n);
        t_page(p, 2000000); printf("%s: match\n", argv[i]);
    }
    t_limits(1000000); t_smooth(2000);
    printf("PORT = REFERENCE, checks: %lu\n", n_checks);
}
