/* Port of opendps150 v0.2.1 (MIT OR Apache-2.0) to C, with additions: see THIRD_PARTY.md. */
#include "melody.h"

uint16_t note_hz(uint8_t semitone, uint8_t octave)
{
    /* fourth octave, 1/100 Hz */
    static const uint32_t oct4[12] = { 26163, 27718, 29366, 31113, 32963, 34923, 36999, 39200, 41530, 44000, 46616, 49388 };
    uint32_t c = oct4[semitone % 12];
    c = octave >= 4 ? c << (octave - 4) : c >> (4 - octave);
    return (uint16_t)((c + 50) / 100);
}

static bool num(str_t s, uint32_t *v)
{
    if (s.n == 0 || s.n > 5) return false;
    *v = 0;
    for (size_t i = 0; i < s.n; i++) {
        if (!is_digit(s.p[i])) return false;
        *v = *v * 10 + (uint32_t)(s.p[i] - '0');
    }
    return true;
}

static bool valid_dur(uint32_t d) { return d && d <= 32 && !(d & (d - 1)); }

/* Cuts off the part after the last ':'; without ':' takes everything. */
static str_t cut_last(str_t *s)
{
    size_t i = s->n;
    while (i && s->p[i - 1] != ':') i--;
    str_t tail = { s->p + i, s->n - i };
    s->n = i ? i - 1 : 0;
    return tail;
}

melody_result_t melody_parse(str_t s, melody_t *m)
{
    static const int8_t semi[8] = { 9, 11, 0, 2, 4, 5, 7, 11 };         /* a..h */
    uint32_t d = 4, o = 5, b = 120;
    str_t part;
    m->len = 0;
    s = str_trim(s);
    while (s.n && s.p[0] == '"') { s.p++; s.n--; }
    while (s.n && s.p[s.n - 1] == '"') s.n--;
    s = str_trim(s);
    str_t notes = cut_last(&s), defaults = cut_last(&s);

    while (str_split(&defaults, ',', &part)) {
        str_t key;
        uint32_t v;
        part = str_trim(part);
        if (!part.n) continue;
        str_split(&part, '=', &key);
        if (!part.p || !num(str_trim(part), &v)) return MELODY_SYNTAX;
        key = str_trim(key);
        if (str_ieq(key, "d", 1)) d = v;
        else if (str_ieq(key, "o", 1)) o = v;
        else if (str_ieq(key, "b", 1)) b = v;
        else return MELODY_SYNTAX;
    }
    if (!valid_dur(d) || o < 3 || o > 8 || b < 10 || b > 900) return MELODY_SYNTAX;

    while (str_split(&notes, ',', &part)) {
        uint32_t dur = d, oct = o;
        bool sharp = false, dotted = false;
        size_t i = 0;
        part = str_trim(part);
        if (!part.n) continue;
        while (i < part.n && is_digit(part.p[i])) i++;
        if (i && !num((str_t){ part.p, i }, &dur)) return MELODY_SYNTAX;
        if (!valid_dur(dur) || i == part.n) return MELODY_SYNTAX;
        char c = to_lower(part.p[i++]);
        if (c != 'p' && (c < 'a' || c > 'h')) return MELODY_SYNTAX;
        for (; i < part.n; i++) {
            char x = part.p[i];
            if (x == '#') sharp = true;
            else if (x == '.') dotted = true;
            else if (x >= '3' && x <= '8') oct = (uint32_t)(x - '0');
            else return MELODY_SYNTAX;
        }
        uint32_t ms = 240000 / b / dur, hz = 0;
        if (dotted) ms += ms / 2;
        if (c != 'p') {
            uint32_t st = (uint32_t)semi[c - 'a'] + sharp;
            if (st == 12) { st = 0; oct++; }                            /* b# = c of the next octave */
            if (oct > 8) return MELODY_SYNTAX;
            hz = note_hz((uint8_t)st, (uint8_t)oct);
        }
        if (m->len == MELODY_MAX_NOTES) return MELODY_TOO_LONG;
        m->notes[m->len++] = (note_t){ (uint16_t)hz, (uint16_t)(ms > 0xFFFF ? 0xFFFF : ms) };
    }
    return m->len ? MELODY_OK : MELODY_SYNTAX;
}
