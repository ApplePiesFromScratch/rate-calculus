// y_paint.h  every pixel of the glass, from what the system holds: the terminal (or the editor), the cursor, the touch
// keyboard, and the setup cards. One function, scene_px(x, y), for the board and the desk alike, so the desk's pictures are
// the board's pictures. The board asks only for the cells that changed.
#ifndef Y_PAINT_H
#define Y_PAINT_H
#include "y_font.h"
#define SW 320
#define SH 240
#define CW 6
#define CH 10
#define KB_ROWS 5
#define KB_KH 22
#define KB_Y0 (SH - KB_ROWS * KB_KH)                     // 130: the keyboard's top edge
static uint16_t rgb565(int r, int g, int b) { return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)); }
static uint16_t PAL_FG[5], PAL_BG, PAL_BAR, PAL_KEY, PAL_KEYDN, PAL_KEYMOD, PAL_KEYTXT, PAL_CURSOR;
static int8_t GLYPH_OF[128];
static void paint_init(void) {
  PAL_FG[COL_TEXT] = rgb565(222, 228, 236); PAL_FG[COL_REFUSE] = rgb565(244, 172, 72); PAL_FG[COL_DIM] = rgb565(120, 136, 156); PAL_FG[COL_PROMPT] = rgb565(96, 206, 236); PAL_FG[COL_GOOD] = rgb565(110, 220, 150);
  PAL_BG = rgb565(10, 14, 22); PAL_BAR = rgb565(26, 34, 52); PAL_KEY = rgb565(40, 50, 70); PAL_KEYDN = rgb565(96, 206, 236); PAL_KEYMOD = rgb565(70, 60, 30); PAL_KEYTXT = rgb565(222, 228, 236); PAL_CURSOR = rgb565(96, 206, 236);
  for (int i = 0; i < 128; i++) GLYPH_OF[i] = -1; for (int g = 0; FONT_CHARS[g]; g++) GLYPH_OF[(uint8_t)FONT_CHARS[g]] = (int8_t)g;
}
static int glyph_dot(char ch, int gx, int gy) {          // is (gx, gy) of a glyph lit? 5 wide, 7 tall, and 2 more for descenders
  if (gx < 0 || gx > 4 || gy < 0 || gy > 8) return 0; int g = (uint8_t)ch < 128 ? GLYPH_OF[(uint8_t)ch] : -1; if (g < 0) return 0;
  return (FONT_ROWS[g][gy] >> (4 - gx)) & 1;
}
// ---- which grid rows show, when the keyboard takes the bottom of the glass
static int kb_shown = 0, view_top = 1;
static int vis_rows(void) { return kb_shown ? KB_Y0 / CH : TROWS; }
static void view_follow(void) {                           // keep the cursor's row in view; row 0 (the bar) always shows
  int v = vis_rows(); tty_rows_visible = v; if (v >= TROWS) { view_top = 1; return; }
  int cy = SHOWN->cy, top = cy - (v - 2); if (top < 1) top = 1; if (top > TROWS - (v - 1)) top = TROWS - (v - 1);
  if (SHOWN == &APP) top = 1;                             // the editor lays itself out in the rows it has
  if (top != view_top) { view_top = top; all_dirty = 1; }
}
static int grid_row_at(int r) { return r == 0 ? 0 : view_top + r - 1; }
// ---- the keyboard
typedef struct { const char *lab[2]; int code[2]; uint8_t span; } Key;   // label and key for the letters layer and the symbols layer
#define KC_SHIFT 0x201
#define KC_CTRL 0x202
#define KC_SYM 0x203
static const Key KB[KB_ROWS][10] = {
  {{{"1", "!"}, {'1', '!'}, 1}, {{"2", "@"}, {'2', '@'}, 1}, {{"3", "#"}, {'3', '#'}, 1}, {{"4", "$"}, {'4', '$'}, 1}, {{"5", "%"}, {'5', '%'}, 1}, {{"6", "^"}, {'6', '^'}, 1}, {{"7", "&"}, {'7', '&'}, 1}, {{"8", "*"}, {'8', '*'}, 1}, {{"9", "("}, {'9', '('}, 1}, {{"0", ")"}, {'0', ')'}, 1}},
  {{{"q", "-"}, {'q', '-'}, 1}, {{"w", "_"}, {'w', '_'}, 1}, {{"e", "="}, {'e', '='}, 1}, {{"r", "+"}, {'r', '+'}, 1}, {{"t", "["}, {'t', '['}, 1}, {{"y", "]"}, {'y', ']'}, 1}, {{"u", "{"}, {'u', '{'}, 1}, {{"i", "}"}, {'i', '}'}, 1}, {{"o", "|"}, {'o', '|'}, 1}, {{"p", "\\"}, {'p', '\\'}, 1}},
  {{{"a", ";"}, {'a', ';'}, 1}, {{"s", ":"}, {'s', ':'}, 1}, {{"d", "'"}, {'d', '\''}, 1}, {{"f", "\""}, {'f', '"'}, 1}, {{"g", "<"}, {'g', '<'}, 1}, {{"h", ">"}, {'h', '>'}, 1}, {{"j", "/"}, {'j', '/'}, 1}, {{"k", "?"}, {'k', '?'}, 1}, {{"l", "~"}, {'l', '~'}, 1}, {{"ent", "ent"}, {K_ENTER, K_ENTER}, 1}},
  {{{"shf", "shf"}, {KC_SHIFT, KC_SHIFT}, 1}, {{"z", "`"}, {'z', '`'}, 1}, {{"x", "esc"}, {'x', K_ESC}, 1}, {{"c", "pgu"}, {'c', K_PGUP}, 1}, {{"v", "pgd"}, {'v', K_PGDN}, 1}, {{"b", "hom"}, {'b', K_HOME}, 1}, {{"n", "end"}, {'n', K_END}, 1}, {{"m", "del"}, {'m', K_DEL}, 1}, {{",", "."}, {',', '.'}, 1}, {{"bks", "bks"}, {K_BS, K_BS}, 1}},
  {{{"ctl", "ctl"}, {KC_CTRL, KC_CTRL}, 1}, {{"sym", "abc"}, {KC_SYM, KC_SYM}, 1}, {{"tab", "tab"}, {K_TAB, K_TAB}, 1}, {{"space", "space"}, {' ', ' '}, 3}, {{0, 0}, {0, 0}, 0}, {{0, 0}, {0, 0}, 0}, {{"<", "<"}, {K_LEFT, K_LEFT}, 1}, {{">", ">"}, {K_RIGHT, K_RIGHT}, 1}, {{"^", "^"}, {K_UP, K_UP}, 1}, {{"v", "v"}, {K_DOWN, K_DOWN}, 1}},
};
static int kb_layer, kb_shift, kb_ctrl, kb_down_r = -1, kb_down_c = -1;
static int kb_key_at(int x, int y, int *row, int *col) {    // which key is under (x, y)? (the space bar spans three)
  if (y < KB_Y0) return 0; int r = (y - KB_Y0) / KB_KH, c = x / 32; if (r >= KB_ROWS) r = KB_ROWS - 1; if (c > 9) c = 9;
  if (r == 4 && (c == 4 || c == 5)) c = 3; *row = r; *col = c; return 1;
}
static uint16_t kb_px(int x, int y) {
  int r, c; kb_key_at(x, y, &r, &c); const Key *k = &KB[r][c]; int kx0 = c * 32, kw = 32 * k->span, ky0 = KB_Y0 + r * KB_KH;
  int lx = x - kx0, ly = y - ky0; if (lx == 0 || ly == 0 || lx >= kw - 1 || ly >= KB_KH - 1) return PAL_BG;   // the gap between keys
  int mod = (k->code[0] == KC_SHIFT && kb_shift) || (k->code[0] == KC_CTRL && kb_ctrl) || (k->code[0] == KC_SYM && kb_layer);
  uint16_t bg = (r == kb_down_r && c == kb_down_c) ? PAL_KEYDN : mod ? PAL_KEYMOD : PAL_KEY;
  const char *lab = k->lab[kb_layer]; if (!lab) return bg; char up[8]; int n = 0;
  for (; lab[n] && n < 7; n++) up[n] = (kb_shift && !kb_layer && lab[1] == 0 && lab[n] >= 'a' && lab[n] <= 'z') ? (char)(lab[n] - 32) : lab[n]; up[n] = 0;
  int tw = n * 6 - 1, tx = (kw - tw) / 2, ty = (KB_KH - 7) / 2, gx = lx - tx, gy = ly - ty;
  if (gx >= 0 && gx < tw && gy >= 0 && gy < 9 && gx % 6 < 5 && glyph_dot(up[gx / 6], gx % 6, gy)) return PAL_KEYTXT;
  return bg;
}
static int kb_dirty;
static void kb_press(int x, int y) {                      // a finger on a key: modifiers latch for one key; the rest go to the terminal
  int r, c; if (!kb_key_at(x, y, &r, &c)) return; kb_down_r = r; kb_down_c = c; kb_dirty = 1;
  int code = KB[r][c].code[kb_layer]; if (!code) return;
  if (code == KC_SHIFT) { kb_shift = !kb_shift; return; } if (code == KC_CTRL) { kb_ctrl = !kb_ctrl; return; } if (code == KC_SYM) { kb_layer = !kb_layer; return; }
  if (kb_ctrl && code >= 'a' && code <= 'z') code = code - 'a' + 1; else if (kb_shift && code >= 'a' && code <= 'z') code -= 32;
  kb_shift = 0; kb_ctrl = 0; tty_key(code);
}
static void kb_release(void) { if (kb_down_r >= 0) kb_dirty = 1; kb_down_r = kb_down_c = -1; }
static void kb_toggle(void) { kb_shown = !kb_shown; all_dirty = 1; kb_dirty = 1; }
// ---- setup cards (screen test, view, touch crosses)
static int card_on; static char card_line[6][TCOLS + 1]; static int card_cx = -1, card_cy = -1;
static uint16_t card_px(int x, int y) {
  if (card_cx >= 0 && ((x == card_cx && y > card_cy - 12 && y < card_cy + 12) || (y == card_cy && x > card_cx - 12 && x < card_cx + 12))) return rgb565(255, 60, 60);
  for (int l = 0; l < 6; l++) { const char *s = card_line[l]; int w = (int)strlen(s) * 12 - 2, left = (SW - w) / 2, top = 24 + l * 34;
    if (y >= top && y < top + 18 && x >= left && x < left + w) { int gx = (x - left) / 2, gy = (y - top) / 2; if (gx % 6 < 5 && glyph_dot(s[gx / 6], gx % 6, gy)) return PAL_FG[COL_TEXT]; } }
  return rgb565(0, 0, 90);
}
// ---- the whole glass
static uint16_t scene_px(int x, int y) {
  if (card_on) return card_px(x, y);
  if (kb_shown && y >= KB_Y0) return kb_px(x, y);
  int r = y / CH, c = x / CW; if (c >= TCOLS) return PAL_BG;
  int gr = grid_row_at(r); if (gr >= TROWS) return PAL_BG;
  char ch = SHOWN->ch[gr][c]; uint8_t col = SHOWN->col[gr][c]; int lx = x - c * CW, ly = y - r * CH;
  uint16_t bg = gr == 0 && SHOWN == &TERM ? PAL_BAR : PAL_BG, fg = PAL_FG[col < 5 ? col : 0];
  int cursor = gr == SHOWN->cy && c == SHOWN->cx && gr != 0 && (ed_active || app_edit_busy());
  if (cursor) { uint16_t t = fg; fg = bg; bg = PAL_CURSOR; (void)t; }
  return glyph_dot(ch, lx, ly - 1) ? fg : bg;
}
#endif
