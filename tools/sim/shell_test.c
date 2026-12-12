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
  expect("help: no touch", !strcmp(SEND("help\r"), "help\r\nCommands: help info refresh\r\nch> "));

  expect("CRLF: LF ignored", !strcmp(SEND("info\r\n"),
         "info\r\nBoard: DipStick-FV2\r\nVersion: V9.99\r\nLcd:480x800\r\nch> "));
  expect("LF alone does not end a line", !strcmp(SEND("help\n"), "help"));
  expect("then CR does", !strcmp(SEND("\r"), "\r\nCommands: help info refresh\r\nch> "));
  expect("spaces around words", !strcmp(SEND("  refresh   off  \r"), "  refresh   off  \r\nch> "));

  expect("unknown command", !strcmp(SEND("capture\r"), "capture\r\ncapture?\r\nch> "));
  expect("unknown command, first word only", !strcmp(SEND("foo bar\r"), "foo bar\r\nfoo?\r\nch> "));
  expect("refresh with a wrong word", !strcmp(SEND("refresh x\r"), "refresh x\r\nusage: refresh {on|off}\r\nch> "));
  expect("refresh alone", !strcmp(SEND("refresh\r"), "refresh\r\nusage: refresh {on|off}\r\nch> "));
  expect("case matters", !strcmp(SEND("INFO\r"), "INFO\r\nINFO?\r\nch> "));

  expect("backspace erases", !strcmp(SEND("hx\binfo"), "hx\b \binfo"));
  expect("  and the line is fixed", !strcmp(SEND("\r"), "\r\nhinfo?\r\nch> "));
  expect("delete erases", !strcmp(SEND("infx\x7fo\r"),
         "infx\b \bo\r\nBoard: DipStick-FV2\r\nVersion: V9.99\r\nLcd:480x800\r\nch> "));
  expect("backspace on an empty line: nothing", !strcmp(SEND("\b\x7f"), ""));
  expect("other control characters dropped", !strcmp(SEND("he\x01\x1blp\r"), "help\r\nCommands: help info refresh\r\nch> "));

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

  puts(fails ? "FAILED" : "ALL PASSED");
  return fails != 0;
}
