/*
 * DipStick for NanoVNA-F V2 Rev.C: the command reader on the USB serial port. GPL v3 or later,
 * like DipStick.
 *
 * It answers like NanoVNA-D's shell, which is what vnamirror.com expects: each typed character is
 * echoed, Enter (CR) gives "\r\n", then the reply, then the "ch> " prompt. LF is ignored, so CR
 * and CRLF both end a line. Backspace or Delete erases the last character on the terminal too. A
 * line too long for the buffer keeps its start; the rest is dropped without echo. An unknown
 * command gets "name?".
 *
 * dipstick.c includes this file after dt_ui.c, for DT_FV2_VERSION. usb.c feeds it one byte at a
 * time, and only while the USB send buffer has SHELL_ROOM bytes free, so shell_out() never has to
 * wait or drop. tools/sim/shell_test.c tests it on a PC.
 */
#define SH_LINE 32                          /* longest line kept, plus its end */

static char sh_line[SH_LINE];
static uint8_t sh_len;

static void sh_puts(const char *s) { shell_out(s, (uint32_t)strlen(s)); }

static void sh_run(char *cmd) {
  while (*cmd == ' ') cmd++;
  char *arg = cmd;
  while (*arg && *arg != ' ') arg++;
  if (*arg) *arg++ = 0;
  while (*arg == ' ') arg++;
  char *end = arg + strlen(arg);
  while (end > arg && end[-1] == ' ') *--end = 0;

  if (!*cmd) return;                        /* an empty line: just a new prompt */
  if (!strcmp(cmd, "help")) sh_puts("Commands: help info refresh\r\n");
  else if (!strcmp(cmd, "info"))            /* vnamirror.com reads the Board: and Lcd: lines */
    sh_puts("Board: DipStick-FV2\r\nVersion: " DT_FV2_VERSION "\r\nLcd:480x800\r\n");
  else if (!strcmp(cmd, "refresh")) {       /* accepted for vnamirror.com; the screen is sent only by capture */
    if (strcmp(arg, "on") && strcmp(arg, "off")) sh_puts("usage: refresh {on|off}\r\n");
  } else { sh_puts(cmd); sh_puts("?\r\n"); }
}

void shell_char(uint8_t c) {
  if (c == 0x08 || c == 0x7F) {             /* Backspace, Delete */
    if (sh_len) { sh_len--; shell_out("\b \b", 3); }
  } else if (c == '\r') {
    sh_line[sh_len] = 0;
    sh_len = 0;
    sh_puts("\r\n");
    sh_run(sh_line);
    sh_puts("ch> ");
  } else if (c >= ' ' && sh_len < SH_LINE - 1) {   /* other control characters (LF too) and overflow: dropped */
    sh_line[sh_len++] = (char)c;
    shell_out((const char *)&c, 1);
  }
}
