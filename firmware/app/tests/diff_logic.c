/* C port against the Rust reference: setpoints, keys, settings, melodies, SCPI. */
#include "common.h"
#include "config.h"
#include "input.h"
#include "scpi.h"

typedef struct { uint32_t id, index, u, u2; float a, b; uint32_t len; uint16_t notes[64][2]; } ref_cmd_t;
int ref_scpi(const char *, size_t, ref_cmd_t *);
bool ref_message(int, const char *, size_t);
size_t ref_split(const char *, size_t, char *);
int ref_melody(const char *, size_t, uint16_t (*)[2]);
int ref_config(const uint8_t *, size_t, uint8_t *);
void ref_flags(uint32_t, uint32_t, uint32_t *);
void ref_journal(const uint8_t *, size_t, uint32_t *);
void ref_jentry(uint32_t, uint32_t, uint8_t *);
bool ref_editor(uint32_t *, uint32_t, int32_t, char *, uint8_t *);
void ref_from_float(float, float, uint32_t *);
void ref_debounce(const uint32_t *, const uint32_t *, size_t, uint32_t (*)[3]);

#define PICK(a) (a)[rnd() % (sizeof(a) / sizeof *(a))]

static void t_editor(int n)
{
    editor_t e = EDITOR_INIT; setpoints_t s = { 5000, 1000 };
    for (int k = 0; k < n; k++) {
        uint32_t op = rnd() % 7; int32_t d = rnd() % 9 ? (int32_t)(rnd() % 21) - 10 : (int32_t)rnd();
        uint32_t st[6] = { e.field, e.digit, e.preset_mode, e.preset, s.v_mv, s.i_ma };
        char ta[10], tb[10]; uint8_t pa[8], pb[8]; bool r = false;
        bool rr = ref_editor(st, op, d, tb, pb);
        switch (op) {
        case 0: editor_switch_field(&e); break; case 1: editor_rotate(&e); break;
        case 2: editor_left(&e); break; case 3: editor_right(&e); break;
        case 4: r = editor_step(&e, &s, d); break; case 5: r = editor_step_preset(&e, d); break;
        default: r = editor_selected(&e, FIELD_CURRENT); }
        uint32_t sa[6] = { e.field, e.digit, e.preset_mode, e.preset, s.v_mv, s.i_ma };
        field_text(s, FIELD_VOLTAGE, ta, pa); field_text(s, FIELD_CURRENT, ta + 5, pa + 4);
        CHECK(r == rr && !memcmp(sa, st, sizeof st), "editor op %u", op);
        CHECK(!memcmp(ta, tb, 10) && !memcmp(pa, pb, 8), "text %.10s %.10s", ta, tb);
        float v = val(-1, 35); float i = val(-1, 6); uint32_t o[2]; ref_from_float(v, i, o);
        setpoints_t f = setpoints_from_float(v, i);
        CHECK(f.v_mv == o[0] && f.i_ma == o[1], "setpoint %g %g: %u %u", v, i, f.v_mv, o[0]);
    }
}

static void t_keys(int rounds)
{
    enum { N = 400 }; static uint32_t raw[N], t[N], o[N][3];
    for (int r = 0; r < rounds; r++) {
        debouncer_t d = { 0 }; uint32_t now = r & 1 ? 0xFFFFFF00u : rnd() % 1000, x = 0;   /* including wrap-around of the time counter */
        for (int k = 0; k < N; k++) { if (rnd() % 6 == 0) x ^= 1u << rnd() % 8; raw[k] = x; t[k] = now += rnd() % 9; }
        ref_debounce(raw, t, N, o);
        for (int k = 0; k < N; k++) { key_events_t e = debounce_update(&d, raw[k], t[k]); CHECK(!memcmp(&e, o[k], 12), "keys %d/%d", r, k); }
    }
}

