#include "app.h"
#include "lang.h"
#include "fn_fonts.h"
#include "fn_plot.h"
#include <math.h>
#include <string.h>

#define COUNT(x) ((int)(sizeof(x) / sizeof *(x)))
#define HINT_MS FN_HINT_MS
#define NOTE_MS 2000u

/* ---- settings of the System page: each is a choice of one option */
static const uint16_t off_min[] = { 0, 1, 2, 5, 10, 15, 30, 60 };
static const uint8_t pd_volts[] = { PD_LEVELS };
/* Auto off of the output. The option index is what gets stored: add new options only at the end */
static const uint16_t out_min[] = { 0, 1, 2, 5, 10, 15, 30, 45, 60, 90, 120, 180, 240, 360, 480, 720, 1440 };
#if HAS_RANGES
static const uint16_t out_ma[] = { 0, 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000 };
#else
static const uint16_t out_ma[] = { 0, 5, 10, 20, 50, 100, 200, 500, 1000 };
#endif
const uint16_t battery_mah[BATTERY_COUNT] = { 40, 100, 150, 220, 300, 500, 800, 1000, 1200, 1500, 2000, 2500, 3000, 3500, 5000, 10000, 20000, 50000 };
static const char *const tone_name[] = { "Triple", "Siren", "Chime", "Beeps", "Long" };
static const note_t tone0[] = { { 2637, 140 }, { 0, 60 }, { 2637, 140 }, { 0, 60 }, { 2637, 140 }, { 1976, 400 } },
    tone1[] = { { 1400, 200 }, { 1900, 200 }, { 1400, 200 }, { 1900, 200 }, { 1400, 200 }, { 1900, 300 } },
    tone2[] = { { 2093, 160 }, { 1568, 160 }, { 1319, 160 }, { 1047, 450 } },
    tone3[] = { { 3000, 70 }, { 0, 60 }, { 3000, 70 }, { 0, 60 }, { 3000, 70 }, { 0, 60 }, { 3000, 70 }, { 0, 60 }, { 3000, 70 } },
    tone4[] = { { 2500, 1000 } };
static const struct { const note_t *n; int count; } tones[] = {
    { tone0, COUNT(tone0) }, { tone1, COUNT(tone1) }, { tone2, COUNT(tone2) }, { tone3, COUNT(tone3) }, { tone4, COUNT(tone4) } };
static const note_t click = { 2000, 20 }, sample[2] = { { 1568, 70 }, { 2093, 110 } }, loaded[2] = { { 1568, 50 }, { 2093, 80 } },
    done[4] = { { 1568, 150 }, { 1976, 150 }, { 2349, 150 }, { 3136, 500 } }, refused[2] = { { 880, 150 }, { 587, 300 } };

const note_t *alarm_tone(uint8_t i, int *count) { if (i >= COUNT(tones)) i = 0; *count = tones[i].count; return tones[i].n; }

static const struct { const char *name; uint8_t count; } setting[SET_COUNT] = {
    [SET_CLICK] = { "Key sound", VOLUME_STEP_COUNT }, [SET_SOUND] = { "Melody volume", VOLUME_STEP_COUNT },
    [SET_ALARM] = { "Alarm volume", VOLUME_STEP_COUNT }, [SET_TONE] = { "Alarm sound", COUNT(tones) },
    [SET_SCREEN_OFF] = { "Screen off after", COUNT(off_min) }, [SET_BRIGHT] = { "Brightness", BRIGHTNESS_MAX },
    [SET_THEME] = { "Theme", 2 }, [SET_LANG] = { "Language", LANG_COUNT }, [SET_PD] = { "USB-PD input", COUNT(pd_volts) }, [SET_CAL] = { "Calibration", CAL_KINDS + 1 },
    [SET_OFF_TIME] = { "Output off after", COUNT(out_min) }, [SET_OFF_CHARGE] = { "Output off at", BATTERY_COUNT + 1 },
    [SET_OFF_CURRENT] = { "Output off below", COUNT(out_ma) },
    [SET_FUSE] = { "Fuse: off at I limit", FUSE_COUNT }, [SET_RAMP] = { "Soft start", RAMP_COUNT },
#if HAS_RANGES
    [SET_RANGE] = { "Current range", 2 }, [SET_ZERO] = { "Current zero", 2 },
#endif
    [SET_RUN_ON] = { "RUN key turns output on", 2 }, [SET_PC_ON] = { "PC may turn output on", 2 }, [SET_PC_OFF] = { "PC may turn output off", 2 },
};
int setting_count(int item) { return setting[item].count; }
const char *setting_name(int item) { return T(setting[item].name); }
bool setting_is_switch(int item) { return item >= SET_RUN_ON; }

int setting_get(const device_t *d, int item)
{
    int best = 0;
    switch (item) {
    case SET_CLICK: return volume_index(d->sound.click);
    case SET_SOUND: return volume_index(d->sound.volume);
    case SET_ALARM: return volume_index(d->sound.alarm);
    case SET_TONE: return d->sound.alarm_tone < COUNT(tones) ? d->sound.alarm_tone : 0;
    case SET_SCREEN_OFF:
        for (int i = 1; i < COUNT(off_min); i++) if (d->auto_off_min >= off_min[i]) best = i;
        return best;
    case SET_BRIGHT: return d->brightness - 1;
    case SET_THEME: return d->light;
    case SET_LANG: return d->out_set.lang;
    case SET_PD:
        for (int i = 0; i < COUNT(pd_volts); i++) if (d->pd_volts == pd_volts[i]) best = i;
        return best;
#if HAS_RANGES
    case SET_RANGE: return d->a_only;
    case SET_ZERO: return d->extra.zero_ua != 0.0f || d->extra.zero_ma != 0.0f;
#endif
    case SET_CAL: return 0;
    case SET_OFF_TIME: return d->extra.off_time < COUNT(out_min) ? d->extra.off_time : 0;
    case SET_OFF_CHARGE: return d->extra.off_charge <= BATTERY_COUNT ? d->extra.off_charge : 0;
    case SET_OFF_CURRENT: return d->extra.off_current < COUNT(out_ma) ? d->extra.off_current : 0;
    case SET_FUSE: return d->out_set.fuse;
    case SET_RAMP: return d->out_set.ramp;
    case SET_RUN_ON: return d->policy.key_on;
    case SET_PC_ON: return d->policy.usb_on;
    default: return d->policy.usb_off;
    }
}

