#include "at32.h"
#include "board.h"
#include "device.h"
#include "update.h"
#include <string.h>

extern uint32_t _estack, _sdata, _edata, _sidata, _sbss, _ebss;
int main(void);
void Reset_Handler(void), Fault_Handler(void), SysTick_Handler(void), EXINT15_10_Handler(void), DMA1_CH1_Handler(void), TMR9_Handler(void), EXINT0_Handler(void), EXINT1_Handler(void), EXINT9_5_Handler(void), OTGFS1_Handler(void);

/* Fault or unexpected interrupt: power lines to the safe state, then halt. */
void Fault_Handler(void)
{
    (void)irq_lock();
    power_stage_off();
    for (;;) { }
}

static const char version[] = FW_VERSION;    /* a PC program reads it from the file */
#define F Fault_Handler
#define F4 F, F, F, F
#define F16 F4, F4, F4, F4
__attribute__((section(".vectors"), used)) static void (*const vectors[16 + 76])(void) = {
    (void (*)(void))&_estack, Reset_Handler, F, F, F, F, F, (void (*)(void))IMAGE_MAGIC, (void (*)(void))version, 0, 0, F, F, 0, F, SysTick_Handler,
#if HAS_RANGES
    F4, F, F, EXINT0_Handler, EXINT1_Handler, F, F, F, DMA1_CH1_Handler,    /* 0..11 */
    F4, F4, F, F, F, EXINT9_5_Handler, TMR9_Handler,    /* 12..24 */
#else
    F4, F4, F, F, F, DMA1_CH1_Handler,                  /* 0..11 */
    F4, F4, F4, TMR9_Handler,                           /* 12..24 */
#endif
    F, F, F, F4, F4, F4,                                /* 25..39 */
    EXINT15_10_Handler,                                 /* 40 */
    F, F, F, F4, F16, F,F,F,                            /* 41..66 */
    OTGFS1_Handler,                                     /* 67 */
    F4, F4,                                             /* 68..75 */
};

__attribute__((naked, noreturn)) void Reset_Handler(void)
{
    __asm volatile("cpsid i\n ldr r0, =_estack\n msr msp, r0\n b start_c");
}

__attribute__((used, noreturn)) static void start_c(void)
{
    power_stage_off();
    /* the bootloader may have left interrupts enabled */
    SYST_CSR = 0;
    SCB_ICSR = BIT(25);
    for (uint32_t i = 0; i < 3; i++) { NVIC_ICER(i) = ~0u; NVIC_ICPR(i) = ~0u; }
    SCB_VTOR = (uint32_t)vectors;
    for (uint32_t *d = &_sdata, *s = &_sidata; d < &_edata; ) *d++ = *s++;
    for (uint32_t *d = &_sbss; d < &_ebss; ) *d++ = 0;
    __asm volatile("dsb\n isb");
    clock_init();
    __asm volatile("cpsie i");
    main();
    for (;;) { }
}
