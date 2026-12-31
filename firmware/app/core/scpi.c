/* Port of opendps150 v0.2.1 (MIT OR Apache-2.0) to C, with additions: see THIRD_PARTY.md. */
#include "scpi.h"
#include "limits.h"
#include "model.h"
#include "setpoint.h"
#include <string.h>

typedef enum { A_NONE, A_NUM, A_BOOL, A_LIMIT, A_CAL, A_BEEP, A_VOLUME, A_PLAY, A_ADDR, A_PD, A_RAMP, A_SEQ, A_RANGE, A_PAIR, A_WATCHDOG, A_AUTO } arg_t;

/* Pattern: capital letters are the short form, [] marks an optional node. set/get: the command without '?' and with '?'. */
static const struct { const char *pat; uint8_t set, get, arg, index; } table[] = {
    { "[SOURce]:VOLTage:[LEVel]", CMD_SET_VOLT, CMD_GET_VOLT, A_NUM, 0 },
    { "[SOURce]:CURRent:[LEVel]", CMD_SET_CURR, CMD_GET_CURR, A_NUM, 0 },
    { "OUTPut:MODE", CMD_NONE, CMD_GET_MODE, A_NONE, 0 },
    { "OUTPut:[STATe]", CMD_SET_OUTPUT, CMD_GET_OUTPUT, A_BOOL, 0 },
    { "OUTPut:PERMission:KEY", CMD_SET_PERM, CMD_GET_PERM, A_BOOL, PERM_KEY_ON },
    { "OUTPut:PERMission:USB:ON", CMD_SET_PERM, CMD_GET_PERM, A_BOOL, PERM_USB_ON },
    { "OUTPut:PERMission:USB:OFF", CMD_SET_PERM, CMD_GET_PERM, A_BOOL, PERM_USB_OFF },
    { "OUTPut:REASon", CMD_NONE, CMD_GET_REASON, A_NONE, 0 },                    /* why the output is off */
    { "OUTPut:WATChdog", CMD_SET_WATCHDOG, CMD_GET_WATCHDOG, A_WATCHDOG, 0 },   /* s without any command; 0 = off */
    { "OUTPut:AUTO:TIME", CMD_SET_AUTO, CMD_GET_AUTO, A_AUTO, LIMIT_TIME },
    { "OUTPut:AUTO:CHARge", CMD_SET_AUTO, CMD_GET_AUTO, A_AUTO, LIMIT_CHARGE },
    { "OUTPut:AUTO:CURRent", CMD_SET_AUTO, CMD_GET_AUTO, A_AUTO, LIMIT_CURRENT },
    { "PROTection:OVP", CMD_SET_LIMIT, CMD_GET_LIMIT, A_LIMIT, LIM_OVP },
    { "PROTection:OCP", CMD_SET_LIMIT, CMD_GET_LIMIT, A_LIMIT, LIM_OCP },
    { "PROTection:OPP", CMD_SET_LIMIT, CMD_GET_LIMIT, A_LIMIT, LIM_OPP },
    { "PROTection:OTP", CMD_SET_LIMIT, CMD_GET_LIMIT, A_LIMIT, LIM_OTP },
    { "PROTection:LVP", CMD_SET_LIMIT, CMD_GET_LIMIT, A_LIMIT, LIM_LVP },
    { "MEASure:VOLTage:INPut", CMD_NONE, CMD_MEAS_VIN, A_NONE, 0 },
    { "MEASure:[SCALar]:VOLTage:[DC]", CMD_NONE, CMD_MEAS_VOLT, A_NONE, 0 },
    { "MEASure:[SCALar]:CURRent:[DC]", CMD_NONE, CMD_MEAS_CURR, A_NONE, 0 },
    { "MEASure:[SCALar]:POWer:[DC]", CMD_NONE, CMD_MEAS_POWER, A_NONE, 0 },
    { "MEASure:TEMPerature", CMD_NONE, CMD_MEAS_TEMP, A_NONE, 0 },
    { "MEASure:ALL", CMD_NONE, CMD_MEAS_ALL, A_NONE, 0 },
    { "MEASure:STREam", CMD_SET_STREAM, CMD_GET_STREAM, A_BOOL, 0 },
    { "MEASure:STATistics", CMD_NONE, CMD_GET_STATS, A_NONE, 0 },               /* min, average, max A; mAh; mWh; s */
    { "MEASure:STATistics:RESet", CMD_RESET_STATS, CMD_NONE, A_NONE, 0 },
    { "CALibration:VSET", CMD_SET_CAL, CMD_GET_CAL, A_CAL, CAL_VSET },
    { "CALibration:VMEAS", CMD_SET_CAL, CMD_GET_CAL, A_CAL, CAL_VMEAS },
    { "CALibration:ISET", CMD_SET_CAL, CMD_GET_CAL, A_CAL, CAL_ISET },
    { "CALibration:IMEAS", CMD_SET_CAL, CMD_GET_CAL, A_CAL, CAL_IMEAS },
#if HAS_RANGES
    { "SENSe:CURRent:RANGe", CMD_SET_RANGE, CMD_GET_RANGE, A_RANGE, 0 },        /* AUTO | A */
    { "MEASure:[SCALar]:CURRent:RANGe", CMD_NONE, CMD_MEAS_RANGE, A_NONE, 0 },  /* UA, MA, A */
    { "CALibration:IUA", CMD_SET_CAL_LOW, CMD_GET_CAL_LOW, A_PAIR, 0 },         /* k,d in µA/V and µA */
    { "CALibration:IMA", CMD_SET_CAL_LOW, CMD_GET_CAL_LOW, A_PAIR, 1 },         /* k,d in mA/V and mA */
#endif
    { "CALibration:SAVE", CMD_CAL_SAVE, CMD_NONE, A_NONE, 0 },
    { "CALibration:RESet", CMD_CAL_RESET, CMD_NONE, A_NONE, 0 },
    { "CALibration:SOURce", CMD_NONE, CMD_GET_CAL_SOURCE, A_NONE, 0 },
    { "CALibration:VIN", CMD_NONE, CMD_GET_CAL_VIN, A_NONE, 0 },
    { "CALibration:VIN:STORed", CMD_NONE, CMD_GET_CAL_VIN_STORED, A_NONE, 0 },
    { "CALibration:VIN:CLEar", CMD_CLEAR_CAL_VIN, CMD_NONE, A_NONE, 0 },
    { "SYSTem:BEEPer", CMD_BEEP, CMD_NONE, A_BEEP, 0 },
    { "SYSTem:BEEPer:VOLume", CMD_SET_BEEP_VOL, CMD_GET_BEEP_VOL, A_VOLUME, 0 },
    { "SYSTem:BEEPer:PLAY", CMD_PLAY, CMD_NONE, A_PLAY, 0 },
    { "SYSTem:BOOTloader", CMD_BOOTLOADER, CMD_NONE, A_NONE, 0 },
    { "SYSTem:SCReen", CMD_NONE, CMD_SCREEN, A_NONE, 0 },                       /* SCR,... lines after the reply: ui/shot.h */
    { "SYSTem:SAVE", CMD_SAVE, CMD_NONE, A_NONE, 0 },
    { "SYSTem:ERRor:[NEXT]", CMD_NONE, CMD_GET_ERROR, A_NONE, 0 },
    { "SYSTem:PD", CMD_SET_PD, CMD_GET_PD, A_PD, 0 },
    { "SYSTem:DEBug:READ", CMD_NONE, CMD_READ_FLASH, A_ADDR, 0 },
    { "SYSTem:DEBug:DITHer", CMD_SET_DITHER, CMD_NONE, A_BOOL, 0 },
    { "SYSTem:DEBug:RAMP", CMD_SET_RAMP, CMD_NONE, A_RAMP, 0 },
    { "SYSTem:DEBug:SEQuence", CMD_SET_SEQ, CMD_NONE, A_SEQ, 0 },
};

