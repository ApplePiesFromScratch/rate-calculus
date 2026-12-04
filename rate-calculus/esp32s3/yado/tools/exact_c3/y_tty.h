// y_tty.h  the terminal: a grid of cells (53 × 24 on the 320 × 240 glass), a line editor with history and Tab completion,
// keys from the touch keyboard and from the USB serial port (a laptop's terminal, ANSI escapes understood), and every byte
// of output mirrored to the serial port. Two grids: the terminal's and a full-screen app's (the editor). What the glass
// shows is whichever is on top; output to the terminal while an app runs is kept, and shown when the app closes.
#ifndef Y_TTY_H
#define Y_TTY_H
#define TCOLS 53
#define TROWS 24                                          // row 0 is the status bar
enum { K_UP = 0x101, K_DOWN, K_LEFT, K_RIGHT, K_HOME, K_END, K_DEL, K_PGUP, K_PGDN, K_TAB = 9, K_ENTER = 13, K_BS = 8, K_ESC = 27 };
typedef struct { char ch[TROWS][TCOLS]; uint8_t col[TROWS][TCOLS]; int cx, cy; uint8_t cur; } Grid;
static Grid TERM, APP; static Grid *SHOWN = &TERM;
static uint8_t DIRTY[TROWS][TCOLS]; static uint8_t all_dirty = 1;
static int tty_rows_visible = TROWS;                      // fewer while the on-screen keyboard is up
static void serial_out(const char *s, int n);             // the board's (or the desk's) serial port, never blocking

static void grid_clear(Grid *g) { memset(g->ch, ' ', sizeof g->ch); memset(g->col, 0, sizeof g->col); g->cx = 0; g->cy = 1; g->cur = COL_TEXT; if (g == SHOWN) all_dirty = 1; }
static void cell_set(Grid *g, int x, int y, char c, uint8_t col) { if (x < 0 || x >= TCOLS || y < 0 || y >= TROWS) return; if (g->ch[y][x] != c || g->col[y][x] != col) { g->ch[y][x] = c; g->col[y][x] = col; if (g == SHOWN) DIRTY[y][x] = 1; } }
static void grid_scroll(Grid *g) {                        // row 1 leaves, everything moves up a row
  memmove(&g->ch[1][0], &g->ch[2][0], (TROWS - 2) * TCOLS); memmove(&g->col[1][0], &g->col[2][0], (TROWS - 2) * TCOLS);
  memset(&g->ch[TROWS - 1][0], ' ', TCOLS); memset(&g->col[TROWS - 1][0], 0, TCOLS); if (g == SHOWN) all_dirty = 1;
}
static void grid_putc(Grid *g, char c, uint8_t col) {
  if (c == '\n') { g->cx = 0; if (++g->cy >= TROWS) { g->cy = TROWS - 1; grid_scroll(g); } return; }
  if (c == '\r') { g->cx = 0; return; }
  if (c == '\b') { if (g->cx > 0) g->cx--; return; }
  if (c == '\t') { do grid_putc(g, ' ', col); while (g->cx % 4); return; }
  if ((uint8_t)c < 32) return;
  if (g->cx >= TCOLS) { g->cx = 0; if (++g->cy >= TROWS) { g->cy = TROWS - 1; grid_scroll(g); } }
  cell_set(g, g->cx, g->cy, c, col); g->cx++;
}
static const char *const ANSI_COL[] = {"\x1b[0m", "\x1b[33m", "\x1b[90m", "\x1b[36m", "\x1b[32m"};
static uint8_t serial_col = 0;
static void tty_out(const char *s, int n, uint8_t colour) {
  if (colour != serial_col) { serial_out(ANSI_COL[colour], (int)strlen(ANSI_COL[colour])); serial_col = colour; }
  for (int i = 0; i < n; i++) { grid_putc(&TERM, s[i], colour); if (s[i] == '\n') serial_out("\r\n", 2); else serial_out(s + i, 1); }
}
static void tty_clear(void) { grid_clear(&TERM); serial_out("\x1b[2J\x1b[H", 7); }
static void tty_colour(uint8_t c) { TERM.cur = c; }