static void t_config(int n)
{
    static const uint16_t len[] = { 0, 176, 224, 432, 460, 464 };
    int seen[4] = { 0 };
    for (int k = 0; k < n; k++) {
        uint8_t b[CONFIG_RECORD_LEN + 8], a[CONFIG_RECORD_LEN] = { 0 }, r[CONFIG_RECORD_LEN] = { 0 }; config_t c;
        uint16_t ver = (uint16_t)(rnd() % 12 ? 1 + rnd() % 5 : rnd() % 8), l = ver < 6 ? len[ver] : 464;
        for (size_t i = 0; i < sizeof b; i += 4) { float f = val(-5, 30000); uint32_t u = rnd() % 40000; memcpy(b + i, rnd() & 1 ? (void *)&f : (void *)&u, 4); }
        if (l >= 432) for (int i = 0; i < 4; i++) { uint32_t p = rnd() & 1; memcpy(b + 8 + 224 + 52 * i, &p, 4); if (rnd() & 1) for (int j = 0; j < 12; j++) { float f = uni(-50, 5000); memcpy(b + 8 + 228 + 52 * i + 4 * j, &f, 4); } }
        if (l >= 460 && rnd() % 3) for (int j = 0; j < 5; j++) { float f = uni(0, 150); memcpy(b + 8 + 436 + 4 * j, &f, 4); }
        memcpy(b, "DPSC", 4); memcpy(b + 4, &ver, 2); memcpy(b + 6, &l, 2);
        uint32_t crc = crc32(b, 8u + l); memcpy(b + 8 + l, &crc, 4);
        if (rnd() % 10 == 0) b[rnd() % sizeof b] ^= (uint8_t)(1u << rnd() % 8);
        size_t n_in = rnd() % 10 ? sizeof b : rnd() % sizeof b;
        int ra = config_load(b, n_in, &c), rb = ref_config(b, n_in, r);
        CHECK(ra == rb, "settings %d %d", ra, rb); seen[ra]++;
        if (ra == CONFIG_OK) { config_store(&c, a); CHECK(!memcmp(a, r, sizeof a), "stored record, version %u", ver); }
    }
    for (int i = 0; i < 4; i++) CHECK(seen[i] > 50, "result %d hardly ever occurred", i);
    CHECK(crc32((const uint8_t *)"123456789", 9) == 0xCBF43926u, "CRC");
}

static void t_flags(int n)
{
    for (int k = 0; k < n; k++) {
        uint32_t f = rnd(), x = rnd(), o[7]; ref_flags(f, x, o);
        output_policy_t p = policy_from_flags(f), p2 = { x & 1, x >> 1 & 1, x >> 2 & 1 };
        sound_t s = sound_from_flags(f), s2 = { (uint8_t)x, (uint8_t)(x >> 8), (uint8_t)(x >> 16), (uint8_t)(x >> 24) };
        uint32_t su; memcpy(&su, &s, 4);
        uint32_t a[7] = { p.key_on | p.usb_on << 1 | p.usb_off << 2, policy_to_flags(p2, f), ui_from_flags(f), ui_to_flags(f, (uint8_t)x), su, sound_to_flags(s2, f), (uint32_t)volume_index((uint8_t)x) };
        for (int i = 0; i < 7; i++) CHECK(a[i] == o[i], "flags %d: %08x %08x", i, a[i], o[i]);
    }
    for (int k = 0; k < n / 10; k++) {
        uint8_t j[0x400], e[8], er[8]; memset(j, 0xFF, sizeof j); size_t m = rnd() % 129, len = rnd() % 4 ? sizeof j : rnd() % sizeof j;
        for (size_t i = 0; i < m && i < 128; i++) { setpoints_t s; s.v_mv = rnd() % 70000; s.i_ma = rnd() % 6000; journal_entry(s, e); ref_jentry(s.v_mv, s.i_ma, er); CHECK(!memcmp(e, er, 8), "journal entry"); memcpy(j + 8 * i, e, rnd() % 10 ? 8 : rnd() % 8);
            if (rnd() % 10 == 0) { uint16_t w[4] = { 1, 2, 0x5054, (uint16_t)~(1 ^ 2 ^ 0x5054) }; memcpy(j + 8 * i, w, 8); } }     /* checksum is right, the tag is not ours */
        setpoints_t l = { 0, 0 }; uint32_t fr, o[4]; bool found = journal_scan(j, len, &l, &fr); ref_journal(j, len, o);
        CHECK(found == o[0] && l.v_mv == o[1] && l.i_ma == o[2] && fr == o[3], "journal scan");
    }
}

static const char *const heads[] = {
    "*IDN", "*RST", "[SOURce]:VOLTage:[LEVel]", "[SOURce]:CURRent:[LEVel]", "OUTPut:[STATe]", "OUTPut:MODE", "MEASure:[SCALar]:VOLTage:[DC]", "MEASure:[SCALar]:CURRent:[DC]",
    "MEASure:[SCALar]:POWer:[DC]", "MEASure:VOLTage:INPut", "MEASure:TEMPerature", "MEASure:ALL", "MEASure:STREam", "SYSTem:PD", "SYSTem:ERRor:[NEXT]", "CALibration:VSET",
    "CALibration:VMEAS", "CALibration:ISET", "CALibration:IMEAS", "CALibration:SAVE", "CALibration:RESet", "CALibration:SOURce", "CALibration:VIN", "CALibration:VIN:STORed", "CALibration:VIN:CLEar",
    "OUTPut:PERMission:KEY", "OUTPut:PERMission:USB:ON", "OUTPut:PERMission:USB:OFF", "SYSTem:SAVE", "SYSTem:BEEPer", "SYSTem:BEEPer:VOLume", "SYSTem:BEEPer:PLAY",
    "PROTection:OVP", "PROTection:OCP", "PROTection:OPP", "PROTection:OTP", "PROTection:LVP", "PRESet#", "PRESet#:VOLTage", "PRESet#:CURRent", "PRESet#:LOAD",
    "SYSTem:BOOTloader", "SYSTem:DEBug:READ", "SYSTem:DEBug:DITHer", "SYSTem:DEBug:RAMP", "SYSTem:DEBug:SEQuence", "FOO:BAR", "A:B:C:D:E" };

