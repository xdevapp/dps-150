/* The screenshot sent to the PC must match the display pixel for pixel. Call after every draw. */
#include "shot.h"
static char shot_buf[400000]; static uint32_t shot_n, shot_max, shot_lim; static int shot_bands;
static bool shot_put(const char *s, uint32_t n) { if (shot_n + n > shot_lim) return false; memcpy(shot_buf + shot_n, s, n); shot_n += n; return true; }
static bool shot_go(void) { return false; }
static bool shot_key(void) { return --shot_bands < 0; }
static int shot_d64(int c) { return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : 63; }
static void shot_check(fn_ctx *c, app_t *a, const uint16_t *lcd)
{
    static uint16_t px[320 * 240], was[320 * 240]; int y = 0;
    memcpy(was, lcd, sizeof was);
    shot_n = 0; shot_lim = sizeof shot_buf - 1; CHECK(shot_send(c, a, shot_put, shot_go), "screenshot is sent"); shot_buf[shot_n] = 0;
    if (shot_n > shot_max) shot_max = shot_n;
    char *p = strtok(shot_buf, "\n"); CHECK(!strcmp(p, a->asleep ? "SCR,BEGIN,320,240,SLEEP" : "SCR,BEGIN,320,240,ON"), "%s", p);
    while ((p = strtok(NULL, "\n")) && strcmp(p, "SCR,END")) {
        CHECK(y < 240, "too many rows");
        if (!strcmp(p, "SCR,=")) memcpy(px + y * 320, px + (y - 1) * 320, 640);
        else { int x = 0; CHECK(!strncmp(p, "SCR,R,", 6), "%s", p); for (p += 6; *p; p += 4) { int v = 0; for (int k = 0; k < 4; k++) v = v << 6 | shot_d64(p[k]); for (int k = (v >> 16) + 1; k--; ) { CHECK(x < 320, "row longer than 320 pixels"); px[y * 320 + x++] = (uint16_t)v; } } CHECK(x == 320, "row shorter than 320 pixels"); }
        y++;
    }
    CHECK(p && y == 240 && !strtok(NULL, "\n") && !memcmp(px, was, sizeof px) && !memcmp(lcd, was, sizeof was), "screenshot differs from the display");
    /* the PC stops reading; a key press aborts the transfer */
    shot_n = 0; shot_lim = 3000; CHECK(!shot_send(c, a, shot_put, shot_go), "transfer stops when the PC does not read");
    shot_n = 0; shot_lim = sizeof shot_buf - 1; shot_bands = 5; CHECK(!shot_send(c, a, shot_put, shot_key) && !memcmp(shot_buf + shot_n - 11, "\nSCR,ABORT\n", 11) && !memcmp(lcd, was, sizeof was), "a key aborts the transfer and the display is intact");
}