/* The limit in effect: from the menu or from the PC, where any number is allowed */
void off_limit_text(const device_t *d, int item, out_t *o)
{
    if (item == SET_OFF_TIME) {
        uint32_t t = d->off_limit.ms / 1000u;
        if (!d->off_limit.ms) out_str(o, T("Never"));
        else if (t >= 3600u && t % 1800u == 0) { out_u32(o, t / 3600u); out_str(o, t % 3600u ? T(".5 h") : T(" h")); }
        else if (t >= 60u && t % 60u == 0) { out_u32(o, t / 60u); out_str(o, T(" min")); }
        else { out_u32(o, t); out_str(o, T(" s")); }
    } else if (item == SET_OFF_CHARGE) {
        uint32_t q = (uint32_t)(d->off_limit.ah * 1000.0f + 0.5f);
        if (!(d->off_limit.ah > 0.0f)) out_str(o, T("Never"));
        else if (q >= 10000u && q % 1000u == 0) { out_u32(o, q / 1000u); out_str(o, " Ah"); }
        else { out_u32(o, q); out_str(o, " mAh"); }
    } else {
        uint32_t i = (uint32_t)(d->off_limit.amps * 1e6f + 0.5f);
        if (!(d->off_limit.amps > 0.0f)) out_str(o, T("Never"));
        else if (i < 1000u) { out_u32(o, i); out_str(o, " \xC2\xB5" "A"); }
        else if (i % 1000000u == 0) { out_u32(o, i / 1000000u); out_str(o, " A"); }
        else { out_u32(o, (i + 500u) / 1000u); out_str(o, " mA"); }
    }
}
static bool off_limits(device_t *d)                         /* true: the limits changed */
{
    uint32_t ms = d->off_limit.ms; float ah = d->off_limit.ah, amps = d->off_limit.amps;
    int q = setting_get(d, SET_OFF_CHARGE);
    d->off_limit.ms = out_min[setting_get(d, SET_OFF_TIME)] * 60000u;
    d->off_limit.ah = q ? (float)battery_mah[q - 1] / 1000.0f : 0.0f;
    d->off_limit.amps = (float)out_ma[setting_get(d, SET_OFF_CURRENT)] / 1000.0f;
    return ms != d->off_limit.ms || ah != d->off_limit.ah || amps != d->off_limit.amps;
}

/* preview: shows an option while it is being chosen; the PD voltage and auto off change only on confirmation */
static void setting_set(device_t *d, int item, int k, bool preview)
{
    int n;
    const note_t *t;
    switch (item) {
    case SET_CLICK: d->sound.click = volume_steps[k]; if (preview) hw_play(&click, 1, d->sound.click); break;
    case SET_SOUND: d->sound.volume = volume_steps[k]; if (preview) hw_play(sample, 2, d->sound.volume); break;
    case SET_ALARM: case SET_TONE:
        if (item == SET_ALARM) d->sound.alarm = volume_steps[k]; else d->sound.alarm_tone = (uint8_t)k;
        t = alarm_tone(d->sound.alarm_tone, &n);
        if (preview) hw_play(t, n, d->sound.alarm);
        break;
    case SET_SCREEN_OFF: d->auto_off_min = off_min[k]; break;
    case SET_BRIGHT: d->brightness = (uint8_t)(k + 1); break;
    case SET_THEME: d->light = k; break;
    case SET_LANG: d->out_set.lang = ui_lang = (uint8_t)k; break;
    case SET_PD: if (!preview) { d->pd_volts = pd_volts[k]; hw_pd_request(d->pd_volts); } break;
#if HAS_RANGES
    case SET_RANGE: d->a_only = k; break;
    case SET_ZERO: break;                                   /* an action, not a value: zero_choice() */
#endif
    case SET_CAL: break;                                    /* an action: cal_choice() */
    case SET_OFF_TIME: case SET_OFF_CHARGE: case SET_OFF_CURRENT:
        if (preview) break;
        *(item == SET_OFF_TIME ? &d->extra.off_time : item == SET_OFF_CHARGE ? &d->extra.off_charge : &d->extra.off_current) = (uint8_t)k;
        if (off_limits(d)) device_auto_restart(d);          /* count from zero again, only if the limit differs */
        break;
    case SET_FUSE: if (!preview) { d->out_set.fuse = (uint8_t)k; d->cc_ms = 0; } break;
    case SET_RAMP: if (!preview) d->out_set.ramp = (uint8_t)k; break;
    case SET_RUN_ON: d->policy.key_on = k; break;
    case SET_PC_ON: d->policy.usb_on = k; break;
    default: d->policy.usb_off = k; break;
    }
}

void setting_text(int item, int k, out_t *o)
{
    switch (item) {
    case SET_CLICK: case SET_SOUND: case SET_ALARM:
        if (!volume_steps[k]) { out_str(o, T("Off")); break; }
        out_u32(o, volume_steps[k]); out_str(o, " %"); break;
    case SET_TONE: out_str(o, T(tone_name[k])); break;
    case SET_SCREEN_OFF:
        if (!off_min[k]) { out_str(o, T("Never")); break; }
        out_u32(o, off_min[k]); out_str(o, T(" min")); break;
    case SET_BRIGHT: out_u32(o, (uint32_t)((k + 1) * 100 + BRIGHTNESS_MAX / 2) / BRIGHTNESS_MAX); out_str(o, " %"); break;
    case SET_THEME: out_str(o, k ? T("Light") : T("Dark")); break;
    case SET_LANG: out_str(o, k ? "Русский" : "English"); break;
    case SET_PD: out_u32(o, pd_volts[k]); out_str(o, " V"); break;
#if HAS_RANGES
    case SET_RANGE: out_str(o, k ? T("A only") : T("Auto")); break;
    case SET_ZERO: out_str(o, k ? T("Measured") : T("Factory")); break;
#endif
    case SET_CAL: out_str(o, k == CAL_RESTORE ? T("Restore factory") : k == CALJ_VOLT ? T("Voltage") : k == CALJ_AMP ? T("Current") : k == CALJ_MA ? T("Current, mA range") : T("Current, \xC2\xB5" "A range")); break;
    case SET_OFF_TIME:
        if (!k) { out_str(o, T("Never")); break; }
        if (out_min[k] < 60) { out_u32(o, out_min[k]); out_str(o, T(" min")); break; }
        out_u32(o, out_min[k] / 60u); if (out_min[k] % 60u) out_str(o, ".5"); out_str(o, T(" h")); break;
    case SET_OFF_CHARGE: if (!k) { out_str(o, T("Never")); break; } if (battery_mah[k - 1] < 10000) { out_u32(o, battery_mah[k - 1]); out_str(o, " mAh"); } else { out_u32(o, battery_mah[k - 1] / 1000u); out_str(o, " Ah"); } break;
    case SET_OFF_CURRENT: if (!k) { out_str(o, T("Never")); break; } if (out_ma[k] < 1000) { out_u32(o, out_ma[k]); out_str(o, " mA"); } else { out_u32(o, out_ma[k] / 1000u); out_str(o, " A"); } break;
    case SET_FUSE: case SET_RAMP: {
        const uint32_t ms = item == SET_FUSE ? fuse_ms[k] : ramp_ms[k];
        if (!ms) { out_str(o, T("Off")); break; }
        out_float(o, (float)ms / 1000.0f, ms % 1000u ? 1 : 0); out_str(o, T(" s")); break;
    }
    default: out_str(o, k ? T("On") : T("Off")); break;
    }
}