static size_t put_num(char *o)
{
    static const char *const suf[] = { "", "", "", "", "", "V", "A", "mV", "mA", " V", "v", "W" };
    static const char *const odd[] = { "0", "1", "2", "3", "9", "12", "15", "20", "100", "-0", "5.", ".5", "+1", ".", "", "1.2.3", "1e2", "2E-1", "1e", "e5", "--1", "007" };
    int r = (int)(rnd() % 10);
    const char *u = PICK(suf), *w = PICK(odd); uint32_t k = rnd(); float f = uni(-2, r < 8 ? 35 : 25000);
    if (r < 3) return (size_t)sprintf(o, "%s%s", w, u);
    if (r < 5) return (size_t)sprintf(o, "%u%s", k % 200, u);
    return (size_t)sprintf(o, "%.*f%s", (int)(k % 6), (double)f, u);
}

static size_t gen_melody(char *o)
{
    static const char *const pre[] = { "", "", "d=8,o=5,b=140:", "x:d=16, o=6 ,b=90:", "name::", "d=3:", "b=5:", "o=9:", "D=4:", "d:", "b=000120:", "a:b:c:" };
    const char *q = rnd() % 5 ? "" : "\""; size_t n = (size_t)sprintf(o, "%s%s", q, PICK(pre)); int cnt = rnd() % 20 ? (int)(rnd() % 8) : 60 + (int)(rnd() % 8);
    if (cnt >= 60 && rnd() % 3) {                                               /* long melody without errors */
        n = 0; for (int i = 0; i < cnt; i++) n += (size_t)sprintf(o + n, "%s%c", i ? "," : "", "cdefgabhp"[rnd() % 9]);
        return n;
    }
    for (int i = 0; i < cnt; i++) {
        static const char *const du[] = { "", "", "", "1", "2", "4", "8", "16", "32", "3", "64" }, *const su[] = { "", "", "", "#", ".", "6", "8", "4.", "#5", "3", "9", "#8." };
        const char *d = rnd() % 3 ? PICK(du) : ""; const char *x = rnd() % 2 ? PICK(su) : ""; uint32_t lim = rnd() % 5 ? 9 : 12;
        n += (size_t)sprintf(o + n, "%s%s%c%s", i ? "," : "", d, "cdefgabhpCPx"[rnd() % lim], x);
    }
    if (rnd() % 5 == 0) o[n++] = '"';
    o[n] = 0; return n;
}

static size_t gen_cmd(char *o)
{
    const char *h = PICK(heads); size_t n = 0; bool lng = rnd() & 1;
    if (rnd() % 8 == 0) o[n++] = ' ';
    if (rnd() % 8 == 0) o[n++] = ':';
    while (*h) {
        bool opt = *h == '['; h += opt; bool skip = opt && rnd() % 2; const char *s = h; while (*h && *h != ':' && *h != ']') h++;
        if (!skip) {
            if (n && o[n - 1] != ':' && o[n - 1] != ' ') o[n++] = ':';
            for (; s < h; s++) {
                if (*s == '#') { n += (size_t)sprintf(o + n, "%u", rnd() % 12 ? rnd() % 8 : rnd() % 2000); continue; }
                if (!lng && *s >= 'a' && *s <= 'z') continue;
                o[n++] = rnd() & 1 ? *s : to_lower(*s);
            }
        }
        h += *h == ']'; h += *h == ':';
    }
    bool q = rnd() % 3 == 0; if (q) o[n++] = '?';
    if (rnd() % (q ? 5 : 10)) {
        static const char *const sp[] = { " ", " ", "  ", "\t", " \r" }, *const w[] = { "ON", "off", "1", "0", "On ", "yes", "0x08000000", "0x0803FFC0", "0X0803ffc1", "134248448", "0x", "0x+8000000", "4294967296", "0xZZ" };
        n += (size_t)sprintf(o + n, "%s", PICK(sp));
        switch (rnd() % 5) {
        case 0: n += (size_t)sprintf(o + n, "%s", PICK(w)); break;
        case 1: n += gen_melody(o + n); break;
        default: for (int c = (int)(1 + rnd() % 4); c--;) { n += put_num(o + n); if (c) n += (size_t)sprintf(o + n, "%s", rnd() % 4 ? "," : " , "); } }
    }
    for (int m = rnd() % 5 ? 0 : 1 + (int)(rnd() % 3); m-- && n;) {              /* corrupt it */
        size_t i = rnd() % n;
        if (rnd() & 1) o[i] = rnd() % 6 ? " :?;,.#*[]+-eE019mVA"[rnd() % 20] : (char)(1 + rnd() % 127);
        else { memmove(o + i, o + i + 1, n - i - 1); n--; }
    }
    o[n] = 0; return n;
}

