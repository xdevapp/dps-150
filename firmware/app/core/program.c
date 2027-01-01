#include "program.h"

bool prog_begin(prog_t *p, const prog_set_t *s, setpoints_t sp, uint32_t now)
{
    *p = (prog_t){ .rounds = s->cycles ? s->count : s->repeat, .i_ma = sp.i_ma };
    if (s->cycles) {
        if (!s->on_ds || !s->off_ds) return false;
        p->step[0].mv = (uint16_t)sp.v_mv; p->step[0].ms = s->on_ds * 100u;
        p->step[1].mv = 0; p->step[1].ms = s->off_ds * 100u;
        p->n = 2;
    } else for (int k = 0; k < PROG_STEPS; k++) {
        if (!s->step[k].ds) continue;
        p->step[p->n].mv = (uint16_t)(s->step[k].cv * 10u); p->step[p->n].ms = s->step[k].ds * 100u;
        p->n++;
    }
    if (!prog_top_mv(p)) return false;
    p->due = now + p->step[0].ms;
    p->run = true;
    return true;
}

uint32_t prog_top_mv(const prog_t *p)
{
    uint32_t top = 0;
    for (int k = 0; k < p->n; k++) if (p->step[k].mv > top) top = p->step[k].mv;
    return top;
}

prog_event_t prog_tick(prog_t *p, uint32_t now)
{
    if (!p->run || (int32_t)(now - p->due) < 0) return PROG_WAIT;
    if (++p->at >= p->n) {
        p->at = 0;
        if (p->round < 0xFFFFu) p->round++;
        if (p->rounds && p->round >= p->rounds) return PROG_END;
    }
    p->due += p->step[p->at].ms;                                    /* from the planned moment, so that delays do not add up */
    if ((int32_t)(now - p->due) >= 0) p->due = now + p->step[p->at].ms;     /* the loop was held up for a whole step: no rushing after */
    return PROG_STEP;
}