#define TRY(x) do { scpi_error_t e_ = (x); if (e_ != SCPI_OK) return e_; } while (0)

static bool keyword(str_t t, const char *spec, size_t n)
{
    size_t s = 0;
    while (s < n && !(spec[s] >= 'a' && spec[s] <= 'z')) s++;
    return str_ieq(t, spec, s) || str_ieq(t, spec, n);
}

static bool path(const str_t *node, int count, const char *pat)
{
    if (!*pat) return count == 0;
    bool opt = *pat == '[';
    pat += opt;
    size_t n = 0;
    while (pat[n] && pat[n] != ':' && pat[n] != ']') n++;
    const char *next = pat + n + (pat[n] == ']');
    next += *next == ':';
    if (count && keyword(node[0], pat, n) && path(node + 1, count - 1, next)) return true;
    return opt && path(node, count, next);
}

static scpi_error_t number(str_t s, float *v)
{
    float scale = 1.0f;
    s = str_trim(s);
    if (s.n && (s.p[s.n - 1] == 'V' || s.p[s.n - 1] == 'A')) {
        s.n--;
        if (s.n && s.p[s.n - 1] == 'm') { s.n--; scale = 0.001f; }
    }
    if (!str_float(str_trim(s), v)) return SCPI_DATA_TYPE;
    *v *= scale;
    return SCPI_OK;
}

