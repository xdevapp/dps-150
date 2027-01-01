/* Screenshot for the PC: the screen is drawn once more, in bands, and goes out as lines of text in place of the display.
 *   SCR,BEGIN,320,240,ON|SLEEP
 *   SCR,R,<row>       runs of equal pixels: 3 bytes (length - 1, RGB565 colour high byte first) = 4 base64 characters
 *   SCR,=             same as the previous row
 *   SCR,END or SCR,ABORT */
#ifndef SHOT_H
#define SHOT_H
#include "app.h"
#include "fn.h"
/* put: false - the PC does not take data; stop: true - time to abort (a key). The caller must not change the screen state during a screenshot. */
bool shot_send(fn_ctx *c, app_t *a, bool (*put)(const char *s, uint32_t n), bool (*stop)(void));
#endif
