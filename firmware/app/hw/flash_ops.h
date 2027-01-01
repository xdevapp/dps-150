/* Erasing and programming one sector, and the start of the updater. Shared by the firmware and the updater; each caller checks the address. */
#ifndef FLASH_OPS_H
#define FLASH_OPS_H
#include <stdbool.h>
#include <stdint.h>
bool flash_program(uint32_t addr, const uint8_t *d, uint32_t n);    /* into erased space */
bool flash_sector(uint32_t addr, const uint8_t *d, uint32_t n);     /* erase, program, compare */
/* Copies the updater from UPDATER_ADDR into RAM and starts it. Position-independent, 64 bytes at most: the updater also
 * writes this very code into the first sector of the application for the time of an update. */
void updater_start(void) __attribute__((noreturn));
#endif
