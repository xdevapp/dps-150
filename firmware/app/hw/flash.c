/* Writes this firmware's sector SECTOR_ADDR and nothing else. Above it lie the factory calibration
 * and the bootloader marker: callers cannot pass an address, only an offset, and it is range-checked.
 * The core is halted while the sector is being erased. Sequence from opendps150 v0.2.1. */
#include "at32.h"
#include "device.h"
#include <string.h>

enum { SECTOR_LEN = 0x800 };
enum { OBF = BIT(0), PRGMERR = BIT(2), EPPERR = BIT(4), ODF = BIT(5) };         /* STS */
enum { FPRGM = BIT(0), SECERS = BIT(1), ERSTR = BIT(6), OPLK = BIT(7) };        /* CTRL */
_Static_assert(SECTOR_ADDR % SECTOR_LEN == 0 && SECTOR_ADDR + SECTOR_LEN == (HAS_RANGES ? 0x0803F000u : 0x0803F800u), "sector");

static bool idle(void)
{
    while (FLASH_STS & OBF) { }
    uint32_t s = FLASH_STS;
    FLASH_STS = PRGMERR | EPPERR | ODF;
    return !(s & (PRGMERR | EPPERR));
}
static void unlock(void) { if (FLASH_CTRL & OPLK) { FLASH_UNLOCK = 0x45670123u; FLASH_UNLOCK = 0xCDEF89ABu; } }
static void lock(void) { FLASH_CTRL = OPLK; }

static bool program(uint32_t off, const uint8_t *d, uint32_t n)
{
    bool ok = idle();
    for (uint32_t i = 0; ok && i < n; i += 2) {
        FLASH_CTRL = FPRGM;
        *(volatile uint16_t *)(SECTOR_ADDR + off + i) = (uint16_t)(d[i] | (i + 1 < n ? d[i + 1] : 0xFFu) << 8);
        ok = idle();
    }
    return ok;
}

bool hw_sector_program(uint32_t off, const uint8_t *d, uint32_t n)
{
    if (off & 1u || off > SECTOR_LEN || n > SECTOR_LEN - off) return false;
    const uint8_t *t = (const uint8_t *)(SECTOR_ADDR + off);
    for (uint32_t i = 0; i < n; i++) if (t[i] != 0xFF) return false;
    unlock();
    bool ok = program(off, d, n);
    lock();
    return ok && !memcmp(t, d, n);
}

bool hw_sector_write(const uint8_t *d, uint32_t n)
{
    if (n > SECTOR_LEN) return false;
    unlock();
    bool ok = idle();
    if (ok) {
        FLASH_CTRL = SECERS;
        FLASH_ADDR = SECTOR_ADDR;
        FLASH_CTRL = SECERS | ERSTR;
        ok = idle();
        ok = ok && program(0, d, n);
    }
    lock();
    return ok && !memcmp((const uint8_t *)SECTOR_ADDR, d, n);
}