static scpi_error_t ranged(str_t s, float lo, float hi, float *v)
{
    TRY(number(s, v));
    return *v >= lo && *v <= hi ? SCPI_OK : SCPI_OUT_OF_RANGE;
}

static scpi_error_t boolean(str_t s, uint32_t *v)
{
    s = str_trim(s);
    if (str_ieq(s, "ON", 2) || str_ieq(s, "1", 1)) *v = 1;
    else if (str_ieq(s, "OFF", 3) || str_ieq(s, "0", 1)) *v = 0;
    else return SCPI_DATA_TYPE;
    return SCPI_OK;
}

static scpi_error_t address(str_t s, uint32_t *v)
{
    uint32_t base = 10;
    uint64_t x = 0;
    s = str_trim(s);
    if (s.n >= 2 && s.p[0] == '0' && to_lower(s.p[1]) == 'x') { base = 16; s.p += 2; s.n -= 2; }
    if (s.n && s.p[0] == '+') { s.p++; s.n--; }
    if (!s.n) return SCPI_DATA_TYPE;
    for (size_t i = 0; i < s.n; i++) {
        char c = to_lower(s.p[i]);
        uint32_t d = is_digit(c) ? (uint32_t)(c - '0') : c >= 'a' && c <= 'f' ? (uint32_t)(c - 'a' + 10) : 99;
        if (d >= base) return SCPI_DATA_TYPE;
        x = x * base + d;
        if (x > 0xFFFFFFFFu) return SCPI_DATA_TYPE;
    }
    if (x < 0x08000000u || x > 0x08040000u - READ_FLASH_LEN) return SCPI_OUT_OF_RANGE;
    *v = (uint32_t)x;
    return SCPI_OK;
}

/* Exactly n comma-separated numbers. */
static scpi_error_t next_number(str_t *rest, float *v)
{
    str_t p;
    return str_split(rest, ',', &p) ? number(p, v) : SCPI_MISSING_PARAM;
}

