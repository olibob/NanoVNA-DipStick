/*
 * DipStick for NanoVNA-F V2 Rev.C: USB serial port on TinyUSB. What it receives goes to the command
 * reader (shell.c). GPL v3 or later, like DipStick.
 *
 * The USB interrupt (the only interrupt DipStick uses) just reads the USB block's flags and
 * queues events: a few microseconds. Everything else, answering requests and moving data, runs
 * in usb_poll(), from the main loop and the delays. Polling the flags as well was tried: the
 * USB block then lost a request that came right after the previous one (it answered the
 * computer but kept nothing), because the last one was still marked as unread.
 *
 * The board pulls D+ (PA12) up whenever the unit runs (see hw.c), so a computer sees a device as
 * soon as the cable goes in, long before this code starts, and may give up on it. usb_init() first
 * holds D+ low for a moment: the computer then sees the unit unplugged and plugged in again.
 * The USB clock (48 MHz = 96 MHz / 2) is chosen in hw_clock_init(): it can't change once on.
 */
#include <stdint.h>
#include "hw.h"
#include "usb.h"
#include "tusb.h"

#define RCC_APB1RSTR REG(0x40021010)
#define RCC_APB1ENR  REG(0x4002101C)
#define RCC_USB      (1u << 23)
#define SCB_ICSR     REG(0xE000ED04)
#define ICSR_PENDSTCLR (1u << 25)
#define ICSR_PENDSVCLR (1u << 27)
#define IWDG_KR      REG(0x40003000)
#define SEND_GIVEUP_MS 1000                /* shell_send(): no byte taken for this long, give up */

static uint8_t usb_on;    /* usb_init() has run */
static uint8_t usb_busy;  /* inside usb_poll(): a call from a delay further down does nothing */

void usb_init(void) {
  PIN_LO(GPIOA, 12); pin_mode(GPIOA, 12, PM_OUT2);   /* D+ low against the board's pull-up (about 2 mA) */
  delay_ms(10);
  pin_mode(GPIOA, 12, PM_IN);                        /* back to a floating input: the USB block drives it */
  RCC_APB1ENR |= RCC_USB;
  RCC_APB1RSTR |= RCC_USB;                           /* whatever was left in the USB block, start clean */
  RCC_APB1RSTR &= ~RCC_USB;
  tusb_init();                                       /* switches the USB interrupt lines on */
  usb_on = 1;
  /* The bootloader runs SysTick with its interrupt: one may still be pending (so may PendSV), and
     it would fire here with no handler. Clear both; SysTick no longer interrupts (hw.c). */
  SCB_ICSR = ICSR_PENDSTCLR | ICSR_PENDSVCLR;
  __asm volatile ("dsb\n isb");
  __asm volatile ("cpsie i");                        /* nothing else has its interrupt line on */
}

/* Interrupts 19 and 20 (startup.c). 19 only comes for kinds of transfer not used here */
void usb_irq(void) { tud_int_handler(0); }

void shell_out(const char *s, uint32_t n) { tud_cdc_write(s, n); }

/* For a capture's pixels (shell.c), called from the main loop. Waits for room, working the USB
   meanwhile, and gives up if the cable is out, the bus is suspended (what unplugging looks like
   here: there is no VBUS sensing) or nothing was taken for SEND_GIVEUP_MS. Giving up throws away
   what is queued, so a half frame doesn't come out later. */
int shell_send(const void *p, uint32_t n) {
  const uint8_t *b = p;
  uint32_t t = now_ms();
  while (n) {
    IWDG_KR = 0xAAAA;                                /* as delay_ms() does: a slow computer may take seconds */
    uint32_t k = tud_mounted() && !tud_suspended() ? tud_cdc_write(b, n) : 0;
    if (k) { b += k; n -= k; t = now_ms(); }
    else if (!tud_mounted() || tud_suspended() || now_ms() - t >= SEND_GIVEUP_MS) { tud_cdc_write_clear(); return 0; }
    else tud_cdc_write_flush();                      /* the buffer is full: make sure a packet is on its way */
    tud_task();
  }
  tud_cdc_write_flush();
  return 1;
}

/* Read a byte only when its reply surely fits, so nothing waits on the computer. If the computer
   stops reading, the send buffer stays full and what it sends next waits on its side. After
   capture, nothing more is read until the main loop has sent it. */
static void shell_poll(void) {
  for (int k = 0; k < 64 && !shell_capture_due() && tud_cdc_available() && tud_cdc_write_available() >= SHELL_ROOM; k++) {
    int32_t c = tud_cdc_read_char();
    if (c < 0) break;
    shell_char((uint8_t)c);
  }
  tud_cdc_write_flush();
}

void usb_poll(void) {
  if (!usb_on || usb_busy) return;
  usb_busy = 1;
  tud_task();                                        /* act on what the interrupt queued */
  shell_poll();
  usb_busy = 0;
}

/* TinyUSB's clock (only its delay helper uses it) */
uint32_t tusb_time_millis_api(void) { return now_ms(); }