/* ---- hints: the single source of what each key does right now */
void app_hints(const app_t *a, fn_hint h[5])
{
    static const char *const cell[N_PRESETS] = { "M1", "M2", "M3", "M4", "M5", "M6" };
    const fn_hint none = { 0, 0, 0 }, left = { 0, 0, &fn_icon_left }, right = { 0, 0, &fn_icon_right };
    for (int i = 0; i < 5; i++) h[i] = none;
    if (a->edit) {
        h[K_HOME].label = "Done"; h[K_M].label = "Cancel"; h[K_LEFT] = left; h[K_RIGHT] = right;
        if (a->screen != SCR_LIST && !(a->screen == SCR_PROGRAM && (a->prog_row < PRG_REST || a->d->prog_set.cycles))) h[K_SWAP].label = "Next";
        return;
    }
    switch (a->screen) {
    case SCR_MAIN: 
        h[K_HOME].label = "Menu";
        if (a->fault) { h[K_SWAP].label = "Reset"; break; }
        if (charge_shown(a->d)) { if (a->d->charge.state != CHG_RUN) h[K_SWAP].label = "OK"; h[K_SWAP].hold = "Graph"; h[K_M].hold = "Stats"; break; }
        if (a->d->prog.run) { h[K_SWAP].hold = "Graph"; h[K_M].hold = "Stats"; break; }
        h[K_LEFT].label = "Prog"; h[K_RIGHT].label = "Charge";
        h[K_HOME].hold = "Zero"; h[K_M].label = cell[a->cell]; h[K_M].hold = "Stats"; h[K_SWAP].label = "Set"; h[K_SWAP].hold = "Graph"; break;
    case SCR_ASK: h[K_HOME].label = "Cancel"; h[K_SWAP].hold = "Load"; break;
    case SCR_GRAPH: h[K_HOME].label = "Back"; h[K_LEFT] = left; h[K_RIGHT] = right; h[K_SWAP].label = "Cursor"; break;
    case SCR_LIST:
        h[K_HOME].label = "Back"; h[K_LEFT] = left; h[K_RIGHT] = right;
        if (a->page == PAGE_ABOUT) h[K_SWAP].label = "Check";
        else if (a->page == PAGE_SYSTEM || a->d->has_limits)
            h[K_SWAP].label = a->page == PAGE_POWER ? "Edit" : setting_is_switch(a->focus[PAGE_SYSTEM]) ? "Switch" : "Open";
        break;
    case SCR_CHOICE: h[K_HOME].label = "Back"; h[K_SWAP].label = "OK"; break;
    case SCR_CAL: {
        uint8_t s = a->d->job.state;
        if (a->cal_kind == CAL_RESTORE) { h[K_HOME].label = "Back"; h[K_SWAP].hold = "Restore"; }
        else if (s == CALJ_IDLE) { h[K_HOME].label = "Back"; h[K_SWAP].hold = "Start"; }
        else if (s == CALJ_SETTLE) h[K_HOME].label = "Cancel";
        else if (s == CALJ_ENTRY) { h[K_HOME].label = "Cancel"; h[K_LEFT] = left; h[K_RIGHT] = right; h[K_SWAP].label = "Next"; }
        else if (s == CALJ_RESULT) { h[K_HOME].label = "Discard"; h[K_SWAP].hold = "Save"; }
        else h[K_HOME].label = "Back";
        break;
    }
    case SCR_CHARGE: h[K_HOME].label = "Back"; h[K_LEFT] = left; h[K_RIGHT] = right; h[K_SWAP].hold = "Start"; break;
    case SCR_PROGRAM: h[K_HOME].label = "Back"; h[K_SWAP].label = a->prog_row == PRG_KIND ? "Switch" : "Edit"; h[K_SWAP].hold = "Start"; break;
    case SCR_STATS: h[K_HOME].label = "Back"; h[K_HOME].hold = "Zero"; h[K_LEFT] = left; h[K_RIGHT] = right; break;
    case SCR_CELLS:
        h[K_HOME].label = "Back"; h[K_M].hold = "Save"; h[K_LEFT] = left; h[K_RIGHT] = right;
        h[K_SWAP].label = "Load"; h[K_SWAP].hold = "Edit"; break;
    default: break;
    }
}

/* ---- actions */
static void go(app_t *a, screen_t s) { a->screen = s; a->edit = false; a->hints = false; }
static int wrap(int v, int n) { return ((v % n) + n) % n; }
static int clamp(int64_t v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : (int)v; }
static void show_focus(uint8_t *first, int focus) { if (focus < *first) *first = (uint8_t)focus; if (focus >= *first + LIST_ROWS) *first = (uint8_t)(focus - LIST_ROWS + 1); }
static setpoints_t *edited(app_t *a) { return a->screen == SCR_CELLS ? &a->d->presets[a->cell] : &a->d->sp; }
static uint8_t start_digit(uint8_t field) { return field == FIELD_VOLTAGE || field == EDIT_OVP ? 1 : 0; }
/* The numbers that are kept in units of their last digit: limits of a cell, the program */
typedef struct { uint16_t *p, max; uint8_t digits, start; } slot_t;
static slot_t slot(app_t *a)
{
    prog_set_t *s = &a->d->prog_set;
    if (a->screen == SCR_CELLS && a->field >= EDIT_OVP) {
        cell_lim_t *l = &a->d->cell_lim[a->cell];
        return a->field == EDIT_OVP ? (slot_t){ &l->ovp, V_MAX_MV / 10u, 4, 1 } : (slot_t){ &l->ocp, I_MAX_MA, 4, 0 };
    }
    if (a->screen != SCR_PROGRAM) return (slot_t){ 0 };
    if (a->prog_row == PRG_TIMES) return (slot_t){ s->cycles ? &s->count : &s->repeat, PROG_TIMES_MAX, 4, 3 };
    if (s->cycles) return (slot_t){ a->prog_row == PRG_ON ? &s->on_ds : &s->off_ds, PROG_DS_MAX, 5, 3 };
    int k = a->prog_row - PRG_REST;
    return a->field ? (slot_t){ &s->step[k].ds, PROG_DS_MAX, 5, 3 } : (slot_t){ &s->step[k].cv, V_MAX_MV / 10u, 4, 1 };
}
static void slot_step(const slot_t *s, uint8_t digit, int32_t n)
{
    static const uint16_t weight[5] = { 1, 10, 100, 1000, 10000 };
    int64_t v = (int64_t)*s->p + (int64_t)n * weight[s->digits - 1 - digit];
    *s->p = (uint16_t)(v < 0 ? 0 : v > s->max ? s->max : v);
}

