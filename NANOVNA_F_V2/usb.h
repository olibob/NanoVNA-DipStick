/*
 * DipStick for NanoVNA-F V2 Rev.C: USB serial port. The USB interrupt queues events, usb_poll()
 * does the work. GPL v3 or later, like DipStick.
 */
#pragma once
void usb_init(void);   /* needs the 96 MHz clock (USB at 48 MHz) and time_init(); turns interrupts on */
void usb_poll(void);   /* call often: at least every few ms. Does nothing before usb_init() */
void usb_irq(void);    /* the USB interrupt handler (startup.c) */
