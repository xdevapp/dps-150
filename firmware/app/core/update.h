/* Installing a firmware image over the serial port. This code runs from RAM inside the updater (hw/updater), because it
 * erases the application it came from; the PC runs the same code behind tests/sim.c. Stop-and-wait, little-endian:
 *   PC:     A5 command arg(u32) len(u16) data[len] crc32(everything before)
 *   device: 5A command status value(u32) crc32(everything before)
 * Nothing is erased before the first sector of the image has been checked. That sector is kept in RAM and written last;
 * until then its place holds a small program that starts the updater again after a power loss. */
#ifndef UPDATE_H
#define UPDATE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "model.h"

#define APP_ADDR 0x08007800u
#define UPDATER_ADDR 0x0803B000u            /* the copy of the updater for the time of an update; the application ends below it */
#define UPDATER_LEN 0x4000u
#define APP_ROOM (UPDATER_ADDR - APP_ADDR)
#define UPD_SECTOR 0x800u
#if HAS_RANGES
#define IMAGE_MAGIC 0x50353144u             /* "D15P": another board, its image must not get into a DPS-150 */
#else
#define IMAGE_MAGIC 0x30353144u             /* "D150" */
#endif
#define IMAGE_MAGIC_AT 7                    /* reserved words of the vector table: the magic, the address of the version string */

enum { UPD_HELLO = 1, UPD_BEGIN, UPD_DATA, UPD_END };
enum { UPD_OK, UPD_BAD_FRAME, UPD_BAD_ORDER, UPD_BAD_IMAGE, UPD_BAD_FLASH };

typedef struct {
    void (*send)(const uint8_t *p, uint32_t n);
    uint32_t n, byte_at, size, crc, next;   /* next: how much of the image has been taken */
    bool begun, done;                       /* done: the new image is complete, restart */
    uint8_t buf[8 + UPD_SECTOR + 4], first[UPD_SECTOR];
} update_t;

void update_init(update_t *u, void (*send)(const uint8_t *p, uint32_t n));
void update_feed(update_t *u, uint8_t c, uint32_t now);

/* Implemented by hw/updater (on a PC: by the test). off: multiple of UPD_SECTOR inside APP_ROOM. */
bool hw_app_write(uint32_t off, const uint8_t *d, uint32_t n);      /* erase the sector, write, compare */
bool hw_app_guard(void);                                            /* first sector: the program that starts the updater */
const uint8_t *hw_app(uint32_t off);
#endif