static void edit_start(app_t *a)
{
    a->edit = true;
    a->undo = *edited(a); a->lim_undo = a->d->cell_lim[a->cell]; a->prog_undo = a->d->prog_set; a->ovp_undo = a->d->limits.ovp_v;
    if (a->screen == SCR_LIST) { a->work = a->d->limits; a->digit = (uint8_t)(limit_format[a->focus[PAGE_POWER]].int_digits - 1); }
    else { a->field = FIELD_VOLTAGE; a->digit = a->screen == SCR_PROGRAM ? slot(a).start : start_digit(a->field); }
}
static void edit_end(app_t *a, bool keep)
{
    if (a->screen == SCR_LIST) { if (keep) { a->d->limits = a->work; a->d->lim_due = (cell_lim_t){ 0 }; } }
    else if (a->screen == SCR_PROGRAM) { if (!keep) a->d->prog_set = a->prog_undo; }
    else if (!keep) { *edited(a) = a->undo; a->d->cell_lim[a->cell] = a->lim_undo; }
    /* the knob may have passed high voltages on the way: OVP follows only the final one. Not with the output on: it may still be up there */
    if (a->screen == SCR_MAIN && !hw_output_is_on()) { a->d->limits.ovp_v = a->ovp_undo; a->d->ovp_moved = false; if (keep) device_ovp_follow(a->d); }
    if (keep && a->screen != SCR_MAIN) a->d->save_pending = true;
    a->edit = false;
    a->field = FIELD_VOLTAGE;
}
static void edit_key(app_t *a, int k)
{
    const slot_t s = slot(a);
    int last = s.p ? s.digits - 1 : a->screen == SCR_LIST ? limit_digits((limit_item_t)a->focus[PAGE_POWER]) - 1 : 3;
    if (k == K_HOME) edit_end(a, true);
    else if (k == K_M) edit_end(a, false);
    else if (k == K_LEFT && a->digit) a->digit--;
    else if (k == K_RIGHT && a->digit < last) a->digit++;
    else if (k == K_SWAP && a->screen == SCR_PROGRAM) { if (a->prog_row >= PRG_REST && !a->d->prog_set.cycles) { a->field = !a->field; a->digit = slot(a).start; } }
    else if (k == K_SWAP && a->screen == SCR_CELLS) { a->field = (uint8_t)((a->field + 1) % EDIT_COUNT); a->digit = start_digit(a->field); }
    else if (k == K_SWAP && a->screen != SCR_LIST) { a->field = a->field == FIELD_VOLTAGE ? FIELD_CURRENT : FIELD_VOLTAGE; a->digit = start_digit(a->field); }
}
static void page_turn(app_t *a, int dir) { a->page = (uint8_t)wrap(a->page + dir, PAGE_COUNT); a->first = 0; show_focus(&a->first, a->focus[a->page]); }

static void note(app_t *a, const char *text, uint32_t ms) { a->note = true; a->note_stays = false; a->note_text = text; a->note_until = a->now + ms; }
static void refuse(app_t *a, const char *text);
static void load_cell(app_t *a) { if (device_busy(a->d)) { go(a, SCR_MAIN); refuse(a, "Busy: press RUN to stop"); return; } device_cell_load(a->d, a->cell); hw_play(loaded, 2, a->d->sound.volume); go(a, SCR_MAIN); }
static void refuse(app_t *a, const char *text) { note(a, text, NOTE_MS); hw_play(refused, 2, a->d->sound.volume); }

static void battery_step(app_t *a, int32_t n)
{
    uint32_t was = a->d->extra.battery;
    a->d->extra.battery = (uint8_t)clamp((int64_t)was + n, BATTERY_COUNT);
    if (was != a->d->extra.battery) a->d->save_pending = true;
}
/* ---- program */
static void prog_open(app_t *a)
{
    if (device_active(a->d)) { refuse(a, "Turn the output off first"); return; }
    a->prog_row = a->prog_first = 0;
    go(a, SCR_PROGRAM);
}
static void prog_go(app_t *a)
{
    static const char *const why[] = { [PROGRAM_BUSY] = "Turn the output off first", [PROGRAM_NO_CAL] = "No calibration: output disabled",
        [PROGRAM_EMPTY] = "Set a voltage and a time first", [PROGRAM_LOW_INPUT] = "Input voltage is too low", [PROGRAM_NO_START] = "Output did not start" };
    if (!a->d->policy.key_on) { refuse(a, "RUN key may not turn output on"); return; }
    program_start_t r = device_program_start(a->d);
    if (r != PROGRAM_OK) { refuse(a, why[r]); return; }
    go(a, SCR_MAIN);
}
/* ---- charging */
bool charge_choice(const device_t *d, charge_plan_t *p)
{
    const charge_set_t *s = &d->charge_set;
    return s->battery < BATTERY_COUNT && charge_plan((charge_type_t)s->type, s->rate, battery_mah[s->battery], s->type == CHG_NIMH ? s->cells : 1, p);
}
static void charge_open(app_t *a)
{
    charge_plan_t p;
    if (hw_output_is_on()) { refuse(a, "Turn the output off first"); return; }
    if (!charge_choice(a->d, &p)) a->d->charge_set = CHARGE_SET_DEFAULT;    /* stored by another version */
    a->charge_row = 0;
    go(a, SCR_CHARGE);
}
static void charge_change(app_t *a, int dir)
{
    charge_set_t *s = &a->d->charge_set, was = *s;
    if (a->charge_row == CHG_ROW_TYPE) { s->type = (uint8_t)wrap(s->type + dir, CHG_COUNT); if (!charge_profile[s->type].rate[s->rate]) s->rate = 0; }
    else if (a->charge_row == CHG_ROW_BATTERY) s->battery = (uint8_t)clamp((int64_t)s->battery + dir, BATTERY_COUNT);
    else if (a->charge_row == CHG_ROW_RATE) { int r = clamp((int64_t)s->rate + dir, CHARGE_RATES); if (charge_profile[s->type].rate[r]) s->rate = (uint8_t)r; }
    else s->cells = (uint8_t)(1 + clamp((int64_t)s->cells - 1 + dir, NIMH_CELLS_MAX));
    if (memcmp(&was, s, sizeof was)) a->d->save_pending = true;
}
static void charge_go(app_t *a)
{
    static const char *const why[] = { [CHARGE_BUSY] = "Turn the output off first", [CHARGE_NO_CAL] = "No calibration: output disabled",
        [CHARGE_LOW_INPUT] = "Input voltage is too low", [CHARGE_BATTERY_HIGH] = "Battery voltage is too high", [CHARGE_NO_START] = "Output did not start" };
    charge_plan_t p;
    if (!a->d->policy.key_on) { refuse(a, "RUN key may not turn output on"); return; }
    if (!charge_choice(a->d, &p)) return;
    charge_start_t r = device_charge_start(a->d, &p);
    if (r != CHARGE_OK) { refuse(a, why[r]); return; }
    go(a, SCR_MAIN);
}
static void charge_watch(app_t *a)
{
    device_t *d = a->d;
    int n;
    const note_t *t = alarm_tone(d->sound.alarm_tone, &n);
    (void)device_charging(d);
    if (d->charge.state != CHG_RUN && hw_output_is_on()) d->charge.state = CHG_IDLE;    /* turned on again, from the PC: the result is history */
    if (a->charge_was != CHG_RUN && d->charge.state == CHG_RUN && (a->edit || a->screen != SCR_MAIN)) {    /* started from the PC */
        if (a->edit) edit_end(a, false);
        if (a->screen != SCR_CAL) go(a, SCR_MAIN);
    }
    if (a->charge_was == CHG_RUN && d->charge.state > CHG_RUN) {
        a->asleep = false; a->active_at = a->now;
        if (a->edit) edit_end(a, false);
        if (a->screen != SCR_CAL) go(a, SCR_MAIN);
        if (d->charge.state <= CHG_DONE_CHARGE) hw_play(done, 4, d->sound.alarm);
        else if (d->charge.state != CHG_OFF) hw_play(t, n, d->sound.alarm);
    }
    a->charge_was = d->charge.state;
}

