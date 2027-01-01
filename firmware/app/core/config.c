/* Port of opendps150 v0.2.1 (MIT OR Apache-2.0) to C, with additions: see THIRD_PARTY.md. */
#include "config.h"
#include <string.h>

/* Calibration, the per-input-level parts and the limits are stored in the record with the same layout as the structures. */
#define CAL_LEN 160u                    /* without i_ua and i_ma (DPS-150P): those come from the factory page */
_Static_assert(CAL_LEN == (HAS_RANGES ? offsetof(calibration_t, i_set_single) + sizeof(linear_t) : sizeof(calibration_t)) && sizeof(volt_cal_t) == 48 && sizeof(limits_t) == 20 && sizeof(setpoints_t) == 8, "record layout");

#define LEN_V1 (160u + 16u)
#define LEN_V2 (LEN_V1 + N_PRESETS * 8u)
#define LEN_V3 (LEN_V2 + VIN_LEVEL_COUNT * 52u)
#define LEN_V4 (LEN_V3 + 4u + 20u + 4u)
#define LEN_V5 (LEN_V4 + 4u)
_Static_assert(8 + LEN_V5 + 4 == CONFIG_RECORD_LEN && CONFIG_RECORD_LEN <= JOURNAL_OFFSET, "record length");
static const uint16_t payload_len[CONFIG_VERSION] = { LEN_V1, LEN_V2, LEN_V3, LEN_V4, LEN_V5 };

