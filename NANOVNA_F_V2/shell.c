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
 * dipstick.c includes this file after dt_ui.c, for DT_FV2_VERSION, the display list (dt_gfx.h) and
 * spi_buffer. usb.c feeds it one byte at a time, and only while the USB send buffer has SHELL_ROOM
 * bytes free, so shell_out() never has to wait or drop. The pixels of a capture are the exception:
 * they go out through shell_send(), which waits for room. tools/sim/shell_test.c tests it on a PC,
 * and tools/sim/dt_sim.c (F V2 build) compares captures with the screens it draws.
 */
#define SH_LINE 32                          /* longest line kept, plus its end */

static char sh_line[SH_LINE];
static uint8_t sh_len;
static uint8_t sh_capture;                  /* capture typed: the main loop sends it (shell_capture) */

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
  if (!strcmp(cmd, "help")) sh_puts("Commands: capture help info refresh\r\n");
  else if (!strcmp(cmd, "info"))            /* vnamirror.com reads the Board: and Lcd: lines */
    sh_puts("Board: DipStick-FV2\r\nVersion: " DT_FV2_VERSION "\r\nLcd:480x800\r\n");
  else if (!strcmp(cmd, "capture")) sh_capture = 1;   /* the prompt comes after the pixels */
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
    if (!sh_capture) sh_puts("ch> ");
  } else if (c >= ' ' && sh_len < SH_LINE - 1) {   /* other control characters (LF too) and overflow: dropped */
    sh_line[sh_len++] = (char)c;
    shell_out((const char *)&c, 1);
  }
}

/*
 * capture: the screen as vnamirror.com reads it, 480 x 800 RGB565 big-endian with no header, then
 * the prompt. There is no frame buffer: the last display list is drawn again, band by band, into
 * spi_buffer (big-endian already), and each band goes to USB instead of the panel, which is left
 * alone. The margins above and below the 720-row UI get the colours lcd_bulk() paints there (the
 * timing build's line in the bottom margin is not sent).
 *
 * It renders into spi_buffer and needs a finished display list, so it must not run from a delay
 * inside a sweep or a redraw: usb.c only notes the command (shell_capture_due), and the main loop
 * calls shell_capture() between turns. If sending fails (cable out, port closed, the computer stops
 * reading), the rest of the frame and the prompt are dropped; the next line starts clean.
 */
#define SH_MARGIN ((800 - DT_DH) / 2)       /* rows above and below the UI */

static uint8_t sh_cap_ok;                   /* nothing has failed in this capture */
static int sh_cap_rows;                     /* UI rows sent so far */
static uint16_t sh_cap_edge;                /* the margin colour, as spi_buffer holds it */

static void sh_send(const void *p, uint32_t n) { if (sh_cap_ok && !shell_send(p, n)) sh_cap_ok = 0; }
static void sh_rows(int rows) {             /* rows of sh_cap_edge */
  uint16_t run[32];
  for (int i = 0; i < 32; i++) run[i] = sh_cap_edge;
  for (int k = rows * DT_DW / 32; k > 0; k--) sh_send(run, sizeof run);
}
/* No 0xFF bytes in a capture: Chrome on macOS opens the port with PARMRK, which makes macOS double
   every 0xFF byte, and at this speed bytes then get lost. 0xFF becomes 0xFE, one step of green or
   blue: not visible. dt_gfx_render() fills each band afresh, so changing it in place is safe. */
static uint16_t sh_no_ff(uint16_t v) {
  if ((v & 0xFF00) == 0xFF00) v ^= 0x0100;
  if ((v & 0x00FF) == 0x00FF) v ^= 0x0001;
  return v;
}
static void sh_flush(int y, int h, const uint16_t *cbuf) {
  uint16_t *buf = (uint16_t *)cbuf;         /* spi_buffer, which the capture owns */
  for (int i = DT_DW * h - 1; i >= 0; i--) buf[i] = sh_no_ff(buf[i]);
  if (y == 0) { sh_cap_edge = buf[DT_DW - 1]; sh_rows(SH_MARGIN); }   /* top right: the status bar's colour */
  sh_send(buf, (uint32_t)DT_DW * (uint32_t)h * 2u);
  sh_cap_rows = y + h;
  sh_cap_edge = buf[DT_DW * h - 1];
}
int shell_capture_due(void) { return sh_capture; }
void shell_capture(void) {
  sh_capture = 0; sh_cap_ok = 1; sh_cap_rows = 0; sh_cap_edge = 0;
  dt_gfx_render(0, DT_H, spi_buffer, SPI_BUFFER_SIZE, sh_flush);
  if (!sh_cap_rows) sh_rows(SH_MARGIN);     /* nothing drawn yet: all black */
  sh_rows(DT_DH - sh_cap_rows + SH_MARGIN);
  sh_send("ch> ", 4);
}