// ---- the line editor: one line at a time, for the foreground reader
#define LINE_MAX 512
#ifndef HIST
#define HIST 16
#endif
static char ser_line[LINE_MAX + 1]; static int ser_len, ser_pos;   // what the serial terminal shows of the line being typed, and its cursor
static char ed_line[LINE_MAX + 1]; static int ed_over;     // ed_over: keys arrived past the limit; such a line is never run cut short
static int ed_len, ed_pos, ed_active = 0, ed_place = -1, ed_start_x, ed_start_y;
static char hist[HIST][LINE_MAX + 1]; static int nhist, hist_at;
static void ed_redraw(void) {                             // draw the line after the prompt, and put the cursor where it is
  int x = ed_start_x, y = ed_start_y;
  for (int i = 0; i <= ed_len; i++) { if (x >= TCOLS) { x = 0; y++; if (y >= TROWS) { grid_scroll(&TERM); ed_start_y--; y = TROWS - 1; } }
    cell_set(&TERM, x, y, i < ed_len ? ed_line[i] : ' ', COL_TEXT); x++; }
  for (int k = 0; k < 3; k++) { if (x >= TCOLS) { x = 0; y++; } if (y < TROWS) cell_set(&TERM, x, y, ' ', COL_TEXT); x++; }
  int c = ed_start_x + ed_pos; TERM.cx = c % TCOLS; TERM.cy = ed_start_y + c / TCOLS; if (TERM.cy >= TROWS) TERM.cy = TROWS - 1;
}
static void tty_want_line(int place, const char *prompt) {
  if (prompt && prompt[0]) tty_out(prompt, (int)strlen(prompt), COL_PROMPT);
  ed_active = 1; ed_place = place; ed_len = 0; ed_pos = 0; ed_line[0] = 0; ed_start_x = TERM.cx; ed_start_y = TERM.cy; hist_at = nhist; ser_len = ser_pos = 0;
  if (ed_start_x >= TCOLS) { ed_start_x = 0; grid_putc(&TERM, '\n', COL_TEXT); ed_start_y = TERM.cy; }
}
static int tty_take_line(Val *line) { (void)line; return 0; }
static void ser_sync(void) {                              // send the terminal only the difference: typing at the end sends one letter,
  int c = 0; while (c < ser_len && c < ed_len && ser_line[c] == ed_line[c]) c++;   // and a prompt printed before the line is never touched
  char b[16]; int m;
  if (ser_pos > c) { m = snprintf(b, sizeof b, "\x1b[%dD", ser_pos - c); serial_out(b, m); } else if (ser_pos < c) serial_out(ser_line + ser_pos, c - ser_pos);
  serial_out(ed_line + c, ed_len - c); if (ser_len > ed_len) serial_out("\x1b[K", 3);
  if (ed_len > ed_pos) { m = snprintf(b, sizeof b, "\x1b[%dD", ed_len - ed_pos); serial_out(b, m); }
  memcpy(ser_line, ed_line, ed_len); ser_len = ed_len; ser_pos = ed_pos;
}
static void complete_name(void) {                          // Tab: finish the last word from the names in its folder
  int st = ed_pos; while (st > 0 && ed_line[st - 1] != ' ') st--;
  char word[FS_PATH]; int wl = ed_pos - st; if (wl >= FS_PATH) return; memcpy(word, ed_line + st, wl); word[wl] = 0;
  Place *p = pl_of(ed_place); if (!p) return;
  char dir[FS_PATH], base[FS_PATH]; const char *sl = strrchr(word, '/');
  if (sl) { char d[FS_PATH]; int k = (int)(sl - word); memcpy(d, word, k); d[k] = 0; abs_path(p, k ? d : "/", dir); strcpy(base, sl + 1); } else { abs_path(p, ".", dir); strcpy(base, word); }
  int bl = (int)strlen(base), found = -1, count = 0; char common[FS_PATH] = "";
  for (int i = 0; i < FS_FILES; i++) { if (!FS_F[i].used || !fs_under(FS_F[i].path, dir)) continue; const char *nm = FS_F[i].path + strlen(dir) + (strcmp(dir, "/") ? 1 : 0);
    if (strchr(nm, '/') || strncmp(nm, base, bl)) continue;
    if (!count) strcpy(common, nm); else { int k = 0; while (common[k] && common[k] == nm[k]) k++; common[k] = 0; }
    count++; found = i; }
  if (!count && !sl) { for (int i = 0; i < NBUILTIN; i++) if (!strncmp(BUILTINS[i].name, base, bl)) { if (!count) strcpy(common, BUILTINS[i].name); else { int k = 0; while (common[k] && common[k] == BUILTINS[i].name[k]) k++; common[k] = 0; } count++; } }
  int add = (int)strlen(common) - bl; if (add <= 0) return;
  if (ed_len + add + 1 > LINE_MAX) return;
  memmove(ed_line + ed_pos + add, ed_line + ed_pos, ed_len - ed_pos); memcpy(ed_line + ed_pos, common + bl, add); ed_len += add; ed_pos += add;
  if (count == 1 && found >= 0 && FS_F[found].isdir && ed_len < LINE_MAX) { memmove(ed_line + ed_pos + 1, ed_line + ed_pos, ed_len - ed_pos); ed_line[ed_pos++] = '/'; ed_len++; }
  ed_line[ed_len] = 0;
}
static void app_edit_key(int k);
static int app_edit_busy(void);
static void ctrl_c(void) {                                 // stop the foreground job (never the shell)
  if (fg_place > 0) { Place *q = pl_of(fg_place); if (q && !q->is_shell) { int par = q->parent; tty_out("^C\n", 3, COL_REFUSE); kill_tree(q->id); fg_place = par; return; } }
  if (ed_active) { tty_out("^C\n", 3, COL_REFUSE); ed_len = 0; ed_pos = 0; ed_line[0] = 0; Place *p = pl_of(ed_place); if (p && p->is_shell) { ed_active = 0; shell_prompt(p); } }
}
static void tty_key(int k) {
  if (app_edit_busy()) { app_edit_key(k); return; }
  if (k == 3) { ctrl_c(); return; }
  if (k == 12) { tty_clear(); if (ed_active) { ed_start_x = 0; ed_start_y = 1; Place *p = pl_of(ed_place); if (p && p->is_shell) { char pr[80]; snprintf(pr, sizeof pr, "%s $ ", p->cwd); tty_out(pr, (int)strlen(pr), COL_PROMPT); ed_start_x = TERM.cx; } ed_redraw(); ser_len = ser_pos = 0; ser_sync(); } return; }
  if (!ed_active) return;
  if (k == K_ENTER || k == '\n') {
    if (ed_over) { char m[96]; int n = snprintf(m, sizeof m, "\nline too long: %d letters past %d. Not run.\n", ed_over, LINE_MAX); ed_over = 0; ed_len = ed_pos = 0; ed_line[0] = 0;
      TERM.cx = 0; tty_out(m, n, COL_REFUSE); ed_active = 0; Place *p = pl_of(ed_place); if (p && p->is_shell) shell_prompt(p); else if (p) p->line = v_ref(RF_WIDE, 0), p->eof = 1; return; }
    ed_line[ed_len] = 0; TERM.cx = (ed_start_x + ed_len) % TCOLS; TERM.cy = ed_start_y + (ed_start_x + ed_len) / TCOLS; if (TERM.cy >= TROWS) TERM.cy = TROWS - 1;
    ed_pos = ed_len; ser_sync();
#ifdef YADO_ECHO_PLANT
    serial_out(ed_line, ed_len);                             // planted fault: the line goes to the serial terminal twice
#endif
    grid_putc(&TERM, '\n', COL_TEXT); serial_out("\r\n", 2); ser_len = ser_pos = 0;   // the serial side already holds the line: never send it twice
    if (ed_len && (!nhist || strcmp(hist[(nhist - 1) % HIST], ed_line))) { strcpy(hist[nhist % HIST], ed_line); nhist++; }
    ed_active = 0; Place *p = pl_of(ed_place); if (p) p->line = v_str(ed_line, (uint32_t)ed_len); return; }
  if (k == 4 && !ed_len) { Place *p = pl_of(ed_place); if (!p || p->is_shell) return;   // Ctrl-D at the shell: nothing (type exit to leave nothing; the shell stays)
    ed_active = 0; p->eof = 1; tty_out("\n", 1, COL_TEXT); return; }   // in a program: the end of its input
  if (k == K_BS || k == 127) { if (ed_pos > 0) { memmove(ed_line + ed_pos - 1, ed_line + ed_pos, ed_len - ed_pos); ed_len--; ed_pos--; } }
  else if (k == K_DEL) { if (ed_pos < ed_len) { memmove(ed_line + ed_pos, ed_line + ed_pos + 1, ed_len - ed_pos - 1); ed_len--; } }
  else if (k == K_LEFT) { if (ed_pos > 0) ed_pos--; } else if (k == K_RIGHT) { if (ed_pos < ed_len) ed_pos++; }
  else if (k == K_HOME || k == 1) ed_pos = 0; else if (k == K_END || k == 5) ed_pos = ed_len;
  else if (k == 21) { memmove(ed_line, ed_line + ed_pos, ed_len - ed_pos); ed_len -= ed_pos; ed_pos = 0; }   // Ctrl-U
  else if (k == K_UP || k == K_DOWN) { int lo = nhist > HIST ? nhist - HIST : 0;
    if (k == K_UP && hist_at > lo) hist_at--; else if (k == K_DOWN && hist_at < nhist) hist_at++; else return;
    if (hist_at == nhist) { ed_len = 0; } else { strcpy(ed_line, hist[hist_at % HIST]); ed_len = (int)strlen(ed_line); } ed_pos = ed_len; }
  else if (k == K_TAB) complete_name();
  else if (k >= 32 && k < 127 && ed_len >= LINE_MAX) ed_over++;
  else if (k >= 32 && k < 127 && ed_len < LINE_MAX) { memmove(ed_line + ed_pos + 1, ed_line + ed_pos, ed_len - ed_pos); ed_line[ed_pos++] = (char)k; ed_len++; }
  ed_line[ed_len] = 0; ed_redraw();
  ser_sync();
}
// serial bytes -> keys (ANSI arrows, Home/End/Delete, backspace either way, CR or LF)
static uint8_t esc_buf[8]; static int esc_n;
static void tty_serial_byte(uint8_t b) {
  if (esc_n) { esc_buf[esc_n++] = b;
    if (esc_n == 2 && b != '[' && b != 'O') { esc_n = 0; tty_key(K_ESC); return; }
    if (esc_n >= 3 && ((b >= 'A' && b <= 'Z') || b == '~' || esc_n >= 7)) { int k = 0;
      if (b == 'A') k = K_UP; else if (b == 'B') k = K_DOWN; else if (b == 'C') k = K_RIGHT; else if (b == 'D') k = K_LEFT; else if (b == 'H') k = K_HOME; else if (b == 'F') k = K_END;
      else if (b == '~') { int d = esc_buf[2]; k = d == '3' ? K_DEL : d == '1' || d == '7' ? K_HOME : d == '4' || d == '8' ? K_END : d == '5' ? K_PGUP : d == '6' ? K_PGDN : 0; }
      esc_n = 0; if (k) tty_key(k); }
    return; }
  if (b == 27) { esc_buf[0] = b; esc_n = 1; return; }
  if (b == '\r') { tty_key(K_ENTER); return; } if (b == '\n') return;
  if (b == 127 || b == 8) { tty_key(K_BS); return; }
  tty_key(b);
}
// ---- the status bar: what the books say, always on the glass
static void tty_status(void) {
  char b[TCOLS + 1]; int places = 0; for (int i = 0; i < NPLACE; i++) if (PL[i].state == P_RUN || PL[i].state == P_WAIT) places++;
  int ok = k_books() && !h_books_bad && !fs_books_bad && !k_pipe_books_bad; Place *sh = 0; for (int i = 0; i < NPLACE; i++) if (PL[i].is_shell && PL[i].state != P_FREE) sh = &PL[i];
  int n = snprintf(b, sizeof b, " YADO %-16.16s %d places  mem %2lu%%  %s", sh ? sh->cwd : "/", places, (unsigned long)(h_top * 100 / HEAP_BYTES), ok ? "books shut" : "BOOKS OPEN");
  for (int i = n; i < TCOLS; i++) b[i] = ' ';
  for (int i = 0; i < TCOLS; i++) { cell_set(&TERM, i, 0, b[i], ok ? COL_DIM : COL_REFUSE); if (SHOWN == &APP) {} }
}
#endif
