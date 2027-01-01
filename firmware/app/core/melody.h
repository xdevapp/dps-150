/* RTTTL melodies: `[name:][d=8,o=5,b=140:]c,e,4g.,p,c6,a#4`. */
#ifndef MELODY_H
#define MELODY_H
#include "text.h"
#define MELODY_MAX_NOTES 64
typedef struct { uint16_t hz, ms; } note_t;             /* hz = 0: pause */
typedef struct { uint16_t len; note_t notes[MELODY_MAX_NOTES]; } melody_t;
typedef enum { MELODY_OK, MELODY_SYNTAX, MELODY_TOO_LONG } melody_result_t;
uint16_t note_hz(uint8_t semitone, uint8_t octave);     /* 0 = C; octaves 3..8 */
melody_result_t melody_parse(str_t s, melody_t *out);
#endif