#if HAS_RANGES
static void zero_choice(app_t *a)
{
    device_t *d = a->d;
    if (!a->option) { device_zero_clear(d); go(a, SCR_LIST); return; }
    if (!device_zero_start(d, a->now)) { go(a, SCR_LIST); refuse(a, "Turn output on without load"); return; }
    go(a, SCR_MAIN);
    note(a, "Zeroing: keep the load off", 6000);
}
static void zero_check(app_t *a)
{
    device_t *d = a->d;
    if (d->zero == ZERO_DONE) note(a, "Current zero is set", NOTE_MS);
    else if (d->zero == ZERO_FAILED) refuse(a, "Zero failed: load connected?");
    else return;
    d->zero = ZERO_IDLE;
}
#endif

static void cal_key(app_t *a, int k)
{
    caljob_t *j = &a->d->job;
    if (k == K_HOME) { device_cal_end(a->d, false); go(a, SCR_LIST); }
    else if (j->state != CALJ_ENTRY) return;
    else if (k == K_LEFT && a->digit) a->digit--;
    else if (k == K_RIGHT && a->digit < 4) a->digit++;
    else if (k == K_SWAP) { device_cal_next(a->d); a->digit = 3; }
}
static void cal_hold(app_t *a)
{
    device_t *d = a->d;
    if (a->cal_kind == CAL_RESTORE) {
        bool ok = device_cal_reset(d);
        go(a, SCR_LIST);
        if (ok) note(a, "Factory calibration is back", NOTE_MS); else refuse(a, "Factory calibration not found");
    } else if (d->job.state == CALJ_RESULT) {
        bool ok = device_cal_end(d, true);
        go(a, SCR_LIST);
        if (ok) note(a, "Calibration saved", NOTE_MS); else refuse(a, "Calibration was not saved");
    } else if (d->job.state == CALJ_IDLE) {
        a->digit = 3;
        if (!device_cal_start(d, (cal_kind_t)a->cal_kind)) refuse(a, "Cannot start: check input, limits");
    }
}

/* Auto off: at switch-on say what is set; after switch-off say why, until the first key press */
static void off_told(app_t *a, bool reached)
{
    device_t *d = a->d;
    out_t o;
    out_init(&o, a->off_text, sizeof a->off_text);
    if (reached && d->off_reason == AUTO_LINK) out_str(&o, T("PC link lost: output off"));
    else if (reached && d->off_reason == AUTO_FUSE) out_str(&o, T("Fuse: current limit reached"));
    else if (reached && d->off_reason == AUTO_PROGRAM) out_str(&o, T("Program finished"));
    else if (reached && d->off_reason == AUTO_NO_START) out_str(&o, T("Program: output did not start"));
    else {
        const bool on[3] = { d->off_limit.ms != 0, d->off_limit.ah > 0.0f, d->off_limit.amps > 0.0f };
        bool any = false;
        out_str(&o, reached ? T("Auto off: ") : T("Off: "));
        for (int k = 0; k < 3; k++) {
            if (reached ? d->off_reason != AUTO_TIME + k : !on[k]) continue;
            if (any) out_str(&o, ", ");
            if (k == 2) out_str(&o, reached ? T("below ") : "<");
            off_limit_text(d, SET_OFF_TIME + k, &o);
            any = true;
        }
        if (!any) return;
        if (reached && d->off_reason != AUTO_CURRENT) out_str(&o, d->off_reason == AUTO_TIME ? T(" passed") : T(" reached"));
    }
    note(a, a->off_text, 4000);
    a->note_stays = reached;
}

static void run_on(app_t *a)
{
    device_t *d = a->d;
    if (a->fault) { a->fault = false; hw_trip_clear(); return; }        /* first press acknowledges the fault, the next one turns the output on */
    if (charge_shown(d)) { d->charge.state = CHG_IDLE; return; }         /* the same for the result of a charge: the battery may still be connected */
    if (a->screen == SCR_CHARGE) { refuse(a, "Hold Start to charge"); return; }
    if (a->screen == SCR_PROGRAM) { refuse(a, "Hold Start to run the program"); return; }
    if (!d->policy.key_on) { refuse(a, "RUN key may not turn output on"); return; }
    if (!d->has_cal || !d->has_limits) { refuse(a, "No calibration: output disabled"); return; }
    device_ovp_follow(d);
    if (!device_on(d)) { refuse(a, "Output did not start"); return; }
}

/* The output cannot go higher than about 0.1 V below the input. The state changes after 1 s, with hysteresis. */
static void vin_feed(app_t *a)
{
    float room = a->d->v_in - setpoint_volts(a->d->sp);
    bool low = a->vin_low ? room < 0.2f : room < 0.1f;
    if (low == a->vin_low) { a->vin_count = 0; return; }
    if (++a->vin_count < 10) return;
    a->vin_count = 0; a->vin_low = low; a->vin_told = false;
}
static void vin_check(app_t *a)                     /* explained once, on the main screen */
{
    if (!a->vin_low || a->vin_told || a->screen != SCR_MAIN || a->edit || a->fault || a->locked || a->asleep || a->note) return;
    out_t o;
    out_init(&o, a->vin_text, sizeof a->vin_text);
    out_str(&o, T("Input ")); out_float(&o, a->d->v_in, 1); out_str(&o, T(" V limits the output"));
    a->vin_told = true;
    note(a, a->vin_text, 4000);
}

static void ovp_told(app_t *a)                      /* a protection has moved by itself: say so */
{
    if (!a->d->ovp_moved || a->screen != SCR_MAIN || a->edit || a->fault || a->locked || a->asleep || a->note) return;
    out_t o;
    out_init(&o, a->ovp_text, sizeof a->ovp_text);
    out_str(&o, T("OVP raised to ")); out_float(&o, a->d->limits.ovp_v, 2); out_str(&o, " V");
    a->d->ovp_moved = false;
    note(a, a->ovp_text, 4000);
}

