/* Flash controller. The core is halted while a sector is being erased. Sequence from opendps150 v0.2.1. */
#include "at32.h"
#include "flash_ops.h"
#include "update.h"
#include <string.h>

enum { OBF = BIT(0), PRGMERR = BIT(2), EPPERR = BIT(4), ODF = BIT(5) };         /* STS */
enum { FPRGM = BIT(0), SECERS = BIT(1), ERSTR = BIT(6), OPLK = BIT(7) };        /* CTRL */

static bool idle(void)
{
    while (FLASH_STS & OBF) { }
    uint32_t s = FLASH_STS;
    FLASH_STS = PRGMERR | EPPERR | ODF;
    return !(s & (PRGMERR | EPPERR));
}
static void unlock(void) { if (FLASH_CTRL & OPLK) { FLASH_UNLOCK = 0x45670123u; FLASH_UNLOCK = 0xCDEF89ABu; } }
static void lock(void) { FLASH_CTRL = OPLK; }

static bool program(uint32_t addr, const uint8_t *d, uint32_t n)
{
    bool ok = idle();
    for (uint32_t i = 0; ok && i < n; i += 2) {
        FLASH_CTRL = FPRGM;
        *(volatile uint16_t *)(addr + i) = (uint16_t)(d[i] | (i + 1 < n ? d[i + 1] : 0xFFu) << 8);
        ok = idle();
    }
    return ok;
}

bool flash_program(uint32_t addr, const uint8_t *d, uint32_t n)
{
    unlock();
    bool ok = program(addr, d, n);
    lock();
    return ok && !memcmp((const uint8_t *)addr, d, n);
}

bool flash_sector(uint32_t addr, const uint8_t *d, uint32_t n)
{
    unlock();
    bool ok = idle();
    if (ok) {
        FLASH_CTRL = SECERS;
        FLASH_ADDR = addr;
        FLASH_CTRL = SECERS | ERSTR;
        ok = idle();
        ok = ok && program(addr, d, n);
    }
    lock();
    return ok && !memcmp((const uint8_t *)addr, d, n);
}

_Static_assert(UPDATER_ADDR == 0x0803B000u && UPDATER_LEN == 0x4000u, "the numbers in updater_start");
__attribute__((naked, noreturn, aligned(4))) void updater_start(void)
{
    __asm volatile(
        ".syntax unified\n"
        "cpsid i\n"
        "ldr r0, =0x0803B000\n ldr r1, =0x20000000\n ldr r2, =0x4000\n"
        "1: ldr r3, [r0], #4\n str r3, [r1], #4\n subs r2, #4\n bne 1b\n"
        "dsb\n isb\n"
        "ldr r1, =0x20000000\n ldr r0, [r1]\n msr msp, r0\n ldr r0, [r1, #4]\n bx r0\n"
        ".ltorg\n");
}
