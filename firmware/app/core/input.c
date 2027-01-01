/* Port of opendps150 v0.2.1 (MIT OR Apache-2.0) to C, with additions: see THIRD_PARTY.md. */
#include "input.h"

key_events_t debounce_update(debouncer_t *d, uint32_t raw, uint32_t now_ms)
{
    uint32_t next = d->stable;
    for (int k = 0; k < KEYS_MAX; k++) {
        uint32_t m = 1u << k;
        if ((raw ^ d->candidate) & m) d->since[k] = now_ms;
        if ((raw ^ d->stable) & m && now_ms - d->since[k] >= DEBOUNCE_MS) next = (next & ~m) | (raw & m);
    }
    d->candidate = raw;
    key_events_t e = { next, next & ~d->stable, d->stable & ~next };
    d->stable = next;
    return e;
}
