/* Jump into the factory USB bootloader without the HOME key. The addresses are valid for one bootloader build only,
 * so call bootloader_known() first. Sequence from opendps150 v0.2.1, bootloader.rs. */
#include "at32.h"
#include "board.h"
#include "config.h"

#if HAS_RANGES
bool bootloader_known(void) { return false; }                       /* the 150P has another build (0x2206E2CF): entry only with the M key */
#else
bool bootloader_known(void) { return crc32((const uint8_t *)0x08000000u, 0x7800) == 0x21695B05u; }
#endif

__attribute__((naked, noreturn)) static void jump(void)
{
    __asm volatile(
        ".syntax unified\n"
        "ldr r3, =0x08000000\n ldr r3, [r3]\n"
        "dsb\n isb\n msr msp, r3\n cpsie i\n"
        "ldr r3, =0x080014A9\n blx r3\n"                            /* SystemInit */
        "ldr r0, =0x08006188\n ldr r1, =0x20000000\n ldr r2, =0x01F4\n ldr r3, =0x080001AD\n blx r3\n"  /* .data */
        "movs r0, #0\n ldr r1, =0x200001F4\n ldr r2, =0x21BC\n ldr r3, =0x08000209\n blx r3\n"          /* .bss */
        "ldr r3, =0x08000575\n blx r3\n"                            /* C library init */
        "sub sp, #16\n movs r0, #0\n str r0, [sp, #4]\n"            /* stack frame of main */
        "movs r0, #3\n ldr r3, =0x080037C5\n blx r3\n"
        "ldr r3, =0x08003931\n blx r3\n"
        "ldr r3, =0x08002AC1\n blx r3\n"
        "ldr r3, =0x0800154D\n blx r3\n"
        "ldr r3, =0x080035ED\n bx r3\n"                             /* USB disk mode */
        ".ltorg\n");
}

void bootloader_enter(void)
{
    (void)irq_lock();
    SYST_CSR = 0;
    SCB_ICSR = BIT(25);
    for (uint32_t i = 0; i < 3; i++) { NVIC_ICER(i) = ~0u; NVIC_ICPR(i) = ~0u; }
    DMA1->ch1_ctrl = 0;                                             /* CRM has no reset for it */
    CRM->ahbrst = ~0u; CRM->apb2rst = ~0u; CRM->apb1rst = ~0u;      /* all peripherals as after power-on */
    CRM->ahbrst = 0; CRM->apb2rst = 0; CRM->apb1rst = 0;
    CRM->apb1en = 0; CRM->apb2en = 0; CRM->ahben = 0x14;
    SCB_VTOR = 0x08000000u;
    jump();
}
