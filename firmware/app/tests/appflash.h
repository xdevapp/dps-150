/* The application area for core/update.c on the PC. fail: this many writes succeed, then one fails; -1: never. */
#include "update.h"
#include <string.h>
static uint8_t app_rom[APP_ROOM]; static int app_fail = -1, app_guards, app_writes;
const uint8_t *hw_app(uint32_t off) { return app_rom + off; }
bool hw_app_write(uint32_t off, const uint8_t *d, uint32_t n)
{
    if (off % UPD_SECTOR || off >= APP_ROOM || n > UPD_SECTOR) return false;
    app_writes++;
    memset(app_rom + off, 0xFF, UPD_SECTOR);
    if (app_fail >= 0 && !app_fail--) return false;
    memcpy(app_rom + off, d, n);
    return true;
}
bool hw_app_guard(void) { app_guards++; memset(app_rom, 0xFF, UPD_SECTOR); return true; }
