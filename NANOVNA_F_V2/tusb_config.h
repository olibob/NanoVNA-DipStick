/*
 * DipStick for NanoVNA-F V2 Rev.C: TinyUSB settings. One USB serial port (CDC-ACM), device only,
 * no RTOS, polled. GPL v3 or later, like DipStick.
 */
#pragma once
#define STM32F103xE                         /* picks the F1 USB block with 512 bytes of packet memory */
#define CFG_TUSB_MCU            OPT_MCU_STM32F1
#define CFG_TUSB_OS             OPT_OS_NONE
#define CFG_TUSB_RHPORT0_MODE   OPT_MODE_DEVICE
#define CFG_TUSB_DEBUG          0
/* Packet memory: on the Rev.C chip, buffers at USB address 256 and above are not safe (a test showed
   the USB block sometimes reading the word 256 bytes lower), although the manual says 512 bytes.
   TinyUSB lays it out as: endpoint table 64, control 2 x EP0, notifications 8, data 2 x EP. With
   16-byte control packets that ends at 232; usb_desc.c checks it. */
#define CFG_TUD_ENDPOINT0_SIZE  16
#define CFG_TUD_ENDPPOINT_MAX   3           /* (sic) endpoints 0, 1 (notifications) and 2 (data) */
#define CFG_TUD_CDC             1
#define CFG_TUD_CDC_RX_BUFSIZE  64
#define CFG_TUD_CDC_TX_BUFSIZE  256
#define CFG_TUD_CDC_EP_BUFSIZE  64
/* Never overwrite unsent bytes. By default TinyUSB does when the computer has not set DTR, which
   loses most of a screen capture; shell_send() gives up after a second without progress instead. */
#define CFG_TUD_CDC_TX_OVERWRITABLE_IF_NOT_CONNECTED 0
