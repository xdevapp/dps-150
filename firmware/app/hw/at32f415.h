/* The minimum TinyUSB needs in place of the MCU vendor headers. */
#ifndef AT32F415_SHIM_H
#define AT32F415_SHIM_H
#include "at32.h"
typedef enum { OTGFS1_IRQn = IRQ_OTGFS1 } IRQn_Type;
#define system_core_clock 144000000u
static inline void NVIC_EnableIRQ(IRQn_Type n) { irq_on(n); }
static inline void NVIC_DisableIRQ(IRQn_Type n) { NVIC_ICER((uint32_t)n >> 5) = 1u << (n & 31); __asm volatile("dsb\n isb"); }
#endif
