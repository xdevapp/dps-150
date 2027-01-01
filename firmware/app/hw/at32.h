/* AT32F415 registers, only the ones used. Addresses and offsets follow the at32f4xx-pac 0.4.0 register description. */
#ifndef AT32_H
#define AT32_H
#include <stddef.h>
#include <stdint.h>
#define REG(a) (*(volatile uint32_t *)(a))
#define BIT(n) (1u << (n))

typedef struct { volatile uint32_t cfglr, cfghr, idt, odt, scr, clr, wpr; } gpio_t;
#define GPIOA ((gpio_t *)0x40010800u)
#define GPIOB ((gpio_t *)0x40010C00u)
#define GPIOC ((gpio_t *)0x40011000u)
#define GPIOF ((gpio_t *)0x40011C00u)

typedef struct { volatile uint32_t ctrl, cfg, clkint, apb2rst, apb1rst, ahben, apb2en, apb1en, bpdc, ctrlsts, ahbrst, pll, misc1, r0[8], misc2; } crm_t;
#define CRM ((crm_t *)0x40021000u)
_Static_assert(offsetof(crm_t, misc2) == 0x54, "crm");

typedef struct { volatile uint32_t evtout, remap, exintc[4], r0, remap2, remap3, remap4, remap5, remap6, remap7, remap8; } iomux_t;
#define IOMUX ((iomux_t *)0x40010000u)
_Static_assert(offsetof(iomux_t, remap7) == 0x30, "iomux");

typedef struct { volatile uint32_t inten, evten, polcfg1, polcfg2, swtrg, intsts; } exint_t;
#define EXINT ((exint_t *)0x40010400u)

typedef struct { volatile uint32_t ctrl1, ctrl2, stctrl, iden, ists, swevt, cm1, cm2, cctrl, cval, div, pr, rpr, c1dt, c2dt, c3dt, c4dt, brk; } tmr_t;
#define TMR1 ((tmr_t *)0x40012C00u)
#define TMR2 ((tmr_t *)0x40000000u)
#define TMR9 ((tmr_t *)0x40014C00u)
#define TMR10 ((tmr_t *)0x40015000u)
#define TMR4 ((tmr_t *)0x40000800u)
#define TMR11 ((tmr_t *)0x40015400u)
#define TMR5 ((tmr_t *)0x40000C00u)
_Static_assert(offsetof(tmr_t, c1dt) == 0x34 && offsetof(tmr_t, brk) == 0x44, "tmr");

typedef struct { volatile uint32_t sts, ctrl1, ctrl2, spt1, spt2, pcdto[4], vmb[2], osq1, osq2, osq3, psq, pdt[4], odt; } adc_t;
#define ADC1 ((adc_t *)0x40012400u)
_Static_assert(offsetof(adc_t, odt) == 0x4C && offsetof(adc_t, osq1) == 0x2C, "adc");

typedef struct { volatile uint32_t sts, clr, ch1_ctrl, ch1_dtcnt, ch1_paddr, ch1_maddr; } dma_t;
#define DMA1 ((dma_t *)0x40020000u)

typedef struct { volatile uint32_t ctrl1, ctrl2, sts, dt; } spi_t;
#define SPI1 ((spi_t *)0x40013000u)

#define FLASH_PSR REG(0x40022000u)
#define FLASH_UNLOCK REG(0x40022004u)
#define FLASH_STS REG(0x4002200Cu)
#define FLASH_CTRL REG(0x40022010u)
#define FLASH_ADDR REG(0x40022014u)
#define UID ((const uint32_t *)0x1FFFF7E8u)

/* Cortex-M4 core */
#define SYST_CSR REG(0xE000E010u)
#define SYST_RVR REG(0xE000E014u)
#define SYST_CVR REG(0xE000E018u)
#define SCB_ICSR REG(0xE000ED04u)
#define SCB_AIRCR REG(0xE000ED0Cu)
#define SCB_VTOR REG(0xE000ED08u)
#define NVIC_ISER(n) REG(0xE000E100u + 4u * (n))
#define NVIC_ICER(n) REG(0xE000E180u + 4u * (n))
#define NVIC_ICPR(n) REG(0xE000E280u + 4u * (n))
enum { IRQ_EXINT0 = 6, IRQ_EXINT1 = 7, IRQ_EXINT9_5 = 23, IRQ_DMA1_CH1 = 11, IRQ_TMR9 = 24, IRQ_EXINT15_10 = 40, IRQ_OTGFS1 = 67 };
static inline void irq_on(uint32_t n) { NVIC_ISER(n >> 5) = 1u << (n & 31); }
static inline void irq_priority(uint32_t n, uint8_t p) { *(volatile uint8_t *)(0xE000E400u + n) = p; }
static inline uint32_t irq_lock(void) { uint32_t p; __asm volatile("mrs %0, primask\n cpsid i" : "=r"(p) : : "memory"); return p; }
static inline void irq_unlock(uint32_t p) { __asm volatile("msr primask, %0" : : "r"(p) : "memory"); }
#endif
