/*
 * PC test for the NanoVNA-F V2 Rev.C command reader (NANOVNA_F_V2/shell.c). Run from tools/sim:
 *   gcc -O1 -w -I../../NANOVNA_F_V2 -o shell_test shell_test.c && ./shell_test
 * It must end with ALL PASSED.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "usb.h"

#define DT_FV2_VERSION "V9.99"              /* dipstick.c gets the real one from dt_ui.c */

static char out[4096];
static uint32_t out_n, most;               /* most: the longest reply to one byte */
void shell_out(const char *s, uint32_t n) {
  if (out_n + n < sizeof out) { memcpy(out + out_n, s, n); out_n += n; }
}

/* What capture needs from dipstick.c and dt_gfx.c: a stand-in renderer that draws each row in its
   own colour (row + 1, so row 0 isn't black; row 500 white, 0xFFFF), in bands of 16 rows. The F V2 build of dt_sim.c checks
   captures against the real screens. */
#define DT_H 480
#define DT_DW 480
#define DT_DH 720
#define SPI_BUFFER_SIZE (480 * 16)
static uint16_t spi_buffer[SPI_BUFFER_SIZE];
typedef void (*dt_flush_t)(int y, int h, const uint16_t *buf);
static int drawn = 1;                      /* 0: no display list yet */
static void dt_gfx_render(int y0, int y1, uint16_t *buf, int buf_pixels, dt_flush_t flush) {
  if (!drawn) return;
  int bh = buf_pixels / DT_DW;
  for (int y = 0; y < DT_DH; y += bh) {
    for (int i = 0; i < DT_DW * bh; i++) buf[i] = y + i / DT_DW == 500 ? 0xFFFF : (uint16_t)(y + i / DT_DW + 1);
    flush(y, bh, buf);
  }
}
static uint8_t cap[800 * 480 * 2 + 64];
static uint32_t cap_n, cap_limit = sizeof cap, sends;
int shell_send(const void *p, uint32_t n) {
  sends++;
  if (cap_n + n > cap_limit) return 0;     /* the computer stopped taking it */
  memcpy(cap + cap_n, p, n); cap_n += n;
  return 1;
}
static uint16_t cap_px(int x, int y) { const uint8_t *b = cap + (y * 480 + x) * 2; return (uint16_t)(b[0] | b[1] << 8); }

#include "shell.c"

static int fails;
static void expect(const char *name, int ok) {
  printf("%s %s\n", ok ? "pass" : "FAIL", name);
  if (!ok) fails++;
}

/* Send bytes as the computer would; returns what came back */
static const char *send(const char *s, size_t n) {
  out_n = 0;
  for (size_t i = 0; i < n; i++) {
    uint32_t before = out_n;
    shell_char((uint8_t)s[i]);
    if (out_n - before > most) most = out_n - before;
  }
  out[out_n] = 0;
  return out;
}
#define SEND(s) send(s, sizeof s - 1)

