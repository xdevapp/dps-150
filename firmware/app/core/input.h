/* Debounce: a key level is taken once it has been steady for DEBOUNCE_MS. */
#ifndef INPUT_H
#define INPUT_H
#include <stdint.h>
#define DEBOUNCE_MS 20u
#define KEYS_MAX 8
typedef struct { uint32_t stable, candidate, since[KEYS_MAX]; } debouncer_t;
typedef struct { uint32_t held, pressed, released; } key_events_t;
key_events_t debounce_update(debouncer_t *d, uint32_t raw, uint32_t now_ms);
#endif
