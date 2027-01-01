#include "update.h"
#include "config.h"
#include <string.h>

static uint32_t rd32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }

static void answer(const update_t *u, uint8_t cmd, uint8_t status, uint32_t value)
{
    uint8_t b[11] = { 0x5A, cmd, status };
    memcpy(b + 3, &value, 4);
    uint32_t c = crc32(b, 7);
    memcpy(b + 7, &c, 4);
    u->send(b, sizeof b);
}

static bool image_ok(const uint8_t *p, uint32_t size)
{
    const uint32_t sp = rd32(p), reset = rd32(p + 4);
    return sp > 0x20000000u && sp <= 0x20008000u && !(sp & 7u) && reset & 1u && reset > APP_ADDR && reset < APP_ADDR + size
        && rd32(p + 4 * IMAGE_MAGIC_AT) == IMAGE_MAGIC;
}

static uint32_t image_crc(const update_t *u)        /* crc32() of two pieces: the first sector is still in RAM */
{
    uint32_t c = ~0u;
    for (uint32_t i = 0; i < u->size; i++) {
        c ^= i < UPD_SECTOR ? u->first[i] : *hw_app(i);
        for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1u ? 0xEDB88320u : 0u);
    }
    return ~c;
}

static uint8_t data(update_t *u, uint32_t off, const uint8_t *d, uint32_t n)
{
    /* the sector before may come again: its answer got lost */
    if (!u->begun || off % UPD_SECTOR || off >= u->size || (off != u->next && off + UPD_SECTOR != u->next && off + n != u->next)) return UPD_BAD_ORDER;
    if (n != (u->size - off < UPD_SECTOR ? u->size - off : UPD_SECTOR)) return UPD_BAD_ORDER;
    if (!off) {
        if (!image_ok(d, u->size)) { u->begun = false; return UPD_BAD_IMAGE; }
        memcpy(u->first, d, UPD_SECTOR);
        if (!hw_app_guard()) return UPD_BAD_FLASH;
    } else if (!hw_app_write(off, d, n)) return UPD_BAD_FLASH;
    u->next = off + n;
    return UPD_OK;
}

static uint8_t end(update_t *u)
{
    if (u->done) return UPD_OK;
    if (!u->begun || u->next != u->size) return UPD_BAD_ORDER;
    if (image_crc(u) != u->crc) { u->begun = false; return UPD_BAD_IMAGE; }
    if (!hw_app_write(0, u->first, UPD_SECTOR)) return UPD_BAD_FLASH;
    u->done = true;
    return UPD_OK;
}

static void run(update_t *u)
{
    const uint8_t cmd = u->buf[1], *d = u->buf + 8;
    const uint32_t arg = rd32(u->buf + 2), n = u->n - 12u;
    uint8_t r = UPD_BAD_FRAME;
    uint32_t value = 0;
    if (cmd == UPD_HELLO) { r = UPD_OK; value = APP_ROOM; }
    else if (cmd == UPD_BEGIN && n == 4) {
        r = u->done ? UPD_BAD_ORDER : arg <= UPD_SECTOR || arg > APP_ROOM ? UPD_BAD_IMAGE : UPD_OK;
        if (r == UPD_OK) { u->begun = true; u->size = arg; u->crc = rd32(d); u->next = 0; }
    } else if (cmd == UPD_DATA && !u->done) { r = data(u, arg, d, n); value = u->next; }
    else if (cmd == UPD_END) r = end(u);
    answer(u, cmd, r, value);
}

void update_init(update_t *u, void (*send)(const uint8_t *, uint32_t)) { memset(u, 0, sizeof *u); u->send = send; }

void update_feed(update_t *u, uint8_t c, uint32_t now)
{
    if (u->n && now - u->byte_at > 300u) u->n = 0;
    u->byte_at = now;
    if (!u->n && c != 0xA5) return;
    u->buf[u->n++] = c;
    if (u->n < 8) return;
    const uint32_t len = (uint32_t)u->buf[6] | (uint32_t)u->buf[7] << 8;
    if (len > UPD_SECTOR) { u->n = 0; return; }
    if (u->n < len + 12u) return;
    if (crc32(u->buf, len + 8u) == rd32(u->buf + 8 + len)) run(u); else answer(u, 0, UPD_BAD_FRAME, 0);
    u->n = 0;
}
