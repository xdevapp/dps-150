/* Every screen that the checks draw is drawn in Russian too: nothing may run off the display, into another text or stay in English. */
#include "lang.h"
typedef struct { int x, y, w, h; char s[160]; } put_t;
static put_t put_at[200]; static int put_n; static bool put_on;
void text_seen(int x, int y, int w, int h, const char *s, int n)
{
    put_t p = { x, y, w, h, "" };
    if (!put_on || !w || h > 30) return;                             /* the large digits are not a translation */
    memcpy(p.s, s, (size_t)(n < 159 ? n : 159));
    for (const char *q = p.s; *q; ) {                                /* a letter that the font lacks would be shown as "?" */
        const uint32_t c = fn_utf8(&q, 0); bool has = false;
        for (int k = 0; k < fn_font_text17.n; k++) has = has || fn_font_text17.cp[k] == c;
        for (int k = 0; fn_font_text17.extra && k < fn_font_text17.extra->n; k++) has = has || fn_font_text17.extra->cp[k] == c;
        CHECK(has, "no letter %04x in the font: %s", (unsigned)c, p.s);
    }
    for (int k = 0; k < put_n; k++) if (put_at[k].x == x && put_at[k].y == y && !strcmp(put_at[k].s, p.s)) return;
    CHECK(put_n < 200, "too many texts"); put_at[put_n++] = p;
}
static bool in_english(const char *s)                                /* three Latin letters in a row that are not a name */
{
    static const char *const name[] = { "OVP", "OCP", "OPP", "OTP", "LVP", "RUN", "USB", "Li-ion", "LiFePO", "NiMH", "DPS", "Home", "English", "mAh", "mWh" };
    for (int run = 0; *s; s++) {
        bool known = false;
        if (!run) for (unsigned k = 0; k < sizeof name / sizeof *name; k++) if (!strncmp(s, name[k], strlen(name[k]))) { s += strlen(name[k]) - 1; known = true; break; }
        if (known) continue;
        run = (*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z') ? run + 1 : 0;
        if (run >= 3) return true;
    }
    return false;
}
/* draw: renders the screen as it is now; covered: a box or a notice lies over other texts */
static int lang_bad;
static void lang_look(const char *name, const app_t *a)
{
    const bool covered = a->screen == SCR_ASK || a->toast;
    for (int k = 0; k < put_n; k++) {
        const put_t *p = &put_at[k];
        if (p->x < 0 || p->x + p->w > 320) { printf("%s: \"%s\" is off the display: %d..%d\n", name, p->s, p->x, p->x + p->w); lang_bad++; }
        if (in_english(p->s) && !(a->note && !strcmp(p->s, a->note_text)) && !(a->screen == SCR_LIST && a->page == PAGE_ABOUT)) { printf("%s: \"%s\" is in English\n", name, p->s); lang_bad++; }
        for (int j = 0; j < k && !covered; j++) {
            const put_t *q = &put_at[j];
            if ((strlen(p->s) > 3 || strlen(q->s) > 3) && p->x < q->x + q->w + 3 && q->x < p->x + p->w + 3 && p->y < q->y + q->h && q->y < p->y + p->h) { printf("%s: \"%s\" runs into \"%s\"\n", name, p->s, q->s); lang_bad++; }
        }
    }
    if (a->screen != SCR_CHECK && !a->note && !a->locked) {
        fn_hint h[5]; app_hints(a, h);
        for (int k = 0; k < 5; k++) for (int j = 0; j < 2; j++) { const char *s = T(j ? h[k].hold : h[k].label); if (s && fn_text_width(&fn_font_text17, s) > 60) { printf("%s: key \"%s\" is %d wide\n", name, s, fn_text_width(&fn_font_text17, s)); lang_bad++; } }
    }
}
#define IN_RUSSIAN(dev, a, name, draw) do { char ru_[80]; snprintf(ru_, sizeof ru_, "ru_%s", name); uint8_t was_ = (dev)->out_set.lang; \
    (dev)->out_set.lang = LANG_RU; put_n = 0; put_on = true; draw(ru_); put_on = false; lang_look(ru_, a); (dev)->out_set.lang = was_; draw(name); } while (0)
