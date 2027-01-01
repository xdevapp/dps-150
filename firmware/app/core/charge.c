#include "charge.h"

#define LI_RATES { 500, 200, 700, 1000 }
const charge_profile_t charge_profile[CHG_COUNT] = {
    [CHG_LI_FULL]     = { "Li-ion 4.20 V", 4200, LI_RATES, 100, 240 },
    [CHG_LI_GENTLE]   = { "Li-ion 4.10 V", 4100, LI_RATES, 100, 240 },
    [CHG_LI_STORE]    = { "Li-ion 3.80 V storage", 3800, LI_RATES, 100, 240 },
    [CHG_LFP_FULL]    = { "LiFePO4 3.60 V", 3600, LI_RATES, 100, 240 },
    [CHG_LFP_GENTLE]  = { "LiFePO4 3.45 V", 3450, LI_RATES, 100, 240 },
    [CHG_NIMH]        = { "NiMH", 1600, { 100 }, 0, 990 },
    [CHG_PB_6V]       = { "Lead 6 V", 7200, { 100, 200, 300 }, 30, 1440 },
    [CHG_PB_12V]      = { "Lead 12 V", 14400, { 100, 200, 300 }, 30, 1440 },
    [CHG_PB_12V_GEL]  = { "Lead 12 V gel", 14100, { 100, 200, 300 }, 30, 1440 },
};

bool charge_plan(charge_type_t type, int rate, uint32_t mah, int cells, charge_plan_t *p)
{
    if ((unsigned)type >= CHG_COUNT || rate < 0 || rate >= CHARGE_RATES || !charge_profile[type].rate[rate] || !mah || mah > 100000u) return false;
    const charge_profile_t *c = &charge_profile[type];
    if (type == CHG_NIMH ? cells < 1 || cells > NIMH_CELLS_MAX : cells != 1) return false;
    uint32_t ma = (mah * c->rate[rate] + 500u) / 1000u, minutes;
    if (ma < 10) ma = 10;
    if (ma > I_MAX_MA) ma = I_MAX_MA;
    minutes = 90u * mah / ma;                                       /* 1.5 times what the capacity takes at this current */
    if (minutes < c->max_min) minutes = c->max_min;
    float cut = (float)(mah * c->cut) / 1e6f;
    *p = (charge_plan_t){ .sp = { c->mv * (uint32_t)cells, ma }, .cut_a = !c->cut ? 0.0f : cut < 0.01f ? 0.01f : cut,
                          .max_ah = c->cut ? 0.0f : (float)mah * 1.5f / 1000.0f, .max_ms = minutes * 60000u };
    return p->sp.v_mv <= V_MAX_MV;
}

bool charge_plan_custom(uint32_t mv, uint32_t ma, uint32_t cut_ma, uint32_t minutes, uint32_t max_mah, charge_plan_t *p)
{
    if (mv < 1000u || mv > V_MAX_MV || ma < 10u || ma > I_MAX_MA || !minutes || minutes > 2880u || max_mah > 150000u || (!cut_ma && !max_mah)) return false;
    if (cut_ma && cut_ma < 10u) cut_ma = 10;
    *p = (charge_plan_t){ .sp = { mv, ma }, .cut_a = (float)cut_ma / 1000.0f, .max_ah = (float)max_mah / 1000.0f, .max_ms = minutes * 60000u };
    return true;
}

void charge_begin(charge_t *c, const charge_plan_t *p) { *c = (charge_t){ .state = CHG_RUN, .plan = *p }; }

/* The comparisons are written so that NaN stops the charge */
charge_state_t charge_feed(charge_t *c, float v_in, float v, float i, bool cc, uint32_t dt)
{
    const float target = setpoint_volts(c->plan.sp);
    if (c->state != CHG_RUN) return (charge_state_t)c->state;
    c->ms += dt;
    if (i > 0.0f) c->ah += (double)i * (double)dt / 3600000.0;
    if (c->ms >= c->plan.max_ms) return c->state = CHG_TIMEOUT;
    if (c->ms < 2000u) return CHG_RUN;                              /* let the output settle */
    if (!(v <= target + 0.15f)) return c->state = CHG_OVERVOLT;
    if (!(v_in >= target)) return c->state = CHG_NO_INPUT;          /* the battery may be feeding the device by now */
    if (i > c->peak_a) c->peak_a = i;
    if (c->plan.max_ah > 0.0f && c->ah >= (double)c->plan.max_ah) return c->state = CHG_DONE_CHARGE;
    c->idle_ms = i >= 0.005f ? 0 : c->idle_ms + dt;
    if (c->idle_ms > 8000u && c->peak_a < 0.01f) return c->state = CHG_NO_CURRENT;
    c->low_ms = !cc && i < c->plan.cut_a && c->peak_a >= 0.01f ? c->low_ms + dt : 0;
    if (c->low_ms >= 10000u) return c->state = CHG_DONE;
    return CHG_RUN;
}

limits_t charge_limits(const charge_plan_t *p, const limits_t *user)
{
    limits_t l = *user;
    l.ovp_v = setpoint_volts(p->sp) + 0.3f;
    l.ocp_a = setpoint_amps(p->sp) + 0.2f;
    return l;
}
