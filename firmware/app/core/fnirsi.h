/* The factory USB protocol (binary frames), beside SCPI on the same port, so that programs written for the factory
 * firmware work. A frame starts with 0xF1, a byte that no SCPI line contains. Unlike in the factory firmware, an open session
 * does not lock the keys, and requests are answered without a session too. Registers E8 to ED are this firmware's own.
 * Reference: docs/pc/fnirsi-protocol.md. */
#ifndef FNIRSI_H
#define FNIRSI_H
#include "device.h"

#define RUN_LEN 14
#define CHARGE_LEN 20

typedef struct {
    void (*send)(const uint8_t *p, uint32_t n, bool must);  /* must = false: may be dropped if the PC does not read */
    uint8_t buf[56], n;
    uint32_t byte_at;                       /* time of the last byte: a frame that stops half-way does not swallow the text after it */
    bool session, metering;
    bool own;                               /* the program in this session knows the registers E8 to ED */
    uint8_t on, fault, cv;                  /* last values sent */
    uint8_t run[RUN_LEN], charge[CHARGE_LEN];
    uint32_t tick;
} fnirsi_t;

void fnirsi_init(fnirsi_t *f, void (*send)(const uint8_t *p, uint32_t n, bool must));
/* One byte from the PC. true: it belongs to a frame; false: it is SCPI text. */
bool fnirsi_feed(fnirsi_t *f, device_t *d, uint8_t c, uint32_t now);
/* The answer to a request for the updater, once it is known. */
void fnirsi_update_reply(const fnirsi_t *f, uint8_t status);
enum { UPDATER_READY, UPDATER_BUSY, UPDATER_FAILED, UPDATER_NONE };
/* Readings every 0.5 s and state changes while a session is open. port: a program has the port open. */
void fnirsi_poll(fnirsi_t *f, const device_t *d, bool port, uint32_t now);
#endif