static scpi_error_t argument(arg_t kind, bool query, str_t a, scpi_cmd_t *c)
{
    float v;
    switch (kind) {
    case A_NUM: return number(a, &c->a);
    case A_BOOL: return boolean(a, &c->u);
    case A_LIMIT: {
        static const uint16_t div[4] = { 1, 10, 100, 1000 };
        const num_format_t *f = &limit_format[c->index];
        return ranged(a, 0.0f, (float)f->max / (float)div[f->frac_digits], &c->a);
    }
    case A_CAL:
        TRY(next_number(&a, &v));
        if (!(v >= 0.0f && v <= 2.0f) || v != (float)(uint8_t)v) return SCPI_OUT_OF_RANGE;
        c->u = (uint32_t)v;
        if (!query) {
            TRY(next_number(&a, &c->a));
            TRY(next_number(&a, &c->b));
        }
        return a.p ? SCPI_PARAM_NOT_ALLOWED : SCPI_OK;
    case A_BEEP: {
        float ms = 100.0f;
        TRY(next_number(&a, &v));
        if (a.p) TRY(next_number(&a, &ms));
        if (a.p) return SCPI_PARAM_NOT_ALLOWED;
        if (!(v == 0.0f || (v >= 50.0f && v <= 20000.0f)) || !(ms >= 1.0f && ms <= 10000.0f)) return SCPI_OUT_OF_RANGE;
        c->u = (uint32_t)v;
        c->u2 = (uint32_t)ms;
        return SCPI_OK;
    }
    case A_VOLUME: TRY(ranged(a, 0.0f, 100.0f, &v)); c->u = (uint32_t)v; return SCPI_OK;
    case A_PLAY: {
        melody_result_t r = melody_parse(a, &c->melody);
        return r == MELODY_OK ? SCPI_OK : r == MELODY_TOO_LONG ? SCPI_OUT_OF_RANGE : SCPI_DATA_TYPE;
    }
    case A_ADDR: return address(a, &c->u);
    case A_PD:
        TRY(number(a, &v));
        if (!PD_IS_LEVEL(v)) return SCPI_OUT_OF_RANGE;
        c->u = (uint32_t)v;
        return SCPI_OK;
    case A_RAMP: return ranged(a, 0.0f, 100000.0f, &c->a);
    case A_SEQ: TRY(ranged(a, 0.0f, 3.0f, &v)); c->u = (uint32_t)v; return SCPI_OK;
    case A_RANGE:
        if (str_ieq(a, "AUTO", 4)) c->u = 0; else if (str_ieq(a, "A", 1)) c->u = 1; else return SCPI_DATA_TYPE;
        return SCPI_OK;
    case A_WATCHDOG: TRY(ranged(a, 0.0f, 3600.0f, &v)); if (v != (float)(uint32_t)v) return SCPI_OUT_OF_RANGE; c->u = (uint32_t)v; return SCPI_OK;
    case A_AUTO: {
        static const float max[3] = { 604800.0f, 1.0e6f, 5.1f };
        return ranged(a, 0.0f, max[c->index], &c->a);
    }
    case A_PAIR:
        TRY(next_number(&a, &c->a));
        TRY(next_number(&a, &c->b));
        return a.p ? SCPI_PARAM_NOT_ALLOWED : SCPI_OK;
    default: return SCPI_PARAM_NOT_ALLOWED;
    }
}

static scpi_error_t preset(const str_t *node, int count, bool query, bool has_arg, str_t a, scpi_cmd_t *c)
{
    const float v_max = (float)V_MAX_MV / 1000.0f, i_max = (float)I_MAX_MA / 1000.0f;
    str_t p;
    if (path(node, count, "LOAD") && !query) {
        c->id = CMD_LOAD_PRESET;
        return has_arg ? SCPI_PARAM_NOT_ALLOWED : SCPI_OK;
    }
    if (count == 0) c->u = PRESET_HAS_V | PRESET_HAS_I;
    else if (path(node, count, "VOLTage")) c->u = PRESET_HAS_V;
    else if (path(node, count, "CURRent")) c->u = PRESET_HAS_I;
    else return SCPI_UNDEFINED_HEADER;
    c->id = query ? CMD_GET_PRESET : CMD_SET_PRESET;
    if (query) return has_arg ? SCPI_PARAM_NOT_ALLOWED : SCPI_OK;
    if (!has_arg) return SCPI_MISSING_PARAM;
    if (c->u == PRESET_HAS_V) return ranged(a, 0.0f, v_max, &c->a);
    if (c->u == PRESET_HAS_I) return ranged(a, 0.0f, i_max, &c->b);
    str_split(&a, ',', &p);
    TRY(ranged(p, 0.0f, v_max, &c->a));
    if (!str_split(&a, ',', &p)) return SCPI_MISSING_PARAM;
    TRY(ranged(p, 0.0f, i_max, &c->b));
    return a.p ? SCPI_PARAM_NOT_ALLOWED : SCPI_OK;
}

