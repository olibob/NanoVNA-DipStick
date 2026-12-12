/*
 * DipStick for NanoVNA-F V2 Rev.C: what the unit tells the computer about itself over USB.
 * One serial port (CDC-ACM). GPL v3 or later, like DipStick.
 *
 * ID 0483:5740, the one the stock firmware uses, so vnamirror.com lists the unit without a
 * shift-click. The serial number is the chip's own unique ID, so a Mac always gives the port
 * the same name (/dev/cu.usbmodem<serial>), whatever socket it is plugged into.
 */
#include <stdint.h>
#include "tusb.h"

#define USB_VID 0x0483
#define USB_PID 0x5740
#define UID_BASE 0x1FFFF7E8u               /* 96-bit unique device ID (GD32F10x User Manual 1.5.2) */

enum { STR_LANG, STR_MAKER, STR_PRODUCT, STR_SERIAL, STR_CDC };
enum { ITF_CDC, ITF_CDC_DATA, ITF_COUNT };
#define NOTIF_SIZE 8
/* Every packet buffer must end below USB address 256 (see tusb_config.h) */
_Static_assert(8 * 8 + 2 * CFG_TUD_ENDPOINT0_SIZE + NOTIF_SIZE + 2 * CFG_TUD_CDC_EP_BUFSIZE <= 256,
               "USB packet buffers would reach address 256");
#define EP_NOTIF 0x81
#define EP_OUT   0x02
#define EP_IN    0x82

static const tusb_desc_device_t dev_desc = {
  .bLength = sizeof(tusb_desc_device_t),
  .bDescriptorType = TUSB_DESC_DEVICE,
  .bcdUSB = 0x0200,
  .bDeviceClass = TUSB_CLASS_MISC,          /* the serial port is two interfaces tied together (IAD) */
  .bDeviceSubClass = MISC_SUBCLASS_COMMON,
  .bDeviceProtocol = MISC_PROTOCOL_IAD,
  .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
  .idVendor = USB_VID,
  .idProduct = USB_PID,
  .bcdDevice = 0x0100,
  .iManufacturer = STR_MAKER,
  .iProduct = STR_PRODUCT,
  .iSerialNumber = STR_SERIAL,
  .bNumConfigurations = 1,
};
uint8_t const *tud_descriptor_device_cb(void) { return (uint8_t const *)&dev_desc; }

#define CONFIG_LEN (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN)
static const uint8_t config_desc[] = {
  TUD_CONFIG_DESCRIPTOR(1, ITF_COUNT, 0, CONFIG_LEN, 0, 100),
  TUD_CDC_DESCRIPTOR(ITF_CDC, STR_CDC, EP_NOTIF, NOTIF_SIZE, EP_OUT, EP_IN, CFG_TUD_CDC_EP_BUFSIZE),
};
uint8_t const *tud_descriptor_configuration_cb(uint8_t index) { (void)index; return config_desc; }

static const char *const strings[] = {
  [STR_MAKER] = "DipStick",
  [STR_PRODUCT] = "DipStick-FV2",
  [STR_CDC] = "DipStick serial",
};

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
  static uint16_t d[1 + 24];                 /* header, then up to 24 UTF-16 characters */
  unsigned n = 0;
  (void)langid;
  if (index == STR_LANG) {
    d[1] = 0x0409;                           /* English (US) */
    n = 1;
  } else if (index == STR_SERIAL) {
    for (unsigned i = 0; i < 24; i++) {      /* 12 bytes as 24 hex digits */
      uint8_t v = ((const volatile uint8_t *)UID_BASE)[i / 2];
      v = (i & 1) ? (v & 15) : (v >> 4);
      d[1 + n++] = (uint16_t)(v < 10 ? '0' + v : 'A' + v - 10);
    }
  } else if (index < sizeof strings / sizeof strings[0] && strings[index]) {
    for (const char *s = strings[index]; *s && n < 24; s++) d[1 + n++] = (uint8_t)*s;
  } else {
    return NULL;
  }
  d[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * n + 2));
  return d;
}