/* Allowed differences from the reference: exponent notation (rounding), and the port rejects nan/inf and overflow. */
static bool has_nonfinite(const char *s, size_t n)
{
    for (size_t i = 0; i + 2 < n; i++) if (str_ieq((str_t){ s + i, 3 }, "nan", 3) || str_ieq((str_t){ s + i, 3 }, "inf", 3)) return true;
    return false;
}
static bool has_exponent(const char *s, size_t n)
{
    for (size_t i = 0; i + 1 < n; i++) if ((is_digit(s[i]) || s[i] == '.') && to_lower(s[i + 1]) == 'e') return true;
    return false;
}
static bool near(float a, float b, bool e) { return a == b || (e && fabsf(a - b) <= 2.5e-7f * fabsf(b)); }

static void t_scpi(int n)
{
    static unsigned ok[45]; static scpi_cmd_t c; static ref_cmd_t r;
    static char s[4096], a[8192], b[8192];
    for (int k = 0; k < n; k++) {
        size_t l = gen_cmd(s); bool e = has_exponent(s, l);
        char *exact = malloc(l ? l : 1); memcpy(exact, s, l);                       /* exact-size copy, so the sanitizer sees the end of the buffer */
        int ra = scpi_parse((str_t){ exact, l }, &c), rb = ref_scpi(s, l, &r);
        free(exact);
        if (ra != rb && ra == SCPI_DATA_TYPE && (has_nonfinite(s, l) || (e && rb != 0) || (rb == 0 && !(isfinite(r.a) && isfinite(r.b))))) continue;
        CHECK(ra == rb, "'%s' -> %d %d", s, ra, rb);
        if (ra) { CHECK(ref_message(ra, scpi_message(ra), strlen(scpi_message(ra))), "error text %d", ra); continue; }
        CHECK(c.id == r.id && c.index == r.index && c.u == r.u && c.u2 == r.u2, "'%s' -> id %u %u u %u %u", s, c.id, r.id, c.u, r.u);
        CHECK(near(c.a, r.a, e) && near(c.b, r.b, e), "'%s' -> %.9g %.9g", s, c.a, r.a);
        CHECK(c.melody.len == r.len && !memcmp(c.melody.notes, r.notes, 4 * r.len), "melody '%s'", s);
        ok[c.id]++;
    }
    for (int i = 0; i < 45; i++) CHECK(ok[i] > 20, "command %d hardly ever occurred: %u", i, ok[i]);
    for (int k = 0; k < n / 10; k++) {
        size_t l = 0, x = 0; for (int i = (int)(rnd() % 4); i--;) { l += gen_cmd(s + l); s[l++] = ';'; } s[l] = 0;
        str_t line = { s, l }, q; while (scpi_next(&line, &q)) { memcpy(a + x, q.p, q.n); x += q.n; a[x++] = '\n'; }
        size_t y = ref_split(s, l, b); CHECK(x == y && !memcmp(a, b, x), "split '%s'", s);
    }
    static const char *const bad[] = { "VOLT nan", "VOLT inf", "CURR -inf", "CAL:VSET 0,nan,0", "CAL:VSET 0,1,infinity", "VOLT 1e39", "PROT:OVP nan" };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) CHECK(scpi_parse((str_t){ bad[i], strlen(bad[i]) }, &c) == SCPI_DATA_TYPE, "%s", bad[i]);
}

static void t_melody(int n)
{
    static char s[2048]; static melody_t m; static uint16_t o[64][2]; int good = 0, lng = 0;
    for (int k = 0; k < n; k++) {
        size_t l = gen_melody(s); if (rnd() % 6 == 0 && l) s[rnd() % l] = (char)(1 + rnd() % 127);
        int r = ref_melody(s, l, o); melody_result_t a = melody_parse((str_t){ s, l }, &m);
        CHECK(a == (r >= 0 ? MELODY_OK : r == -1 ? MELODY_SYNTAX : MELODY_TOO_LONG), "'%s' %d %d", s, a, r);
        if (r >= 0) { CHECK(m.len == r && !memcmp(m.notes, o, 4u * m.len), "notes '%s'", s); good++; } else lng += r == -2;
    }
    CHECK(good > 100 && lng > 20, "too few melodies: %d %d", good, lng);
}

int main(void)
{
    t_editor(1000000); t_keys(2000); t_config(200000); t_flags(1000000); t_melody(300000); t_scpi(2000000);
    printf("logic: PORT = REFERENCE, checks: %lu\n", n_checks);
}
