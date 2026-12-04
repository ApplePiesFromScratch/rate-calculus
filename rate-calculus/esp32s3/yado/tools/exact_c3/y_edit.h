// y_edit.h  edit: a small full-screen editor, nano's keys. Arrows, Home/End, PgUp/PgDn, Ctrl-S save, Ctrl-Q quit.
// It draws into the app grid; the terminal underneath keeps everything printed meanwhile. Saving is one atomic write.
#ifndef Y_EDIT_H
#define Y_EDIT_H
#define EDMAX (FS_MAXFILE + 2)                            // any file fits: the editor never cuts one short
static char *EB;                                           // EDMAX bytes, given at boot
static int eb_len, eb_pos, eb_top, ed_on, ed_dirty, ed_quit_warn; static char ed_path[FS_PATH], ed_msg[TCOLS + 1];
static int app_edit_busy(void) { return ed_on; }
static int ed_line_start(int pos) { while (pos > 0 && EB[pos - 1] != '\n') pos--; return pos; }
static int ed_line_end(int pos) { while (pos < eb_len && EB[pos] != '\n') pos++; return pos; }
static int ed_rows(void) { return tty_rows_visible - 2; }   // title row, text rows, status row
static void ed_draw(void) {
  Grid *g = &APP; int rows = ed_rows();
  int cur_ls = ed_line_start(eb_pos);                       // keep the cursor's line in view
  int line_no = 0; for (int i = 0; i < eb_top; i++) if (EB[i] == '\n') line_no++;
  int cl = 0; for (int i = 0; i < cur_ls; i++) if (EB[i] == '\n') cl++;
  while (cl < line_no) { eb_top = ed_line_start(eb_top > 0 ? eb_top - 1 : 0); line_no--; }
  while (cl >= line_no + rows) { eb_top = ed_line_end(eb_top) + 1; line_no++; }
  char t[TCOLS + 1]; int n = snprintf(t, sizeof t, " edit %s%s", ed_path, ed_dirty ? "  *" : ""); for (int i = 0; i < TCOLS; i++) cell_set(g, i, 0, i < n ? t[i] : ' ', COL_PROMPT);
  int pos = eb_top, cx = 0, cy = 1;
  for (int r = 0; r < rows; r++) { int y = r + 1, x = 0; int ls = pos;
    while (pos < eb_len && EB[pos] != '\n') { if (pos == eb_pos) { cx = x; cy = y; } if (x < TCOLS) cell_set(g, x, y, EB[pos], COL_TEXT); x++; pos++; }
    if (pos == eb_pos) { cx = x; cy = y; } for (; x < TCOLS; x++) cell_set(g, x, y, ' ', COL_TEXT);
    if (pos < eb_len) pos++; else { for (int r2 = r + 1; r2 < rows; r2++) for (int x2 = 0; x2 < TCOLS; x2++) cell_set(g, x2, r2 + 1, x2 == 0 ? '~' : ' ', COL_DIM); break; } (void)ls; }
  int total = 1; for (int i = 0; i < eb_len; i++) if (EB[i] == '\n') total++;
  n = ed_msg[0] ? snprintf(t, sizeof t, " %s", ed_msg) : snprintf(t, sizeof t, " line %d/%d  ^S save  ^Q quit", cl + 1, total);
  for (int i = 0; i < TCOLS; i++) cell_set(g, i, rows + 1, i < n ? t[i] : ' ', COL_DIM);
  for (int y = rows + 2; y < TROWS; y++) for (int x = 0; x < TCOLS; x++) cell_set(g, x, y, ' ', COL_TEXT);
  if (cx >= TCOLS) cx = TCOLS - 1; g->cx = cx; g->cy = cy;
}
static void app_edit_start(Place *p, const char *path) {
  (void)p; strncpy(ed_path, path, FS_PATH - 1); ed_path[FS_PATH - 1] = 0; eb_len = 0;
  int i = fs_find(path); if (i >= 0 && !FS_F[i].isdir) { uint32_t m = FS_F[i].size; if (m > EDMAX - 1) m = EDMAX - 1; eb_len = (int)fs_read(path, 0, (uint8_t *)EB, m); snprintf(ed_msg, sizeof ed_msg, "%d bytes", eb_len); }
  else snprintf(ed_msg, sizeof ed_msg, "a new file");
  eb_pos = 0; eb_top = 0; ed_dirty = 0; ed_quit_warn = 0; ed_on = 1; grid_clear(&APP); SHOWN = &APP; all_dirty = 1; ed_draw();
}
static void ed_close(void) { ed_on = 0; SHOWN = &TERM; all_dirty = 1; }
static void app_edit_key(int k) {
  ed_msg[0] = 0;
  if (k == 17 || k == 24) { if (ed_dirty && !ed_quit_warn) { ed_quit_warn = 1; snprintf(ed_msg, sizeof ed_msg, "not saved: ^Q again to leave, ^S to save"); ed_draw(); return; } ed_close(); return; }
  ed_quit_warn = 0;
  if (k == 19) { int r = fs_put(ed_path, (const uint8_t *)EB, (uint32_t)eb_len); if (r) snprintf(ed_msg, sizeof ed_msg, "not saved: %s", REFUSAL_NAME[r]); else { snprintf(ed_msg, sizeof ed_msg, "saved %d bytes", eb_len); ed_dirty = 0; } ed_draw(); return; }
  int ls = ed_line_start(eb_pos), col = eb_pos - ls;
  if (k == K_LEFT) { if (eb_pos > 0) eb_pos--; }
  else if (k == K_RIGHT) { if (eb_pos < eb_len) eb_pos++; }
  else if (k == K_UP || k == K_PGUP) { for (int r = 0; r < (k == K_UP ? 1 : ed_rows()); r++) { ls = ed_line_start(eb_pos); if (ls == 0) { eb_pos = 0; break; } int pls = ed_line_start(ls - 1); eb_pos = pls + col < ls - 1 ? pls + col : ls - 1; } }
  else if (k == K_DOWN || k == K_PGDN) { for (int r = 0; r < (k == K_DOWN ? 1 : ed_rows()); r++) { int le = ed_line_end(eb_pos); if (le >= eb_len) { eb_pos = eb_len; break; } int nls = le + 1, nle = ed_line_end(nls); eb_pos = nls + col < nle ? nls + col : nle; } }
  else if (k == K_HOME || k == 1) eb_pos = ls; else if (k == K_END || k == 5) eb_pos = ed_line_end(eb_pos);
  else if (k == K_BS || k == 127) { if (eb_pos > 0) { memmove(EB + eb_pos - 1, EB + eb_pos, eb_len - eb_pos); eb_len--; eb_pos--; ed_dirty = 1; } }
  else if (k == K_DEL) { if (eb_pos < eb_len) { memmove(EB + eb_pos, EB + eb_pos + 1, eb_len - eb_pos - 1); eb_len--; ed_dirty = 1; } }
  else if ((k == K_ENTER || k == '\n' || k == K_TAB || (k >= 32 && k < 127)) && eb_len < EDMAX - 2) {
    int ins = k == K_ENTER ? '\n' : k; int add = k == K_TAB ? 2 : 1;
    memmove(EB + eb_pos + add, EB + eb_pos, eb_len - eb_pos); for (int i = 0; i < add; i++) EB[eb_pos + i] = (char)(k == K_TAB ? ' ' : ins); eb_len += add; eb_pos += add; ed_dirty = 1;
    if (ins == '\n') { int pls = ed_line_start(eb_pos - 1), ind = 0; while (pls + ind < eb_len && EB[pls + ind] == ' ') ind++;   // keep the last line's indent
      if (ind && eb_len + ind < EDMAX - 2) { memmove(EB + eb_pos + ind, EB + eb_pos, eb_len - eb_pos); for (int i = 0; i < ind; i++) EB[eb_pos + i] = ' '; eb_len += ind; eb_pos += ind; } } }
  ed_draw();
}
#endif
