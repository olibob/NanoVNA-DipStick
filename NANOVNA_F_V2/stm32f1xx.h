/*
 * DipStick for NanoVNA-F V2 Rev.C: the few names TinyUSB's stm32_fsdev driver wants from ST's
 * stm32f1xx.h. The Rev.C chip (GigaDevice, very likely a GD32F103VE) has the same USB device block
 * at the same addresses: registers at 0x40005C00, 512-byte packet memory at 0x40006000 read as
 * 16 bits per 32-bit word (GD32F10x User Manual Rev 2.7, chapter 23).
 * GPL v3 or later, like DipStick.
 *
 * The USB interrupt is the only one DipStick uses (usb.c). TinyUSB switches its two interrupt
 * lines off and on around the work it shares with the interrupt handler.
 */
#pragma once
#include <stdint.h>

typedef enum { USB_HP_CAN1_TX_IRQn = 19, USB_LP_CAN1_RX0_IRQn = 20 } IRQn_Type;
#define USB_BASE    0x40005C00UL
#define USB_PMAADDR 0x40006000UL

static inline void __DSB(void) { __asm volatile ("dsb 0xF" ::: "memory"); }
static inline void __ISB(void) { __asm volatile ("isb 0xF" ::: "memory"); }
#define NVIC_ISER ((volatile uint32_t *)0xE000E100UL)
#define NVIC_ICER ((volatile uint32_t *)0xE000E180UL)
static inline void NVIC_EnableIRQ(IRQn_Type n)  { NVIC_ISER[n >> 5] = 1u << (n & 31); }
static inline void NVIC_DisableIRQ(IRQn_Type n) { NVIC_ICER[n >> 5] = 1u << (n & 31); __DSB(); __ISB(); }
