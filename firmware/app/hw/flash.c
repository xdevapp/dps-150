/* The firmware writes its own settings sector and, just before an update, the copy of the updater; nothing else. Above lie the
 * factory calibration and the bootloader marker: callers cannot pass an address, only an offset, and it is range-checked. */
#include "at32.h"
#include "board.h"
#include "device.h"
#include "flash_ops.h"
#include "update.h"
#include <string.h>

enum { SECTOR_LEN = 0x800 };
_Static_assert(SECTOR_ADDR % SECTOR_LEN == 0 && SECTOR_ADDR + SECTOR_LEN == (HAS_RANGES ? 0x0803F000u : 0x0803F800u), "sector");

bool hw_sector_program(uint32_t off, const uint8_t *d, uint32_t n)
{
    if (off & 1u || off > SECTOR_LEN || n > SECTOR_LEN - off) return false;
    const uint8_t *t = (const uint8_t *)(SECTOR_ADDR + off);
    for (uint32_t i = 0; i < n; i++) if (t[i] != 0xFF) return false;
    return flash_program(SECTOR_ADDR + off, d, n);
}

bool hw_sector_write(const uint8_t *d, uint32_t n) { return n <= SECTOR_LEN && flash_sector(SECTOR_ADDR, d, n); }

#if HAS_RANGES
bool hw_updater_known(void) { return false; }                       /* never tried on a 150P */
bool updater_store(void) { return false; }
#else
_Static_assert(UPDATER_ADDR + UPDATER_LEN == SECTOR_ADDR, "the updater ends where the settings begin");
extern const uint8_t updater_bin[], updater_end[];
__asm(".section .rodata.updater_bin, \"a\"\n.balign 4\n.global updater_bin, updater_end\nupdater_bin: .incbin \"updater.bin\"\nupdater_end:\n.previous");
bool hw_updater_known(void) { return true; }
bool updater_store(void)
{
    const uint32_t len = (uint32_t)(updater_end - updater_bin);
    if (len > UPDATER_LEN) return false;
    for (uint32_t o = 0; o < len; o += SECTOR_LEN) {
        const uint32_t n = len - o < SECTOR_LEN ? len - o : SECTOR_LEN;
        const uint8_t *to = (const uint8_t *)(UPDATER_ADDR + o);
        if (memcmp(to, updater_bin + o, n) && !flash_sector(UPDATER_ADDR + o, updater_bin + o, n)) return false;
    }
    return !memcmp((const uint8_t *)UPDATER_ADDR, updater_bin, len);
}
#endif

void updater_enter(void)
{
    (void)irq_lock();
    power_stage_off();
    SYST_CSR = 0;
    SCB_ICSR = BIT(25);
    for (uint32_t i = 0; i < 3; i++) { NVIC_ICER(i) = ~0u; NVIC_ICPR(i) = ~0u; }
    DMA1->ch1_ctrl = 0;                                             /* it writes into RAM, where the updater is going to be */
    updater_start();
}
