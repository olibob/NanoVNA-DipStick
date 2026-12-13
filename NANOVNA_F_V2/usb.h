/*
 * DipStick for NanoVNA-F V2 Rev.C: USB serial port. The USB interrupt queues events, usb_poll()
 * does the work. GPL v3 or later, like DipStick.
 */
#pragma once
void usb_init(void);   /* needs the 96 MHz clock (USB at 48 MHz) and time_init(); turns interrupts on */
void usb_poll(void);   /* call often: at least every few ms. Does nothing before usb_init() */
void usb_irq(void);    /* the USB interrupt handler (startup.c) */

/* The command reader (shell.c). usb_poll() passes it a received byte only while the send buffer
   has SHELL_ROOM bytes free: more than the longest reply to one byte (tools/sim/shell_test.c checks) */
#define SHELL_ROOM 64
void shell_char(uint8_t c);
void shell_out(const char *s, uint32_t n);   /* usb.c: queue for sending */
int shell_send(const void *p, uint32_t n);   /* usb.c: queue, waiting for room; 0 if it had to give up */
int shell_capture_due(void);                 /* a capture was typed: no more input until it is sent */
void shell_capture(void);                    /* send it: from the main loop only (it uses spi_buffer) */