int main(void) {
  /* What vnamirror.com sends on connect: a lone CR (its V2-protocol probe), refresh off, info, help */
  expect("bare CR: new line and prompt", !strcmp(SEND("\r"), "\r\nch> "));
  expect("refresh off: echo, prompt", !strcmp(SEND("refresh off\r"), "refresh off\r\nch> "));
  expect("refresh on: echo, prompt", !strcmp(SEND("refresh on\r"), "refresh on\r\nch> "));
  expect("info", !strcmp(SEND("info\r"),
         "info\r\nBoard: DipStick-FV2\r\nVersion: V9.99\r\nLcd:480x800\r\nch> "));
  expect("help: capture, no touch", !strcmp(SEND("help\r"), "help\r\nCommands: capture help info refresh\r\nch> "));

  expect("CRLF: LF ignored", !strcmp(SEND("info\r\n"),
         "info\r\nBoard: DipStick-FV2\r\nVersion: V9.99\r\nLcd:480x800\r\nch> "));
  expect("LF alone does not end a line", !strcmp(SEND("help\n"), "help"));
  expect("then CR does", !strcmp(SEND("\r"), "\r\nCommands: capture help info refresh\r\nch> "));
  expect("spaces around words", !strcmp(SEND("  refresh   off  \r"), "  refresh   off  \r\nch> "));

  expect("unknown command", !strcmp(SEND("scan\r"), "scan\r\nscan?\r\nch> "));
  expect("unknown command, first word only", !strcmp(SEND("foo bar\r"), "foo bar\r\nfoo?\r\nch> "));
  expect("refresh with a wrong word", !strcmp(SEND("refresh x\r"), "refresh x\r\nusage: refresh {on|off}\r\nch> "));
  expect("refresh alone", !strcmp(SEND("refresh\r"), "refresh\r\nusage: refresh {on|off}\r\nch> "));
  expect("case matters", !strcmp(SEND("INFO\r"), "INFO\r\nINFO?\r\nch> "));

  expect("backspace erases", !strcmp(SEND("hx\binfo"), "hx\b \binfo"));
  expect("  and the line is fixed", !strcmp(SEND("\r"), "\r\nhinfo?\r\nch> "));
  expect("delete erases", !strcmp(SEND("infx\x7fo\r"),
         "infx\b \bo\r\nBoard: DipStick-FV2\r\nVersion: V9.99\r\nLcd:480x800\r\nch> "));
  expect("backspace on an empty line: nothing", !strcmp(SEND("\b\x7f"), ""));
  expect("other control characters dropped", !strcmp(SEND("he\x01\x1blp\r"), "help\r\nCommands: capture help info refresh\r\nch> "));

  char lng[80];
  memset(lng, 'a', sizeof lng);
  send(lng, sizeof lng);
  expect("overlong line: only the first 31 characters echoed", out_n == SH_LINE - 1);
  SEND("\b");
  expect("backspace works at the limit", !strcmp(out, "\b \b"));
  SEND("b\r");
  char want[80];
  snprintf(want, sizeof want, "b\r\n%.30sb?\r\nch> ", lng);
  expect("overlong line: kept start runs", !strcmp(out, want));
  expect("next line is clean", !strcmp(SEND("info\r"),
         "info\r\nBoard: DipStick-FV2\r\nVersion: V9.99\r\nLcd:480x800\r\nch> "));

  /* the longest reply possible: a full-length unknown word */
  memset(lng, 'z', SH_LINE - 1);
  lng[SH_LINE - 1] = '\r';
  send(lng, SH_LINE);
  printf("longest reply to one byte: %u (SHELL_ROOM %d)\n", most, SHELL_ROOM);
  expect("every reply fits in SHELL_ROOM", most <= SHELL_ROOM);

  /* capture: the echo now, the pixels and the prompt when the main loop calls shell_capture() */
  expect("capture: echo only, no prompt yet", !strcmp(SEND("capture\r"), "capture\r\n") && shell_capture_due());
  cap_n = 0; shell_capture();
  expect("capture: 480 x 800 x 2 bytes, then the prompt", cap_n == 768000 + 4 && !memcmp(cap + 768000, "ch> ", 4));
  { int ok = 1;
    for (int y = 0; y < 800 && ok; y++)
      for (int x = 0; x < 480 && ok; x++) {
        int want = y < 40 ? 1 : y < 760 ? (y == 540 ? 0xFFFF : y - 40 + 1) : 720;   /* margins: the first row's and the last row's colour */
        want = sh_no_ff((uint16_t)want);                       /* 0xFF bytes become 0xFE */
        if (cap_px(x, y) != want) { ok = 0; printf("  pixel %d,%d is %d, want %d\n", x, y, cap_px(x, y), want); }
      }
    expect("capture: UI rows in order, 40-row margins in the edge colours", ok); }
  expect("capture: white sent as 0xFEFE", cap_px(0, 540) == 0xFEFE && cap_px(0, 40 + 254) == 254);
  expect("capture: no 0xFF byte in the frame", !memchr(cap, 0xFF, 768000));
  expect("capture: done, input taken again", !shell_capture_due() && !strcmp(SEND("info\r"),
         "info\r\nBoard: DipStick-FV2\r\nVersion: V9.99\r\nLcd:480x800\r\nch> "));
  expect("capture with arguments is still capture", !strcmp(SEND("capture 1\r"), "capture 1\r\n") && shell_capture_due());
  cap_n = 0; shell_capture();
  expect("  and sends the same", cap_n == 768000 + 4);

  drawn = 0; SEND("capture\r"); cap_n = 0; shell_capture(); drawn = 1;
  expect("capture before anything was drawn: a black frame and the prompt",
         cap_n == 768000 + 4 && cap_px(0, 0) == 0 && cap_px(479, 799) == 0 && !memcmp(cap + 768000, "ch> ", 4));

  /* the top margin goes in 600 sends of 64 bytes, then a send a band: the 5th band (to 99840 + 15360) fails */
  SEND("capture\r"); cap_n = 0; cap_limit = 100000; sends = 0; shell_capture(); cap_limit = sizeof cap;
  expect("computer stops reading: no more sending tried, no prompt", cap_n < 100000 && sends == 600 + 5);
  expect("  and the next line works", !shell_capture_due() && !strcmp(SEND("help\r"),
         "help\r\nCommands: capture help info refresh\r\nch> "));

  puts(fails ? "FAILED" : "ALL PASSED");
  return fails != 0;
}