/* ---- graph */
#if HAS_RANGES
#define MU "\xC2\xB5"
const view_t i_views[3] = { { 3, 1, MU "A", 1e7f }, { 2, 2, "mA", 1e5f }, { 1, 3, "A", 1e3f } };       /* up to 654 uA, 64.7 mA, 5.1 A */
const view_t p_views[6] = { { 1, 3, "mW", 1e6f }, { 2, 2, "mW", 1e5f }, { 3, 1, "mW", 1e4f }, { 1, 3, "W", 1e3f }, { 2, 2, "W", 1e2f }, { 3, 1, "W", 10.0f } };
const scale_t graph_scale[2][GRAPH_SCALES] = {
    { { 200, "1", "2" }, { 400, "2", "4" }, { 800, "4", "8" }, { 1200, "6", "12" }, { 2000, "10", "20" }, { 3200, "16", "32" },
      { 3200, "16", "32" }, { 3200, "16", "32" }, { 3200, "16", "32" }, { 3200, "16", "32" } },
    { { 100, "5" MU, "10" MU }, { 500, "25" MU, "50" MU }, { 2000, "0.1m", "0.2m" }, { 10000, "0.5m", "1m" }, { 50000, "2.5m", "5m" },
      { 200000, "10m", "20m" }, { 1000000, "50m", "0.1" }, { 5000000, ".25", ".5" }, { 20000000, "1", "2" }, { 60000000, "3", "6" } } };
#else
const scale_t graph_scale[2][GRAPH_SCALES] = {
    { { 200, "1", "2" }, { 400, "2", "4" }, { 800, "4", "8" }, { 1200, "6", "12" }, { 2000, "10", "20" }, { 3200, "16", "32" } },
    { { 20, ".01", ".02" }, { 100, ".05", ".1" }, { 400, ".2", ".4" }, { 1000, ".5", "1" }, { 2000, "1", "2" }, { 6000, "3", "6" } } };
#endif
int graph_index(const graph_t *g, int back) { return (g->head - 1 - back + 2 * HIST) % HIST; }

static void graph_columns(graph_t *g)
{
    static int16_t y[HIST];
    const int span = 120 << g->span, dx = 32 >> g->span, n = g->count < span + 1 ? g->count : span + 1;
    g->n = 0;
    if (n < 2) return;
    int x0 = 240 * 16 - (n - 1) * dx, c0 = (x0 + 15) / 16;
    for (int ch = 0; ch < 2; ch++) {
        const sample_t *s = ch ? g->i : g->v;
        wide_t max = 0; int k = 0;
        for (int b = 0; b < n; b++) if (s[graph_index(g, b)] > max) max = s[graph_index(g, b)];
#if HAS_RANGES
        /* the scale is no finer than what the coarsest range in the window resolves: otherwise noise would look like a curve */
        static const uint8_t least[4] = { 0, 2, 5, 0 };
        if (ch) for (int b = 0; b < n; b++) if (least[g->r[graph_index(g, b)]] > k) k = least[g->r[graph_index(g, b)]];
#endif
        while (k < GRAPH_SCALES - 1 && max > graph_scale[ch][k].top) k++;
        g->top[ch] = (uint8_t)k;
        for (int b = 0; b < n; b++) {
            wide_t v = s[graph_index(g, b)], top = graph_scale[ch][k].top;
            y[n - 1 - b] = (int16_t)(16 * (GRAPH_Y + GRAPH_H - 2) - 16 * (GRAPH_H - 2) * (v > top ? top : v) / top);
        }
        fn_columns(y, n, x0, dx, c0, g->lo[ch], g->hi[ch], GRAPH_W - c0);
    }
    g->first = (int16_t)c0; g->n = (int16_t)(GRAPH_W - c0);
}
static uint16_t units(float v, float scale) { v = v * scale + 0.5f; return v > 0.0f ? v < 65535.0f ? (uint16_t)v : 65535 : 0; }
#if HAS_RANGES
/* A coarser unit is taken at once, a finer one after 0.5 s: a pulsing load must not make the screen jump */
static void view_feed(app_t *a, float watts)
{
    uint8_t r = a->d->i_range, was = a->i_view;
    if (r >= was) { a->i_view = r; a->i_finer = 0; }
    else if (++a->i_finer >= 5) { a->i_view = r; a->i_finer = 0; }
    if (a->i_view != was) fn_calm_init(&a->calm[1]);
    /* limits in uW; the finest view limits the current resolution */
    static const int32_t up[5] = { 9999, 99990, 999900, 9999000, 99990000 }, low[5] = { 10000, 100000, 1000000, 10000000, 100000000 };
    static const uint8_t least[3] = { 0, 1, 4 };
    int p = fn_range_pick(up, low, 6, watts > 0.0f ? watts < 1000.0f ? (int32_t)(watts * 1e6f) : 1000000000 : 0, a->p_view);
    if (p < least[a->i_view]) p = least[a->i_view];
    if (p != a->p_view) { a->p_view = (uint8_t)p; fn_calm_init(&a->calm[2]); }
}
#endif
static void graph_feed(app_t *a)
{
    graph_t *g = &a->graph;
    if (!a->d->measured || isnan(a->d->v_out) || (int32_t)(a->now - g->next) < 0) return;
    g->next = a->now + 1000u;
    g->v[g->head] = units(a->d->v_out, 100.0f);
#if HAS_RANGES
    float i = a->d->on ? a->d->i_out * 1e7f + 0.5f : 0.0f;
    g->i[g->head] = i > 0.0f ? i < 1e8f ? (sample_t)i : 100000000u : 0u;
    g->r[g->head] = a->d->on ? a->d->i_range : RANGE_OFF;
#else
    g->i[g->head] = units(a->d->i_out, 1000.0f);
#endif
    g->head = (int16_t)((g->head + 1) % HIST);
    if (g->count < HIST) g->count++;
    if (a->screen == SCR_GRAPH) graph_columns(g);
}

static void open_row(app_t *a)
{
    device_t *d = a->d;
    int f = a->focus[a->page];
    if (a->page == PAGE_ABOUT) { a->check.seen = 0; go(a, SCR_CHECK); }
    else if (a->page == PAGE_POWER) { if (d->has_limits) edit_start(a); }
    else if (setting_is_switch(f)) { setting_set(d, f, !setting_get(d, f), false); d->save_pending = true; }
    else if ((f == SET_PD || f == SET_CAL) && device_active(d)) refuse(a, "Turn the output off first");
    else { a->option = a->option_old = (uint8_t)setting_get(d, f); a->opt_first = 0; show_focus(&a->opt_first, a->option); go(a, SCR_CHOICE); }
}