uint32_t crc32(const uint8_t *data, size_t len)
{
    uint32_t c = ~0u;
    while (len--) {
        c ^= *data++;
        for (int i = 0; i < 8; i++) c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}

static void put(uint8_t **p, const void *src, size_t n) { memcpy(*p, src, n); *p += n; }
static void put32(uint8_t **p, uint32_t v) { put(p, &v, 4); }
static void get(const uint8_t **p, void *dst, size_t n) { memcpy(dst, *p, n); *p += n; }
static uint32_t get32(const uint8_t **p) { uint32_t v; get(p, &v, 4); return v; }
static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

/* Bit test: the exponent is not all ones. */
static bool finite_all(const void *src, int n, bool non_negative)
{
    for (int i = 0; i < n; i++) {
        uint32_t u;
        float f;
        memcpy(&u, (const uint8_t *)src + 4 * i, 4);
        memcpy(&f, &u, 4);
        if ((u & 0x7F800000u) == 0x7F800000u || (non_negative && f < 0.0f)) return false;
    }
    return true;
}

void config_store(const config_t *c, uint8_t out[CONFIG_RECORD_LEN])
{
    static const setpoints_t no_presets[N_PRESETS];
    static const volt_cal_t no_cal;
    static const limits_t no_limits;
    uint8_t *p = out;
    put(&p, "DPSC", 4);
    put32(&p, CONFIG_VERSION | LEN_V5 << 16);
    put(&p, &c->cal, CAL_LEN);
    put(&p, &c->setpoint, sizeof c->setpoint);
    put32(&p, c->pd_volts);
    put32(&p, c->flags);
    put(&p, c->has_presets ? c->presets : no_presets, sizeof no_presets);
    for (int i = 0; i < VIN_LEVEL_COUNT; i++) {
        put32(&p, c->has_vin_cal[i]);
        put(&p, c->has_vin_cal[i] ? &c->vin_cal[i] : &no_cal, sizeof no_cal);
    }
    put32(&p, c->has_limits);
    put(&p, c->has_limits ? &c->limits : &no_limits, sizeof no_limits);
    put32(&p, c->brightness);
    put32(&p, c->auto_off_min);
    put32(&p, crc32(out, (size_t)(p - out)));
}

config_result_t config_load(const uint8_t *b, size_t len, config_t *c)
{
    if (len < 8 || memcmp(b, "DPSC", 4)) return CONFIG_NO_RECORD;
    uint16_t ver = get16(b + 4);
    if (ver < 1 || ver > CONFIG_VERSION || get16(b + 6) != payload_len[ver - 1]) return CONFIG_BAD_VERSION;
    size_t end = 8u + payload_len[ver - 1];
    if (len < end + 4) return CONFIG_NO_RECORD;
    const uint8_t *p = b + end;
    if (get32(&p) != crc32(b, end)) return CONFIG_BAD_CRC;

    memset(c, 0, sizeof *c);
    c->auto_off_min = AUTO_OFF_DEFAULT_MIN;
    p = b + 8;
    get(&p, &c->cal, CAL_LEN);
    get(&p, &c->setpoint, sizeof c->setpoint);
    c->pd_volts = get32(&p);
    c->flags = get32(&p);
    if (ver >= 2) {
        c->has_presets = true;
        get(&p, c->presets, sizeof c->presets);
        for (int i = 0; i < N_PRESETS; i++) c->presets[i] = setpoints_clamped(c->presets[i]);
    }
    if (ver >= 3) {
        for (int i = 0; i < VIN_LEVEL_COUNT; i++) {
            bool present = get32(&p) != 0;
            get(&p, &c->vin_cal[i], sizeof c->vin_cal[i]);
            c->has_vin_cal[i] = present && finite_all(&c->vin_cal[i], 12, false);
        }
    }
    if (ver >= 4) {
        bool present = get32(&p) != 0;
        get(&p, &c->limits, sizeof c->limits);
        c->has_limits = present && finite_all(&c->limits, 5, true);
        uint32_t br = get32(&p);
        c->brightness = (uint8_t)(br > 14 ? 14 : br);
    }
    if (ver >= 5) {
        uint32_t m = get32(&p);
        c->auto_off_min = (uint16_t)(m > 0xFFFF ? 0xFFFF : m);
    }
    return CONFIG_OK;
}

output_policy_t policy_from_flags(uint32_t f) { return (output_policy_t){ !(f & 1), !(f & 2), !(f & 4) }; }

uint32_t policy_to_flags(output_policy_t p, uint32_t f)
{
    return (f & ~7u) | (p.key_on ? 0 : 1u) | (p.usb_on ? 0 : 2u) | (p.usb_off ? 0 : 4u);
}

const uint8_t volume_steps[VOLUME_STEP_COUNT] = { 0, 2, 5, 10, 15, 20, 30, 50, 70, 100 };

int volume_index(uint8_t v)
{
    int best = 0, dist = 1000;
    for (int k = 0; k < VOLUME_STEP_COUNT; k++) {
        int d = volume_steps[k] - v;
        if (d < 0) d = -d;
        if (d < dist) { dist = d; best = k; }
    }
    return best;
}

/* Bit 3: volume (bits 12..18) and click (20..26) are stored; bit 27: alarm (tone 4..7, volume 28..31). */
#define SOUND_STORED (1u << 3)
#define ALARM_STORED (1u << 27)

static uint8_t pct(uint32_t v) { return (uint8_t)(v > 100 ? 100 : v); }

sound_t sound_from_flags(uint32_t f)
{
    sound_t s = { 20, 5, 30, 0 };
    if (f & SOUND_STORED) {
        s.volume = pct(f >> 12 & 0x7F);
        s.click = pct(f >> 20 & 0x7F);
    }
    if (f & ALARM_STORED) {
        uint32_t k = f >> 28;
        s.alarm = volume_steps[k < VOLUME_STEP_COUNT ? k : VOLUME_STEP_COUNT - 1];
        s.alarm_tone = f >> 4 & 0xF;
    }
    return s;
}

uint32_t sound_to_flags(sound_t s, uint32_t f)
{
    f &= ~(0x7Fu << 12 | 0x7Fu << 20 | 0xFu << 4 | 0xFu << 28);
    return f | SOUND_STORED | ALARM_STORED | (uint32_t)pct(s.volume) << 12 | (uint32_t)pct(s.click) << 20
         | (s.alarm_tone & 0xFu) << 4 | (uint32_t)volume_index(s.alarm) << 28;
}

_Static_assert(sizeof(extra_t) == 28 && CONFIG_RECORD_LEN <= EXTRA_OFFSET && EXTRA_OFFSET + EXTRA_LEN <= JOURNAL_OFFSET, "extra block");
void extra_store(const extra_t *e, uint8_t out[EXTRA_LEN])
{
    uint8_t *p = out;
    put(&p, "DPSR", 4); put(&p, e, sizeof *e); put32(&p, crc32(out, EXTRA_LEN - 4u));
}
bool low_range_ok(const linear_t *l, bool ma)
{
    const float k = ma ? l->k * 0.01f : l->k, max = ma ? ZERO_MAX_MA : ZERO_MAX_UA;
    return k >= 1.0e-4f && k <= 4.0e-4f && l->d >= -max && l->d <= max;
}
bool extra_load(const uint8_t *b, extra_t *e)
{
    const uint8_t *p = b + EXTRA_LEN - 4u;
    if (memcmp(b, "DPSR", 4) || get32(&p) != crc32(b, EXTRA_LEN - 4u)) return false;
    memcpy(e, b + 4, sizeof *e);
    if (!low_range_ok(&e->i_ua, false)) e->i_ua = (linear_t){ 0 };
    if (!low_range_ok(&e->i_ma, true)) e->i_ma = (linear_t){ 0 };
    if (!(e->zero_ua >= -ZERO_MAX_UA && e->zero_ua <= ZERO_MAX_UA)) e->zero_ua = 0.0f;
    if (!(e->zero_ma >= -ZERO_MAX_MA && e->zero_ma <= ZERO_MAX_MA)) e->zero_ma = 0.0f;
    return true;
}

_Static_assert(sizeof(charge_set_t) + 8 == CHARGE_SET_LEN && sizeof(out_set_t) + 8 == OUT_SET_LEN && sizeof(cell_lim_t) * N_PRESETS + 8 == CELL_LIM_LEN
               && sizeof(prog_set_t) + 8 == PROG_SET_LEN && PROG_SET_OFFSET + PROG_SET_LEN <= JOURNAL_OFFSET, "small blocks");
/* tag, data, CRC-32; len: of the whole block */
static void small_store(const char *tag, const void *s, uint8_t *out, uint32_t len)
{
    uint8_t *p = out;
    put(&p, tag, 4); put(&p, s, len - 8u); put32(&p, crc32(out, len - 4u));
}
static bool small_load(const char *tag, const uint8_t *b, void *s, uint32_t len)
{
    const uint8_t *p = b + len - 4u;
    if (memcmp(b, tag, 4) || get32(&p) != crc32(b, len - 4u)) return false;
    memcpy(s, b + 4, len - 8u);
    return true;
}
void charge_set_store(const charge_set_t *s, uint8_t out[CHARGE_SET_LEN]) { small_store("DPSB", s, out, CHARGE_SET_LEN); }
bool charge_set_load(const uint8_t *b, charge_set_t *s) { return small_load("DPSB", b, s, CHARGE_SET_LEN); }
void out_set_store(const out_set_t *s, uint8_t out[OUT_SET_LEN]) { small_store("DPSO", s, out, OUT_SET_LEN); }
bool out_set_load(const uint8_t *b, out_set_t *s) { return small_load("DPSO", b, s, OUT_SET_LEN); }
void cell_lim_store(const cell_lim_t s[N_PRESETS], uint8_t out[CELL_LIM_LEN]) { small_store("DPSL", s, out, CELL_LIM_LEN); }
bool cell_lim_load(const uint8_t *b, cell_lim_t s[N_PRESETS])
{
    if (!small_load("DPSL", b, s, CELL_LIM_LEN)) return false;
    for (int k = 0; k < N_PRESETS; k++) { if (s[k].ovp > V_MAX_MV / 10u) s[k].ovp = 0; if (s[k].ocp > I_MAX_MA) s[k].ocp = 0; }
    return true;
}
void prog_set_store(const prog_set_t *s, uint8_t out[PROG_SET_LEN]) { small_store("DPSP", s, out, PROG_SET_LEN); }
bool prog_set_load(const uint8_t *b, prog_set_t *s) { return small_load("DPSP", b, s, PROG_SET_LEN) && prog_set_ok(s); }
bool prog_set_ok(const prog_set_t *s)
{
    bool ok = s->cycles <= 1 && s->repeat <= PROG_TIMES_MAX && s->count <= PROG_TIMES_MAX && s->on_ds <= PROG_DS_MAX && s->off_ds <= PROG_DS_MAX;
    for (int k = 0; k < PROG_STEPS; k++) ok = ok && s->step[k].cv <= V_MAX_MV / 10u && s->step[k].ds <= PROG_DS_MAX;
    return ok;
}

#define JOURNAL_TAG 0x5053u

void journal_entry(setpoints_t s, uint8_t out[JOURNAL_ENTRY])
{
    uint16_t e[4] = { (uint16_t)(s.v_mv > 0xFFFF ? 0xFFFF : s.v_mv), (uint16_t)(s.i_ma > 0xFFFF ? 0xFFFF : s.i_ma), JOURNAL_TAG, 0 };
    e[3] = (uint16_t)~(e[0] ^ e[1] ^ e[2]);
    memcpy(out, e, JOURNAL_ENTRY);
}

bool journal_scan(const uint8_t *area, size_t len, setpoints_t *last, uint32_t *free_off)
{
    bool found = false;
    *free_off = 0;
    for (size_t o = 0; o + JOURNAL_ENTRY <= len; o += JOURNAL_ENTRY) {
        uint16_t e[4];
        memcpy(e, area + o, sizeof e);
        if ((e[0] & e[1] & e[2] & e[3]) == 0xFFFF) {
            *free_off = JOURNAL_OFFSET + (uint32_t)o;
            break;
        }
        if (e[2] == JOURNAL_TAG && e[3] == (uint16_t)~(e[0] ^ e[1] ^ e[2])) {   /* skip entries that were not fully written */
            *last = (setpoints_t){ e[0], e[1] };
            found = true;
        }
    }
    return found;
}