/* `PRESet3` -> 3; -1 if it is not a preset. */
static int preset_number(str_t t)
{
    size_t i = 0;
    int n = 0;
    while (i < t.n && !is_digit(t.p[i])) i++;
    if (i == t.n || t.n - i > 3 || !keyword((str_t){ t.p, i }, "PRESet", 6)) return -1;
    for (; i < t.n; i++) {
        if (!is_digit(t.p[i])) return -1;
        n = n * 10 + t.p[i] - '0';
    }
    return n;
}

bool scpi_next(str_t *line, str_t *cmd)
{
    while (str_split(line, ';', cmd)) {
        *cmd = str_trim(*cmd);
        if (cmd->n) return true;
    }
    return false;
}

scpi_error_t scpi_parse(str_t s, scpi_cmd_t *c)
{
    str_t node[4], h, a;
    int count = 0;
    memset(c, 0, offsetof(scpi_cmd_t, melody));
    c->melody.len = 0;
    c->id = CMD_NONE;

    s = str_trim(s);
    size_t i = 0;
    while (i < s.n && s.p[i] != ' ' && s.p[i] != '\t' && s.p[i] != '\n' && s.p[i] != '\f' && s.p[i] != '\r') i++;
    h = (str_t){ s.p, i };
    a = str_trim((str_t){ s.p + i, s.n - i });
    bool has_arg = a.n > 0, query = h.n && h.p[h.n - 1] == '?';
    if (query) h.n--;

    if (h.n && h.p[0] == '*') {
        if (has_arg) return SCPI_PARAM_NOT_ALLOWED;
        if (query && str_ieq(h, "*IDN", 4)) c->id = CMD_IDN;
        else if (!query && str_ieq(h, "*RST", 4)) c->id = CMD_RESET;
        else return SCPI_UNDEFINED_HEADER;
        return SCPI_OK;
    }
    while (h.n && h.p[0] == ':') { h.p++; h.n--; }
    for (str_t part; str_split(&h, ':', &part); node[count++] = part)
        if (count == 4) return SCPI_UNDEFINED_HEADER;

    int n = preset_number(node[0]);
    if (n >= 0) {
        if (n < 1 || n > N_PRESETS) return SCPI_SUFFIX_RANGE;
        c->index = (uint8_t)(n - 1);
        return preset(node + 1, count - 1, query, has_arg, a, c);
    }
    for (size_t k = 0; k < sizeof table / sizeof *table; k++) {
        uint8_t id = query ? table[k].get : table[k].set, kind = table[k].arg;
        if (id == CMD_NONE || !path(node, count, table[k].pat)) continue;
        c->id = id;
        c->index = table[k].index;
        if (kind == A_NONE || (query && kind != A_CAL && kind != A_ADDR)) return has_arg ? SCPI_PARAM_NOT_ALLOWED : SCPI_OK;
        return has_arg ? argument(kind, query, a, c) : SCPI_MISSING_PARAM;
    }
    return SCPI_UNDEFINED_HEADER;
}

const char *scpi_message(scpi_error_t e)
{
    switch (e) {
    case SCPI_OK: return "No error";
    case SCPI_DATA_TYPE: return "Data type error";
    case SCPI_PARAM_NOT_ALLOWED: return "Parameter not allowed";
    case SCPI_MISSING_PARAM: return "Missing parameter";
    case SCPI_UNDEFINED_HEADER: return "Undefined header";
    case SCPI_SUFFIX_RANGE: return "Header suffix out of range";
    case SCPI_EXECUTION: return "Execution error";
    case SCPI_PROTECTED: return "Command protected";
    case SCPI_CONFLICT: return "Settings conflict";
    case SCPI_OUT_OF_RANGE: return "Data out of range";
    }
    return "Unknown error";
}
