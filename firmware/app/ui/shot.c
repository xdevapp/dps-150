#include "shot.h"
#include <string.h>

typedef struct { bool (*put)(const char *s, uint32_t n); bool ok; } shot_t;

static void row(shot_t *s, const uint16_t *px, int w)
{
    static const char d64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char t[128];
    uint32_t n = 6;
    memcpy(t, "SCR,R,", 6);
    for (int x = 0; x < w && s->ok; ) {
        int k = 1;
        while (x + k < w && k < 256 && px[x + k] == px[x]) k++;
        uint32_t v = (uint32_t)(k - 1) << 16 | px[x];
        for (int b = 18; b >= 0; b -= 6) t[n++] = d64[v >> b & 63u];
        x += k;
        if (n + 5 > sizeof t) { s->ok = s->put(t, n); n = 0; }
    }
    t[n++] = '\n';
    s->ok = s->ok && s->put(t, n);
}

static void band(void *user, int x, int y, int w, int h, const uint16_t *px)
{
    shot_t *s = user;
    (void)x; (void)y;
    for (int r = 0; r < h && s->ok; r++, px += w) {
        if (r && !memcmp(px, px - w, (size_t)w * 2)) s->ok = s->put("SCR,=\n", 6);
        else row(s, px, w);
    }
}

bool shot_send(fn_ctx *c, app_t *a, bool (*put)(const char *s, uint32_t n), bool (*stop)(void))
{
    shot_t s = { put, true };
    fn_config keep = c->cfg;
    int rows = (int)(keep.buf_px / (uint32_t)keep.w);
    const char *head = a->asleep ? "SCR,BEGIN,320,240,SLEEP\n" : "SCR,BEGIN,320,240,ON\n";
    s.ok = put(head, (uint32_t)strlen(head));
    c->cfg.send = band; c->cfg.user = &s;
    for (int y = 0; y < keep.h && s.ok; y += rows) {
        if (stop()) s.ok = false;
        else fn_rect_update(c, app_draw, a, 0, y, keep.w, rows);
    }
    c->cfg = keep;
    if (s.ok) return put("SCR,END\n", 8);
    put("\nSCR,ABORT\n", 11);
    return false;
}