static void key_short(app_t *a, int k)
{
    device_t *d = a->d;
    int item = a->focus[PAGE_SYSTEM];
    if (a->screen == SCR_CHECK) return;                     /* here the keys only show themselves */
    if (k == K_RUN) { if (a->screen != SCR_CAL) run_on(a); return; }    /* in calibration RUN only turns the output off */
    if (a->screen == SCR_CAL) { cal_key(a, k); return; }
    if (a->edit) { edit_key(a, k); return; }
    switch (a->screen) {
    case SCR_MAIN:
        if (k == K_HOME) { a->first = 0; show_focus(&a->first, a->focus[a->page]); go(a, SCR_LIST); }
        else if (a->fault) { if (k == K_SWAP) { a->fault = false; hw_trip_clear(); } }
        else if (charge_shown(d)) { if (k == K_SWAP && d->charge.state != CHG_RUN) d->charge.state = CHG_IDLE; }
        else if (d->prog.run) break;
        else if (k == K_M) go(a, SCR_CELLS);
        else if (k == K_LEFT) prog_open(a);
        else if (k == K_RIGHT) charge_open(a);
        else if (k == K_SWAP) edit_start(a);
        break;
    case SCR_LIST:
        if (k == K_HOME) go(a, SCR_MAIN);
        else if (k == K_LEFT) page_turn(a, -1);
        else if (k == K_RIGHT) page_turn(a, 1);
        else if (k == K_SWAP) open_row(a);
        break;
    case SCR_CHOICE:
        if (k == K_HOME) { if (item != SET_PD && item != SET_CAL && !(item >= SET_OFF_TIME && item <= SET_RAMP)) setting_set(d, item, a->option_old, false); go(a, SCR_LIST); }
        else if (k == K_SWAP && item == SET_CAL) { a->cal_kind = a->option; d->job.state = CALJ_IDLE; go(a, SCR_CAL); }
#if HAS_RANGES
        else if (k == K_SWAP && item == SET_ZERO) zero_choice(a);
#endif
        else if (k == K_SWAP) { setting_set(d, item, a->option, false); d->save_pending = true; go(a, SCR_LIST); }
        break;
    case SCR_CELLS:
        if (k == K_HOME) go(a, SCR_MAIN);
        else if (k == K_LEFT) a->cell = (uint8_t)wrap(a->cell - 1, N_PRESETS);
        else if (k == K_RIGHT) a->cell = (uint8_t)wrap(a->cell + 1, N_PRESETS);
        else if (k == K_SWAP) { if (hw_output_is_on()) go(a, SCR_ASK); else load_cell(a); }
        break;
    case SCR_ASK: if (k == K_HOME) go(a, SCR_CELLS); break;
    case SCR_CHARGE:
        if (k == K_HOME) go(a, SCR_MAIN);
        else if (k == K_LEFT || k == K_RIGHT) charge_change(a, k == K_LEFT ? -1 : 1);
        break;
    case SCR_PROGRAM:
        if (k == K_HOME) go(a, SCR_MAIN);
        else if (k != K_SWAP) break;
        else if (a->prog_row == PRG_KIND) { d->prog_set.cycles = !d->prog_set.cycles; d->save_pending = true; }
        else edit_start(a);
        break;
    case SCR_STATS:
        if (k == K_HOME) go(a, SCR_MAIN);
        else if (k == K_LEFT || k == K_RIGHT) battery_step(a, k == K_LEFT ? -1 : 1);
        break;
    case SCR_GRAPH:
        if (k == K_HOME) { go(a, SCR_MAIN); break; }
        if (k == K_SWAP) a->graph.cursor = !a->graph.cursor;
        else if (k == K_LEFT && a->graph.span) a->graph.span--;
        else if (k == K_RIGHT && a->graph.span < 2) a->graph.span++;
        if (a->graph.back > 120 << a->graph.span) a->graph.back = (int16_t)(120 << a->graph.span);
        graph_columns(&a->graph);
        break;
    default: break;
    }
}

static void key_long(app_t *a, int k)
{
    if (k == K_RUN) { if (a->edit) edit_end(a, true); a->locked = !a->locked; a->note = false; return; }
    if (a->screen == SCR_CHECK && k == K_HOME) go(a, SCR_LIST);
    else if (a->screen == SCR_CHARGE && k == K_SWAP) charge_go(a);
    else if (a->screen == SCR_PROGRAM && k == K_SWAP) prog_go(a);
    else if (a->screen == SCR_MAIN && k == K_HOME) { device_stats_reset(a->d); a->hints = false; }
    else if (a->screen == SCR_MAIN && k == K_M) go(a, SCR_STATS);
    else if (a->screen == SCR_STATS && k == K_HOME) device_stats_reset(a->d);
    else if (a->screen == SCR_MAIN && k == K_SWAP) { a->graph.cursor = false; a->graph.back = 0; graph_columns(&a->graph); go(a, SCR_GRAPH); }
    else if (a->screen == SCR_ASK && k == K_SWAP) load_cell(a);
    else if (a->screen == SCR_CAL && k == K_SWAP) cal_hold(a);
    else if (a->screen == SCR_CELLS && k == K_M) { a->d->presets[a->cell] = a->d->sp; a->d->save_pending = true; a->toast = true; a->toast_until = a->now + NOTE_MS; }
    else if (a->screen == SCR_CELLS && k == K_SWAP) edit_start(a);
}

static bool has_long(const app_t *a, int k)
{
    fn_hint h[5];
    if (a->screen == SCR_CHECK) return k == K_HOME;
    if (k == K_RUN) return true;
    app_hints(a, h);
    return h[k].hold != 0;
}

static void turn(app_t *a, int32_t n)
{
    device_t *d = a->d;
    const slot_t s = slot(a);
    if (a->edit && s.p) slot_step(&s, a->digit, n);
    else if (a->edit && a->screen == SCR_LIST) limit_step((limit_item_t)a->focus[PAGE_POWER], &a->work, a->digit, n);
    else if (a->edit) { editor_t e = { (field_t)a->field, a->digit, false, 0 }; editor_step(&e, edited(a), n); }
    else if (a->screen == SCR_CHARGE) a->charge_row = (uint8_t)clamp((int64_t)a->charge_row + n, d->charge_set.type == CHG_NIMH ? CHG_ROWS : CHG_ROW_CELLS);
    else if (a->screen == SCR_PROGRAM) { a->prog_row = (uint8_t)clamp((int64_t)a->prog_row + n, prog_rows(d)); show_focus(&a->prog_first, a->prog_row); }
    else if (a->screen == SCR_MAIN) { if (!a->fault && !charge_shown(d) && !d->prog.run) edit_start(a); }          /* the first detent only opens voltage editing */
    else if (a->screen == SCR_LIST && a->page != PAGE_ABOUT) {
        a->focus[a->page] = (uint8_t)clamp((int64_t)a->focus[a->page] + n, a->page == PAGE_POWER ? LIM_COUNT : SET_COUNT);
        show_focus(&a->first, a->focus[a->page]);
    } else if (a->screen == SCR_CHOICE) {
        int item = a->focus[PAGE_SYSTEM];
        uint8_t old = a->option;
        a->option = (uint8_t)clamp((int64_t)a->option + n, setting_count(item));
        show_focus(&a->opt_first, a->option);
        if (a->option != old) setting_set(d, item, a->option, true);
    } else if (a->screen == SCR_GRAPH && a->graph.cursor) {
        int64_t b = (int64_t)a->graph.back - (int64_t)n * (1 << a->graph.span);
        a->graph.back = (int16_t)clamp(b, (120 << a->graph.span) + 1);
    } else if (a->screen == SCR_CELLS) a->cell = (uint8_t)clamp((int64_t)a->cell + n, N_PRESETS);
    else if (a->screen == SCR_STATS) battery_step(a, n);
    else if (a->screen == SCR_CAL) caljob_turn(&d->job, a->digit, n);
}

void app_init(app_t *a, device_t *d, uint32_t now)
{
    ui_lang = d->out_set.lang;
    memset(a, 0, sizeof *a);
#if HAS_RANGES
    a->i_view = RANGE_A; a->p_view = 4;
#endif
    off_limits(d);
    a->d = d; a->key = -1; a->active_at = a->now = a->graph.next = now;
    for (int i = 0; i < 3; i++) fn_calm_init(&a->calm[i]);
}

void app_step(app_t *a, const input_t *in)
{
    device_t *d = a->d;
    uint32_t pressed = in->pressed;
    int32_t turned = in->turned;
    a->now = in->now;
    if (a->note && !a->note_stays && (int32_t)(a->now - a->note_until) >= 0) a->note = false;
    if (a->toast && (int32_t)(a->now - a->toast_until) >= 0) a->toast = false;
    if (a->hints && a->key < 0 && (int32_t)(a->now - a->hint_until) >= 0) a->hints = false;

    if (d->measured && d->meas_at != a->meas_seen) {
        a->meas_seen = d->meas_at;
        if (!isnan(d->v_out)) {
            vin_feed(a);
            fn_calm_feed(&a->calm[0], a->now, units(d->v_out, 100.0f));
#if HAS_RANGES
            view_feed(a, d->v_out * d->i_out);
            fn_calm_feed(&a->calm[1], a->now, units(d->i_out, i_views[a->i_view].scale));
            fn_calm_feed(&a->calm[2], a->now, units(d->v_out * d->i_out, p_views[a->p_view].scale));
#else
            fn_calm_feed(&a->calm[1], a->now, units(d->i_out, 1000.0f));
            fn_calm_feed(&a->calm[2], a->now, units(d->v_out * d->i_out, 100.0f));
#endif
        }
    }
    vin_check(a);
    ovp_told(a);
#if HAS_RANGES
    zero_check(a);
    /* a load minus connected through PC ground bypasses the 100 ohm and 1 ohm shunts: said once per switch-on */
    if (!d->on) a->ground_told = false;
    else if (!a->ground_told && !a->note && a->i_view < RANGE_A && a->screen == SCR_MAIN && hw_usb_host() && !(d->flags & FLAG_NO_USB_GROUND_NOTICE)) {
        a->ground_told = true; note(a, "PC ground: current may read low", 4000);
    }
#endif
    graph_feed(a);
    if (a->fault || caljob_active(&d->job)) a->active_at = a->now;
    if (d->on_event) {                                      /* the output has just been turned on: by key or from the PC */
        const bool again = d->prog.run && (d->prog.round || d->prog.at);    /* the turn-ons inside a program are not news */
        d->on_event = false;
        if (!again) { a->asleep = false; a->active_at = a->now; a->note = false; }
        if (!device_busy(d)) off_told(a, false);
        a->ground_due = !again && hw_usb_host() && !(d->flags & FLAG_NO_USB_GROUND_NOTICE);
    }
    if (d->prog.run && a->screen == SCR_PROGRAM) { if (a->edit) edit_end(a, true); go(a, SCR_MAIN); }     /* started from the PC */
    if (d->off_reason) {
        off_told(a, true); a->asleep = false; a->active_at = a->now; { int count; const note_t *t = alarm_tone(d->sound.alarm_tone, &count); if (d->off_reason == AUTO_NO_START) hw_play(t, count, d->sound.alarm); else hw_play(done, 4, d->sound.alarm); }
        d->off_reason = AUTO_NONE;
    }
    if (a->ground_due && !a->note) { a->ground_due = false; if (hw_output_is_on()) note(a, "PC ground may bypass CC", 4000); }
    charge_watch(a);
    trip_t trip = hw_trip();
    if (trip.fault && !a->fault) {
        int count;
        const note_t *t = alarm_tone(d->sound.alarm_tone, &count);
        if (a->screen == SCR_CHOICE) key_short(a, K_HOME);
        if (a->edit) edit_end(a, false);
        if (a->screen == SCR_CAL) device_cal_end(d, false);
        a->trip = trip; a->fault = true; a->active_at = a->now; a->asleep = a->note = a->ground_due = false; a->key_done = true;
        go(a, SCR_MAIN);
        hw_play(t, count, d->sound.alarm);
    }
    if (!trip.fault) a->fault = false;
    /* RUN turns the output off at the moment of the press: always, on any screen, locked or not */
    bool cut = pressed & 1u << K_RUN && device_active(d);  /* a program in a pause too: it must not turn on again */
    if (cut) device_off(d, WHY_KEY);

    if (pressed || in->held || turned) {
        a->active_at = a->now;
        if (a->asleep) { a->asleep = false; a->key = -1; return; }              /* only wakes the screen */
    } else if (d->auto_off_min && !a->asleep && a->now - a->active_at >= d->auto_off_min * 60000u) {
        if (a->screen == SCR_CHOICE) key_short(a, K_HOME);
        if (a->edit) edit_end(a, true);
        a->asleep = true;
    }
    if (a->asleep) return;

    if (a->locked) { pressed &= 1u << K_RUN; turned = 0; }
    if (cut) { pressed = 1u << K_RUN; a->key = -1; }
    if (pressed || turned) { a->toast = false; if (a->note_stays) a->note = a->note_stays = false; }
    if (pressed && a->key < 0) {
        int k = 0;
        while (!(pressed >> k & 1u)) k++;
        a->run_off = cut;
        a->key = (int8_t)k; a->key_at = a->now; a->key_done = false; a->hold = 0;
        if (d->sound.click) hw_play(&click, 1, d->sound.click);
        if (a->screen == SCR_MAIN) { a->hints = true; a->hint_until = a->now + HINT_MS; }
        if (!has_long(a, k)) { a->key_done = true; key_short(a, k); if (a->screen == SCR_MAIN) { a->hints = true; a->hint_until = a->now + HINT_MS; } }
    } else if (a->key >= 0) {
        uint32_t t = a->now - a->key_at;
        if (!(in->held >> a->key & 1u)) {
            int k = a->key;
            a->key = -1; a->hold = 0;
            if (!a->key_done && !(k == K_RUN && a->run_off)) key_short(a, k);
        } else if (!a->key_done && t >= FN_HOLD_ACT_MS) { a->key_done = true; a->hold = 0; key_long(a, a->key); }
        else if (!a->key_done && t >= FN_HOLD_SHOW_MS) a->hold = (uint16_t)(1u + (t - FN_HOLD_SHOW_MS) * 255u / (FN_HOLD_ACT_MS - FN_HOLD_SHOW_MS));
    }
    if (turned) turn(a, turned);

    if (a->screen == SCR_CHECK) {
        check_t *k = &a->check;
        k->held = (uint8_t)in->held; k->seen |= (uint8_t)in->held;
        k->encoder += in->turned;
        k->v_set = (int32_t)(d->sp.v_mv / 10u); k->i_set = (int32_t)d->sp.i_ma;
        k->pd_volts = d->pd_volts; k->brightness = d->brightness; k->cal_user = d->cal_user; k->page_ok = d->has_cal;
    }
}

uint32_t app_backlight(const app_t *a) { return a->asleep ? 0 : a->d->brightness; }
