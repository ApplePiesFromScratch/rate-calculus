// HAMON 1 (波紋, ripples): two ripple tanks on a 2.8" touch screen. ESP32-S3 + a "2.8 TFT LCD Shield" (Jaycar XC4630 and its kin).
// Left tank: whole numbers. Right tank: floats. Same picture, same physics on paper. Both scramble the picture into noise.
// Then time runs backwards. The whole-number tank walks home cell for cell, every time. The float tank cannot.
// Draw your own picture with a finger (if your shield's touch is found). Tap BOOT to move on; hold BOOT ~2 s for the next view
// (if the words read backwards or upside down, or the water is orange). Wiring and build steps: README.md.
// Arduino IDE: board "ESP32S3 Dev Module", USB CDC On Boot: Enabled, the port marked "USB". Serial Monitor 115200. No libraries needed.
// Screen tables and the ID-reading recipe come from MCUFRIEND_kbv by David Prentice (BSD-style licence): thank you.
//#define HAMON_PLANT   // planted fault: the spring also looks at the step before. Try it once: the whole tank no longer comes home.
// ---- includes and shapes first (the IDE writes prototypes above everything else)
#include <Arduino.h>
#include <stdint.h>
#include <string.h>
#include "soc/gpio_reg.h"
#include <Preferences.h>     // part of the ESP32 board package: remembers the screen type, view and touch calibration
typedef void (*ColumnFn)(int sx, uint16_t *out);   // something that paints one column of the screen
// tank.h  HAMON's rule (波紋, ripples on water). Desk and chip run this same text.
// Two ripple tanks side by side: the same start, the same physics on paper. The left counts in whole numbers, the right in floats.
// Each cell carries a reading (h now, h before). One latch:   h_next = 2*h_now - h_before + push(h_now)
// The push looks at the present only. So swap now and before, run the same latch, and the tank runs back.
// The whole-number tank rounds by a rule of the present value only, so every step can be undone exactly, and a picture you
// scrambled into noise walks home cell for cell. The float tank rounds each step in a way that cannot be undone; the springs
// in this water are a little stiff (a cubic term), so those tiny roundings grow, and the float tank comes back as noise.
// Nothing here reads a clock. The count of steps from home is a reading the show uses to know when it is home.
#ifndef HAMON_TANK_H
#define HAMON_TANK_H
// font.h  made by make_font.py: 5x7 glyphs, one byte per row, bit 4 = left column.
static const char FONT_CHARS[] = " !%+-./0123456789:=?ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const uint8_t FONT_ROWS[46][7] = {
  {0x00,0x00,0x00,0x00,0x00,0x00,0x00},  // ' '
  {0x04,0x04,0x04,0x04,0x04,0x00,0x04},  // '!'
  {0x18,0x19,0x02,0x04,0x08,0x13,0x03},  // '%'
  {0x00,0x04,0x04,0x1F,0x04,0x04,0x00},  // '+'
  {0x00,0x00,0x00,0x1F,0x00,0x00,0x00},  // '-'
  {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C},  // '.'
  {0x01,0x01,0x02,0x04,0x08,0x10,0x10},  // '/'
  {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E},  // '0'
  {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},  // '1'
  {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F},  // '2'
  {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E},  // '3'
  {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02},  // '4'
  {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},  // '5'
  {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E},  // '6'
  {0x1F,0x01,0x02,0x04,0x08,0x08,0x08},  // '7'
  {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E},  // '8'
  {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},  // '9'
  {0x00,0x04,0x04,0x00,0x04,0x04,0x00},  // ':'
  {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00},  // '='
  {0x0E,0x11,0x01,0x02,0x04,0x00,0x04},  // '?'
  {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11},  // 'A'
  {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E},  // 'B'
  {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E},  // 'C'
  {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E},  // 'D'
  {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F},  // 'E'
  {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10},  // 'F'
  {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F},  // 'G'
  {0x11,0x11,0x11,0x1F,0x11,0x11,0x11},  // 'H'
  {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E},  // 'I'
  {0x07,0x02,0x02,0x02,0x02,0x12,0x0C},  // 'J'
  {0x11,0x12,0x14,0x18,0x14,0x12,0x11},  // 'K'
  {0x10,0x10,0x10,0x10,0x10,0x10,0x1F},  // 'L'
  {0x11,0x1B,0x15,0x15,0x11,0x11,0x11},  // 'M'
  {0x11,0x11,0x19,0x15,0x13,0x11,0x11},  // 'N'
  {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E},  // 'O'
  {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10},  // 'P'
  {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D},  // 'Q'
  {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11},  // 'R'
  {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E},  // 'S'
  {0x1F,0x04,0x04,0x04,0x04,0x04,0x04},  // 'T'
  {0x11,0x11,0x11,0x11,0x11,0x11,0x0E},  // 'U'
  {0x11,0x11,0x11,0x11,0x11,0x0A,0x04},  // 'V'
  {0x11,0x11,0x11,0x15,0x15,0x15,0x0A},  // 'W'
  {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11},  // 'X'
  {0x11,0x11,0x0A,0x04,0x04,0x04,0x04},  // 'Y'
  {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F},  // 'Z'
};
#include <stdint.h>
#include <string.h>

#define TW 80                 // cells across one tank (each cell is 2x2 pixels: one tank fills half the screen, 160x240)
#define TH 120                // cells down
#define TN (TW * TH)
#ifndef AMP
#define AMP 4000              // how high a drawn line stands
#endif
#ifndef K3
#define K3 64                 // stiffness of the cubic spring, in 256ths
#endif
#ifndef LAPSHIFT
#define LAPSHIFT 3            // neighbour pull, as a shift: 3 = an eighth. (2 with K3 128 pumped itself up: see README)
#endif
#define SPF 8                 // latch steps per screen frame
#ifndef FAR
#define FAR 3000              // steps out before the turn
#endif
#define NPIC 5                // built-in pictures
#define BAND 18               // text bands, top and bottom, in pixels

typedef struct {
  int32_t w[2][TN];           // whole tank: w[wi] is now, w[wi^1] is before
  float f[2][TN];             // float tank, the same two slots
  int16_t pic[TN];            // the picture: where home is
  uint8_t wi;
  int8_t dir;                 // +1 going out, -1 coming back (the rate of the step count)
  int32_t t;                  // steps from home: a reading, so the show knows when it is home
} Tank;
typedef struct { char top[2][16]; char low[2][16]; } Words;      // the words in the top and bottom bands, per tank
enum { PH_SHOW, PH_OUT, PH_FAR, PH_BACK, PH_HOME };
typedef struct {
  uint8_t phase, picture, own, touching;
  uint16_t hold;
  uint32_t far_fp; int32_t home_off, home_float, far_apart;
  char said[112]; uint8_t say;      // a line for the Serial Monitor, when there is news
} Show;
typedef struct { uint8_t swap; int32_t x0, x1, y0, y1; } Cal;   // touch: raw readings at the targets, along scene x and y

// ---- the whole-number latch
static inline int32_t whole_push(int32_t c, int32_t l) {   // c: this cell now, l: the four neighbours' sum minus 4c
  int32_t cc = c > 4096 ? 4096 : (c < -4096 ? -4096 : c);
  int32_t cube = (int32_t)(((int64_t)cc * cc >> 12) * cc >> 12);
  return (l >> LAPSHIFT) - ((cube * K3) >> 8);
}
static void whole_step(Tank *k) {
  int32_t *now = k->w[k->wi], *was = k->w[k->wi ^ 1];
  for (int y = 0; y < TH; y++) {
    const int32_t *up = y ? now + (y - 1) * TW : 0, *dn = y < TH - 1 ? now + (y + 1) * TW : 0, *row = now + y * TW;
    int32_t *out = was + y * TW;
    for (int x = 0; x < TW; x++) {
      int32_t c = row[x];
      int32_t l = (x ? row[x - 1] : 0) + (x < TW - 1 ? row[x + 1] : 0) + (up ? up[x] : 0) + (dn ? dn[x] : 0) - 4 * c;
#ifdef HAMON_PLANT
      int32_t push = whole_push((c + out[x]) >> 1, l);     // planted fault: the spring also looks at BEFORE. No way back.
#else
      int32_t push = whole_push(c, l);
#endif
      out[x] = (int32_t)((uint32_t)c * 2u - (uint32_t)out[x] + (uint32_t)push);   // wraps if it must: still exactly undoable
    }
  }
}

// ---- the float latch: the same formula, in floats (fused multiply-add kept off, so each operation rounds on its own)
#pragma GCC push_options
#pragma GCC optimize("fp-contract=off")
static void float_step(Tank *k) {
  float *now = k->f[k->wi], *was = k->f[k->wi ^ 1];
  for (int y = 0; y < TH; y++) {
    const float *up = y ? now + (y - 1) * TW : 0, *dn = y < TH - 1 ? now + (y + 1) * TW : 0, *row = now + y * TW;
    float *out = was + y * TW;
    for (int x = 0; x < TW; x++) {
      float c = row[x];
      float l = (x ? row[x - 1] : 0.0f) + (x < TW - 1 ? row[x + 1] : 0.0f) + (up ? up[x] : 0.0f) + (dn ? dn[x] : 0.0f) - 4.0f * c;
      float cc = c > 4096.0f ? 4096.0f : (c < -4096.0f ? -4096.0f : c);
      float cube = cc * cc / 4096.0f * cc / 4096.0f;
      float push = l / (float)(1 << LAPSHIFT) - cube * (float)K3 / 256.0f;
      float n = 2.0f * c - out[x] + push;
      out[x] = n > 1e6f ? 1e6f : (n < -1e6f ? -1e6f : n);  // a fence, so a runaway float stays on the screen's scale
    }
  }
}
#pragma GCC pop_options

static void tank_step(Tank *k) { whole_step(k); float_step(k); k->wi ^= 1; k->t += k->dir; }
static void tank_turn(Tank *k) { k->wi ^= 1; k->dir = (int8_t)-k->dir; k->t += k->dir; }   // swap now and before
static void tank_load(Tank *k) {                    // the picture, standing still: now = before = picture
  for (int i = 0; i < TN; i++) { k->w[0][i] = k->w[1][i] = k->pic[i]; k->f[0][i] = k->f[1][i] = (float)k->pic[i]; }
  k->wi = 0; k->dir = 1; k->t = 0;
}
static uint32_t tank_fp(const Tank *k) {            // FNV-1a over the whole tank's cells, low byte first
  uint32_t h = 2166136261u; const int32_t *w = k->w[k->wi];
  for (int i = 0; i < TN; i++) { uint32_t v = (uint32_t)w[i]; for (int b = 0; b < 4; b++) { h ^= (v >> (8 * b)) & 0xFF; h *= 16777619u; } }
  return h;
}
static int32_t whole_off(const Tank *k) { int32_t n = 0; for (int i = 0; i < TN; i++) n += k->w[k->wi][i] != k->pic[i]; return n; }
static int32_t float_off(const Tank *k) {           // cells the eye would call wrong: more than 256 away from the picture
  int32_t n = 0; for (int i = 0; i < TN; i++) { float d = k->f[k->wi][i] - (float)k->pic[i]; n += d > 256.0f || d < -256.0f; } return n;
}
static int32_t apart(const Tank *k) {               // cells where the two tanks now disagree by more than 256
  int32_t n = 0; for (int i = 0; i < TN; i++) { float d = k->f[k->wi][i] - (float)k->w[k->wi][i]; n += d > 256.0f || d < -256.0f; } return n;
}

// ---- pictures (whole numbers only)
static int glyph_of(char ch) { for (int g = 0; FONT_CHARS[g]; g++) if (FONT_CHARS[g] == ch) return g; return 0; }
static void put_cell(int16_t *pic, int x, int y) { if (x >= 0 && x < TW && y >= 0 && y < TH) pic[y * TW + x] = AMP; }
static void big_text(int16_t *pic, const char *s, int top, int sc) {   // centred, sc cells per font dot
  int n = (int)strlen(s), wide = n * 6 * sc - sc, left = (TW - wide) / 2;
  for (int c = 0; c < n; c++) { const uint8_t *g = FONT_ROWS[glyph_of(s[c])];
    for (int r = 0; r < 7; r++) for (int q = 0; q < 5; q++) if (g[r] & (0x10 >> q))
      for (int a = 0; a < sc; a++) for (int b = 0; b < sc; b++) put_cell(pic, left + c * 6 * sc + q * sc + b, top + r * sc + a); }
}
static void ring(int16_t *pic, int cx, int cy, int r0, int r1, int only_below) {
  for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x++) { int d = (x - cx) * (x - cx) + (y - cy) * (y - cy);
    if (d >= r0 * r0 && d <= r1 * r1 && (!only_below || y > cy)) put_cell(pic, x, y); }
}
static int heart_in(int x, int y, int cx, int cy, int r) {      // (u²+v²-1)³ - u²v³ <= 0, with u, v in hundredths
  int64_t u = (int64_t)(x - cx) * 100 / r, v = (int64_t)(cy - y) * 100 / r, s = u * u + v * v - 10000;
  return s * s * s - u * u * v * v * v * 100 <= 0;
}
static void picture_draw(int16_t *pic, int which) {
  memset(pic, 0, sizeof(int16_t) * TN);
  if (which == 0) { big_text(pic, "TIME", 18, 3); big_text(pic, "RUNS", 48, 3); big_text(pic, "BACK", 78, 3); }
  if (which == 1) { for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x++)
                      if (heart_in(x, y, 40, 52, 30) && !heart_in(x, y, 40, 52, 24)) put_cell(pic, x, y);
                    big_text(pic, "UNDO", 92, 3); }
  if (which == 2) { ring(pic, 40, 60, 30, 34, 0); ring(pic, 40, 60, 0, 4, 0); ring(pic, 40, 60, 18, 22, 1);
                    for (int y = 40; y < 56; y++) for (int x = 0; x < TW; x++)
                      if ((x - 28) * (x - 28) * 4 + (y - 48) * (y - 48) <= 64 || (x - 52) * (x - 52) * 4 + (y - 48) * (y - 48) <= 64) put_cell(pic, x, y);
                    for (int y = 56; y < 66; y++) for (int x = 0; x < TW; x++) pic[y * TW + x] = (y < 61 && x > 36 && x < 44) ? 0 : pic[y * TW + x]; }
  if (which == 3) { big_text(pic, "RATE", 26, 3); big_text(pic, "CALC", 56, 3); for (int x = 10; x < 70; x++) for (int y = 84; y < 88; y++) put_cell(pic, x, y); }
  if (which == 4) { ring(pic, 40, 60, 5, 9, 0); ring(pic, 40, 60, 17, 21, 0); ring(pic, 40, 60, 29, 33, 0); }
}
static void paint(Tank *k, int cx, int cy) {        // a fingertip: a disc of radius 2 cells, into both tanks at once
  for (int y = cy - 2; y <= cy + 2; y++) for (int x = cx - 2; x <= cx + 2; x++)
    if (x >= 0 && x < TW && y >= 0 && y < TH && (x - cx) * (x - cx) + (y - cy) * (y - cy) <= 5) {
      int i = y * TW + x; k->pic[i] = AMP; k->w[0][i] = k->w[1][i] = AMP; k->f[0][i] = k->f[1][i] = (float)AMP; }
}

// ---- the screen: a scene 320 wide, 240 high, made one column at a time (RGB565)
static uint16_t PAL[256];
static void palette_make(void) {                    // deep water to white crest, straight lines between stops
  static const int16_t at[7] = {0, 70, 110, 140, 180, 225, 255};
  static const uint8_t rgb[7][3] = {{0, 2, 16}, {0, 24, 70}, {0, 60, 130}, {10, 110, 180}, {50, 180, 225}, {170, 235, 250}, {255, 255, 255}};
  for (int i = 0; i < 256; i++) { int s = 0; while (s < 5 && i > at[s + 1]) s++;
    int span = at[s + 1] - at[s], p = i - at[s]; int c[3];
    for (int j = 0; j < 3; j++) c[j] = rgb[s][j] + (rgb[s + 1][j] - rgb[s][j]) * p / span;
    PAL[i] = (uint16_t)(((c[0] >> 3) << 11) | ((c[1] >> 2) << 5) | (c[2] >> 3)); }
}
static int16_t VIS[2][TN];                          // each tank as the screen sees it, made once a frame
static void scene_prepare(const Tank *k) {
  for (int i = 0; i < TN; i++) {
    int32_t w = k->w[k->wi][i]; VIS[0][i] = (int16_t)(w > 32767 ? 32767 : (w < -32767 ? -32767 : w));
    float v = k->f[k->wi][i]; VIS[1][i] = (int16_t)(v > 32767.0f ? 32767 : (v < -32767.0f ? -32767 : (int32_t)v));
  }
}
static inline int32_t cell_w(int side, int x, int y) {
  x = x < 0 ? 0 : (x >= TW ? TW - 1 : x);
  y = y < 0 ? 0 : (y >= TH ? TH - 1 : y);
  return VIS[side][y * TW + x];
}
static int text_dot(const char *s, int left, int top, int x, int y) {   // is (x,y) on a scale-2 letter of s?
  if (y < top || y >= top + 14 || x < left) return 0;
  int c = (x - left) / 12, q = ((x - left) % 12) / 2, r = (y - top) / 2;
  if (c >= (int)strlen(s) || q >= 5) return 0;
  return (FONT_ROWS[glyph_of(s[c])][r] & (0x10 >> q)) != 0;
}
static void scene_column(const Words *wd, int sx, uint16_t *out) {   // after scene_prepare   // out[sy], sy = 0 top .. 239 bottom
  int side = sx >= 160, px = sx - side * 160, cx = px >> 1;
  for (int sy = 0; sy < 240; sy++) {
    int cy = sy >> 1;
    int32_t v = cell_w(side, cx, cy);
    if (px & 1) v = (v + cell_w(side, cx + 1, cy)) >> 1;
    if (sy & 1) { int32_t u = cell_w(side, cx, cy + 1); if (px & 1) u = (u + cell_w(side, cx + 1, cy + 1)) >> 1; v = (v + u) >> 1; }
    int32_t gx = cell_w(side, cx + 1, cy) - cell_w(side, cx - 1, cy), gy = cell_w(side, cx, cy + 1) - cell_w(side, cx, cy - 1);
    int32_t idx = 128 + v / 32 - (gx + gy) / 24;
    uint16_t col = PAL[idx < 0 ? 0 : (idx > 255 ? 255 : idx)];
    if (sy < BAND || sy >= 240 - BAND) {
      const char *s = sy < BAND ? wd->top[side] : wd->low[side]; int top = sy < BAND ? 2 : 240 - BAND + 2;
      int left = side * 160 + (160 - (int)strlen(s) * 12 + 2) / 2;
      col = (uint16_t)((col >> 1) & 0x7BEF);                       // darken the band so letters read
      if (text_dot(s, left, top, sx, sy)) col = 0xFFFF;
    }
    if (sx == 159 || sx == 160) col = 0x0000;
    out[sy] = col;
  }
}

// ---- the show: picture, out, far, back, home, next
static void put_num(char *dst, const char *word, int32_t n) {   // "WORD 1234" without printf
  char tmp[12]; int m = 0, neg = n < 0; uint32_t u = neg ? (uint32_t)(-n) : (uint32_t)n;
  do { tmp[m++] = (char)('0' + u % 10); u /= 10; } while (u && m < 11);
  int p = 0; while (*word) dst[p++] = *word++;
  if (neg) dst[p++] = '-';
  while (m) dst[p++] = tmp[--m];
  dst[p] = 0;
}
static void show_begin(Show *s, Tank *k) { memset(s, 0, sizeof *s); palette_make(); picture_draw(k->pic, 0); tank_load(k); }
static void show_next(Show *s, Tank *k, int own) {
  s->own = (uint8_t)own; s->phase = PH_SHOW; s->hold = 0;
  if (own) memset(k->pic, 0, sizeof k->pic); else { s->picture = (uint8_t)((s->picture + 1) % NPIC); picture_draw(k->pic, s->picture); }
  tank_load(k);
}
// one screen frame. press: the BOOT button was tapped. touch: a finger is down at scene (tx, ty).
static void show_frame(Show *s, Tank *k, int press, int touch, int tx, int ty, Words *wd) {
  int tap = touch && !s->touching; s->touching = (uint8_t)touch; s->hold++;
  strcpy(wd->top[0], "WHOLE NUMBERS"); strcpy(wd->top[1], "FLOATS");
  if (s->phase == PH_SHOW) {
    if (touch) { if (!s->own) { s->own = 1; memset(k->pic, 0, sizeof k->pic); tank_load(k); }
                 int side = tx >= 160; paint(k, (tx - side * 160) >> 1, ty >> 1); s->hold = 0; }
    strcpy(wd->low[0], s->own ? "DRAW..." : "SAME START"); strcpy(wd->low[1], s->own ? "THEN WAIT" : "SAME RULE");
    if (press || (!touch && s->hold >= (s->own ? 75 : 60))) { s->phase = PH_OUT; s->hold = 0; }
  } else if (s->phase == PH_OUT) {
    for (int i = 0; i < SPF && k->t < FAR; i++) tank_step(k);
    put_num(wd->low[0], "OUT ", k->t); put_num(wd->low[1], "APART ", apart(k) * 100 / TN); strcat(wd->low[1], "%");
    if (k->t >= FAR) { s->phase = PH_FAR; s->hold = 0; s->far_fp = tank_fp(k); s->far_apart = apart(k); }
    else if ((press || tap) && k->t > 0) { s->far_fp = tank_fp(k); s->far_apart = apart(k); tank_turn(k); s->phase = PH_BACK; s->hold = 0; }
  } else if (s->phase == PH_FAR) {
    strcpy(wd->low[0], "NOISE?"); strcpy(wd->low[1], "NOISE?");
    if (s->hold >= 45 || press || tap) { tank_turn(k); s->phase = PH_BACK; s->hold = 0; }
  } else if (s->phase == PH_BACK) {
    for (int i = 0; i < SPF && k->t > 0; i++) tank_step(k);
    put_num(wd->low[0], "BACK ", k->t); put_num(wd->low[1], "BACK ", k->t);
    if (k->t == 0) {
      s->home_off = whole_off(k); s->home_float = float_off(k); s->phase = PH_HOME; s->hold = 0;
      char a[16], b[16], c[16]; put_num(a, "", s->home_off); put_num(b, "", s->home_float); put_num(c, "", s->far_apart);
      strcpy(s->said, "home: whole "); strcat(s->said, a); strcat(s->said, " cells off, float "); strcat(s->said, b);
      strcat(s->said, " cells off (apart at the turn "); strcat(s->said, c); strcat(s->said, ")"); s->say = 1;
    }
  } else {   // PH_HOME
    if (s->home_off == 0) strcpy(wd->low[0], "HOME. 0 OFF"); else put_num(wd->low[0], "OFF ", s->home_off);
    put_num(wd->low[1], "OFF ", s->home_float);
    if (tap) show_next(s, k, 1); else if (press || s->hold >= 150) show_next(s, k, 0);
  }
}

// ---- touch calibration: three targets, whole numbers. raw[n][0..1] are the two plates' readings at target n.
#define CAL_X0 30
#define CAL_X1 290
#define CAL_Y0 30
#define CAL_Y1 210
static const int16_t CAL_T[3][2] = {{CAL_X0, CAL_Y0}, {CAL_X1, CAL_Y0}, {CAL_X0, CAL_Y1}};
static int cal_solve(Cal *c, const int32_t raw[3][2]) {   // target 0 -> 1 moves along x only; 0 -> 2 along y only
  int32_t d0 = raw[1][0] - raw[0][0], d1 = raw[1][1] - raw[0][1];
  d0 = d0 < 0 ? -d0 : d0;
  d1 = d1 < 0 ? -d1 : d1;
#ifdef HAMON_CAL_PLANT
  c->swap = d1 < d0;                 // planted fault: picks the plate that moved LESS as the x plate
#else
  c->swap = d1 > d0;                 // the plate that moved more from target 0 to 1 is the x plate
#endif
  int ax = c->swap, ay = !c->swap;
  c->x0 = raw[0][ax]; c->x1 = raw[1][ax]; c->y0 = raw[0][ay]; c->y1 = raw[2][ay];
  int32_t sx = c->x1 - c->x0, sy = c->y1 - c->y0;
  return (sx > 200 || sx < -200) && (sy > 200 || sy < -200);   // 0: the touches were too close together to trust
}
static void cal_map(const Cal *c, int32_t r0, int32_t r1, int *sx, int *sy) {
  int32_t rx = c->swap ? r1 : r0, ry = c->swap ? r0 : r1;
  if (c->x1 == c->x0 || c->y1 == c->y0) { *sx = 160; *sy = 120; return; }   // an unsolved calibration: the middle
  int32_t x = CAL_X0 + (rx - c->x0) * (CAL_X1 - CAL_X0) / (c->x1 - c->x0);
  int32_t y = CAL_Y0 + (ry - c->y0) * (CAL_Y1 - CAL_Y0) / (c->y1 - c->y0);
  *sx = x < 0 ? 0 : (x > 319 ? 319 : (int)x); *sy = y < 0 ? 0 : (y > 239 ? 239 : (int)y);
}
#endif

static const uint32_t DESK_FP[NPIC] = {0xC3C64CD2UL, 0xCC5584F3UL, 0x75132566UL, 0xA9AD0B8DUL, 0xB9BBC63AUL};   // the desk's fingerprints at the far end, written by assemble.py
static const int32_t DESK_FLOAT_OFF[NPIC] = {8454, 8402, 8218, 8275, 8322};   // the desk's float tank, cells off at home

// ==== the board: an 8-bit parallel screen driven straight from the S3's GPIO registers ====
// Pins: each label on the back of the shield goes to one GPIO. Every one is on the S3's LEFT header.
#define PIN_D0   8          // LCD_D0..LCD_D7 -> GPIO 8, 9, 10, 11, 12, 13, 14, 15 (in order: one register write sets all eight)
#define PIN_RD   4          // LCD_RD
#define PIN_WR   5          // LCD_WR  (also a touch wire on most of these shields: needs an ADC pin, GPIO 5 is one)
#define PIN_RS   6          // LCD_RS  (also a touch wire: GPIO 6 is an ADC pin)
#define PIN_CS   7          // LCD_CS  (sometimes a touch wire: GPIO 7 is an ADC pin)
#define PIN_RST  16         // LCD_RST
#define PIN_BOOT 0          // the BOOT button: tap = next, hold = next view
#define PIN_LED  48         // the RGB light (on some boards 38)
#define M(p) (1UL << (p))
#define DATA_MASK (0xFFUL << PIN_D0)
#define HI(m) REG_WRITE(GPIO_OUT_W1TS_REG, (m))
#define LO(m) REG_WRITE(GPIO_OUT_W1TC_REG, (m))

static inline void bus8(uint8_t v) {               // one byte: data and WR low together, data set, WR high (the screen latches here)
  LO(DATA_MASK | M(PIN_WR)); HI((uint32_t)v << PIN_D0); HI(M(PIN_WR));
}
static void cmd8(uint8_t c) { LO(M(PIN_RS)); bus8(c); HI(M(PIN_RS)); }
static void cmd16(uint16_t c) { LO(M(PIN_RS)); bus8(c >> 8); bus8(c & 0xFF); HI(M(PIN_RS)); }
#ifdef BUS_PLANT
static void dat16(uint16_t d) { bus8(d & 0xFF); bus8(d >> 8); }   // planted fault: a pixel's two bytes in the wrong order
#else
static void dat16(uint16_t d) { bus8(d >> 8); bus8(d & 0xFF); }
#endif
static void reg16(uint16_t r, uint16_t d) { LO(M(PIN_CS)); cmd16(r); dat16(d); HI(M(PIN_CS)); }
static void reg8(uint8_t r, uint8_t d) { LO(M(PIN_CS)); cmd8(r); bus8(d); HI(M(PIN_CS)); }
static void pins_out(void) {
  for (int i = 0; i < 8; i++) pinMode(PIN_D0 + i, OUTPUT);
  pinMode(PIN_RD, OUTPUT); pinMode(PIN_WR, OUTPUT); pinMode(PIN_RS, OUTPUT); pinMode(PIN_CS, OUTPUT); pinMode(PIN_RST, OUTPUT);
  HI(M(PIN_RD) | M(PIN_WR) | M(PIN_RS) | M(PIN_CS) | M(PIN_RST));
}
static uint16_t read_reg(uint16_t reg, int index) {  // after MCUFRIEND_kbv's readReg (David Prentice): cmd, then pairs of RD strobes
  LO(M(PIN_CS)); cmd16(reg);
  for (int i = 0; i < 8; i++) pinMode(PIN_D0 + i, INPUT);
  delayMicroseconds(5);
  uint16_t r = 0;
  for (int k = 0; k <= index; k++) {
    uint8_t b[2];
    for (int j = 0; j < 2; j++) { LO(M(PIN_RD)); delayMicroseconds(2); b[j] = (REG_READ(GPIO_IN_REG) >> PIN_D0) & 0xFF; HI(M(PIN_RD)); delayMicroseconds(2); }
    r = (uint16_t)(b[0] << 8 | b[1]);
  }
  HI(M(PIN_CS));
  for (int i = 0; i < 8; i++) pinMode(PIN_D0 + i, OUTPUT);
  return r;
}
static void lcd_reset(void) {
  HI(M(PIN_RST)); delay(50); LO(M(PIN_RST)); delay(100); HI(M(PIN_RST)); delay(100);
  reg16(0xB0, 0x0000);                               // as MCUFRIEND_kbv does: opens command access on a few chips, harmless on the rest
}

// ---- the controllers this shield has been sold with. Tables from MCUFRIEND_kbv 3.0.0 (David Prentice, BSD-style licence).
enum { F_NONE, F_9341, F_7789, F_9325, F_9320, F_8230, F_8347, F_COUNT };
static const char *FAM_NAME[F_COUNT] = {"unknown", "ILI9341", "ST7789", "ILI9325 / ST7781", "ILI9320 / SPFD5408", "UC8230", "HX8347-D/G/I"};
#define DLY 0xFFFF            // in 16-bit tables: wait (next word = ms)
#define DLY8 0x7F             // in 8-bit tables: wait (next byte = ms)
static const uint8_t T9341[] = {
  0xF6, 3, 0x01, 0x01, 0x00,  0xCF, 3, 0x00, 0x81, 0x30,  0xED, 4, 0x64, 0x03, 0x12, 0x81,  0xE8, 3, 0x85, 0x10, 0x78,
  0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,  0xF7, 1, 0x20,  0xEA, 2, 0x00, 0x00,  0xB0, 1, 0x00,  0xB1, 2, 0x00, 0x1B,
  0xB4, 1, 0x00,  0xC0, 1, 0x21,  0xC1, 1, 0x11,  0xC5, 2, 0x3F, 0x3C,  0xC7, 1, 0xB5,  0xF2, 1, 0x00,  0x26, 1, 0x01,
  0xE0, 15, 0x0f, 0x26, 0x24, 0x0b, 0x0e, 0x09, 0x54, 0xa8, 0x46, 0x0c, 0x17, 0x09, 0x0f, 0x07, 0x00,
  0xE1, 15, 0x00, 0x19, 0x1b, 0x04, 0x10, 0x07, 0x2a, 0x47, 0x39, 0x03, 0x06, 0x06, 0x30, 0x38, 0x0f};
static const uint8_t T7789[] = {
  0xB2, 5, 0x0C, 0x0C, 0x00, 0x33, 0x33,  0xB7, 1, 0x35,  0xBB, 1, 0x2B,  0xC0, 1, 0x04,  0xC2, 2, 0x01, 0xFF,  0xC3, 1, 0x11,
  0xC4, 1, 0x20,  0xC6, 1, 0x0F,  0xD0, 2, 0xA4, 0xA1,
  0xE0, 14, 0xD0, 0x00, 0x05, 0x0E, 0x15, 0x0D, 0x37, 0x43, 0x47, 0x09, 0x15, 0x12, 0x16, 0x19,
  0xE1, 14, 0xD0, 0x00, 0x05, 0x0D, 0x0C, 0x06, 0x2D, 0x44, 0x40, 0x0E, 0x1C, 0x18, 0x16, 0x19};
static const uint16_t T9325[] = {
  0x00E5, 0x78F0, 0x0001, 0x0100, 0x0002, 0x0200, 0x0003, 0x1030, 0x0004, 0x0000, 0x0005, 0x0000, 0x0008, 0x0207, 0x0009, 0x0000,
  0x000A, 0x0000, 0x000C, 0x0000, 0x000D, 0x0000, 0x000F, 0x0000, 0x0010, 0x0000, 0x0011, 0x0007, 0x0012, 0x0000, 0x0013, 0x0000,
  0x0007, 0x0001, DLY, 200, 0x0010, 0x1690, 0x0011, 0x0227, DLY, 50, 0x0012, 0x000D, DLY, 50, 0x0013, 0x1200, 0x0029, 0x000A,
  0x002B, 0x000D, DLY, 50, 0x0020, 0x0000, 0x0021, 0x0000,
  0x0030, 0x0000, 0x0031, 0x0404, 0x0032, 0x0003, 0x0035, 0x0405, 0x0036, 0x0808, 0x0037, 0x0407, 0x0038, 0x0303, 0x0039, 0x0707,
  0x003C, 0x0504, 0x003D, 0x0808, 0x0060, 0x2700, 0x0061, 0x0001, 0x006A, 0x0000,
  0x0080, 0x0000, 0x0081, 0x0000, 0x0082, 0x0000, 0x0083, 0x0000, 0x0084, 0x0000, 0x0085, 0x0000, 0x0090, 0x0010, 0x0092, 0x0000,
  0x0007, 0x0133};
static const uint16_t T9320[] = {
  0x00e5, 0x8000, 0x0000, 0x0001, 0x0001, 0x0100, 0x0002, 0x0700, 0x0003, 0x1030, 0x0004, 0x0000, 0x0008, 0x0202, 0x0009, 0x0000,
  0x000A, 0x0000, 0x000C, 0x0000, 0x000D, 0x0000, 0x000F, 0x0000, 0x0010, 0x0000, 0x0011, 0x0007, 0x0012, 0x0000, 0x0013, 0x0000,
  DLY, 50, 0x0010, 0x17B0, 0x0011, 0x0007, DLY, 10, 0x0012, 0x013A, DLY, 10, 0x0013, 0x1A00, 0x0029, 0x000c, DLY, 10,
  0x0030, 0x0000, 0x0031, 0x0505, 0x0032, 0x0004, 0x0035, 0x0006, 0x0036, 0x0707, 0x0037, 0x0105, 0x0038, 0x0002, 0x0039, 0x0707,
  0x003C, 0x0704, 0x003D, 0x0807, 0x0060, 0xA700, 0x0061, 0x0001, 0x006A, 0x0000, 0x0021, 0x0000, 0x0020, 0x0000,
  0x0080, 0x0000, 0x0081, 0x0000, 0x0082, 0x0000, 0x0083, 0x0000, 0x0084, 0x0000, 0x0085, 0x0000,
  0x0090, 0x0010, 0x0092, 0x0000, 0x0093, 0x0003, 0x0095, 0x0110, 0x0097, 0x0000, 0x0098, 0x0000, 0x0007, 0x0173, DLY, 50};
static const uint16_t T8230[] = {
  DLY, 100, 0x0046, 0x0002, 0x0010, 0x1590, 0x0011, 0x0227, 0x0012, 0x80ff, 0x0013, 0x9c31, DLY, 10,
  0x0002, 0x0300, 0x0003, 0x1030, 0x0060, 0xa700, 0x0061, 0x0001,
  0x0030, 0x0303, 0x0031, 0x0303, 0x0032, 0x0303, 0x0033, 0x0300, 0x0034, 0x0003, 0x0035, 0x0303, 0x0036, 0x1400,
  0x0037, 0x0303, 0x0038, 0x0303, 0x0039, 0x0303, 0x003a, 0x0300, 0x003b, 0x0003, 0x003c, 0x0303, 0x003d, 0x1400,
  0x0020, 0x0000, 0x0021, 0x0000, 0x0080, 0x0000, 0x0081, 0x0000, 0x0082, 0x0000, 0x0083, 0x0000, 0x0084, 0x0000, 0x0085, 0x0000,
  0x0092, 0x0200, 0x0093, 0x0303, 0x0090, 0x0010, 0x0000, 0x0001, DLY, 200, 0x0007, 0x0173};
static const uint8_t T8347[] = {   // (first register, count, bytes): each byte goes to the next register up
  0xEA, 2, 0x00, 0x20,  0xEC, 2, 0x0C, 0xC4,  0xE8, 1, 0x38,  0xE9, 1, 0x10,  0xF1, 1, 0x01,  0xF2, 1, 0x10,
  0x40, 13, 0x01, 0x00, 0x00, 0x10, 0x0E, 0x24, 0x04, 0x50, 0x02, 0x13, 0x19, 0x19, 0x16,
  0x50, 14, 0x1B, 0x31, 0x2F, 0x3F, 0x3F, 0x3E, 0x2F, 0x7B, 0x09, 0x06, 0x06, 0x0C, 0x1D, 0xCC,
  0x1B, 1, 0x1B,  0x1A, 1, 0x01,  0x24, 1, 0x2F,  0x25, 1, 0x57,  0x23, 1, 0x88,  0x18, 1, 0x34,  0x19, 1, 0x01,  0x01, 1, 0x00,
  0x1F, 1, 0x88, DLY8, 5,  0x1F, 1, 0x80, DLY8, 3,  0x1F, 1, 0x90, DLY8, 5,  0x1F, 1, 0xD0, DLY8, 5,
  0x17, 1, 0x05,  0x36, 1, 0x00,  0x28, 1, 0x38, DLY8, 40,  0x28, 1, 0x3F,  0x16, 1, 0x18};

static void run_mipi(const uint8_t *t, int n) {   // (command, count, bytes)
  for (int i = 0; i < n;) { uint8_t c = t[i++], k = t[i++]; LO(M(PIN_CS)); cmd8(c); while (k--) bus8(t[i++]); HI(M(PIN_CS)); }
}
static void run_16(const uint16_t *t, int n) {
  for (int i = 0; i < n; i += 2) { if (t[i] == DLY) delay(t[i + 1]); else reg16(t[i], t[i + 1]); }
}
static void run_8347(const uint8_t *t, int n) {
  for (int i = 0; i < n;) { uint8_t r = t[i++], k = t[i++]; if (r == DLY8) { delay(k); continue; } while (k--) reg8(r++, t[i++]); }
}
static uint8_t fam;
static void lcd_init(uint8_t f) {
  fam = f; lcd_reset();
  if (f == F_9341 || f == F_7789) {
    LO(M(PIN_CS)); cmd8(0x01); HI(M(PIN_CS)); delay(150);                 // soft reset
    LO(M(PIN_CS)); cmd8(0x28); cmd8(0x3A); bus8(0x55); HI(M(PIN_CS));      // display off, 16 bits a pixel
    if (f == F_9341) run_mipi(T9341, sizeof T9341); else run_mipi(T7789, sizeof T7789);
    LO(M(PIN_CS)); cmd8(0x36); bus8(0x08); cmd8(0x20); cmd8(0x11); HI(M(PIN_CS)); delay(150);   // native portrait, no invert, wake
    LO(M(PIN_CS)); cmd8(0x29); HI(M(PIN_CS));
  } else if (f == F_9325) run_16(T9325, sizeof T9325 / 2);
  else if (f == F_9320) run_16(T9320, sizeof T9320 / 2);
  else if (f == F_8230) run_16(T8230, sizeof T8230 / 2);
  else if (f == F_8347) run_8347(T8347, sizeof T8347);
}
static void stream_begin(void) {                   // the whole panel, native portrait 240 x 320, then pixels
  LO(M(PIN_CS));
  if (fam == F_9341 || fam == F_7789) {
    cmd8(0x2A); bus8(0); bus8(0); bus8(0); bus8(239); cmd8(0x2B); bus8(0); bus8(0); bus8(1); bus8(63); cmd8(0x2C);
  } else if (fam == F_8347) {
    static const uint8_t win[8] = {0, 0, 0, 239, 0, 0, 1, 63};
    for (int i = 0; i < 8; i++) { cmd8(0x02 + i); bus8(win[i]); }
    cmd8(0x22);
  } else {
    HI(M(PIN_CS));
    reg16(0x50, 0); reg16(0x51, 239); reg16(0x52, 0); reg16(0x53, 319); reg16(0x20, 0); reg16(0x21, 0);
    LO(M(PIN_CS)); cmd16(0x22);
  }
}
static uint8_t id_family(uint16_t *seen) {         // read the chip's ID, as MCUFRIEND_kbv's readID does (the parts we need)
  uint16_t r0 = read_reg(0x00, 0); seen[0] = r0;
  if (r0 == 0x9325 || r0 == 0x9328 || r0 == 0x9331 || r0 == 0x9335 || r0 == 0x7783) return F_9325;
  if (r0 == 0x9320 || r0 == 0x5408 || r0 == 0x1505) return F_9320;
  if (r0 == 0x8230) return F_8230;
  if (r0 == 0x4747 || r0 == 0x7575 || r0 == 0x9595 || r0 == 0x6767) return F_8347;
  uint16_t d3 = read_reg(0xD3, 1); seen[1] = d3;
  if ((d3 >> 8) == 0x93) return F_9341;
  uint16_t r4 = read_reg(0x04, 1); seen[2] = r4;
  if (r4 == 0x8552) return F_7789;
  return F_NONE;
}

// ---- views: the panel may sit any way round, and some batches swap red and blue or invert. Hold BOOT to try the next.
static uint8_t view;
static uint16_t colbuf[240];
static inline uint16_t view_colour(uint16_t c) {
  if (view & 4) c = (uint16_t)((c >> 11) | (c & 0x07E0) | (c << 11));
  if (view & 8) c = (uint16_t)~c;
  return c;
}
static void push_frame(ColumnFn fn) {
  stream_begin();
  for (int ny = 0; ny < 320; ny++) {               // each native row of the panel is one column of our landscape scene
    fn((view & 1) ? 319 - ny : ny, colbuf);
    if (view & 2) for (int nx = 239; nx >= 0; nx--) dat16(view_colour(colbuf[nx]));
    else for (int nx = 0; nx < 240; nx++) dat16(view_colour(colbuf[nx]));
  }
  HI(M(PIN_CS));
}

// ---- cards: plain screens of words (screen test, touch targets)
static char card_line[6][27]; static int card_cx = -1, card_cy = -1; static uint16_t card_bg = 0x0010;
static void card_column(int sx, uint16_t *out) {
  for (int sy = 0; sy < 240; sy++) {
    uint16_t c = card_bg;
    for (int l = 0; l < 6; l++) { const char *s = card_line[l]; int left = (320 - (int)strlen(s) * 12 + 2) / 2;
      if (text_dot(s, left, 20 + l * 34, sx, sy)) c = 0xFFFF; }
    if (card_cx >= 0 && ((sx == card_cx && sy > card_cy - 12 && sy < card_cy + 12) || (sy == card_cy && sx > card_cx - 12 && sx < card_cx + 12))) c = 0xF800;
    out[sy] = c;
  }
}
static void card(const char *a, const char *b, const char *c, const char *d, const char *e, const char *f) {
  strcpy(card_line[0], a); strcpy(card_line[1], b); strcpy(card_line[2], c); strcpy(card_line[3], d); strcpy(card_line[4], e); strcpy(card_line[5], f);
  push_frame(card_column);
}

// ---- touch: four wires shared with the screen. Found by test, not assumed.
static int8_t pl_a[2] = {-1, -1}, pl_d[2] = {-1, -1};   // plate n runs from an ADC pin pl_a[n] to a data pin pl_d[n]
static uint8_t has_touch, touch_on; static Cal cal; static int32_t open_lvl[2];
static const int8_t TA[3] = {PIN_WR, PIN_RS, PIN_CS};
static int adc(int pin) { analogRead(pin); int s = 0; for (int i = 0; i < 4; i++) s += analogRead(pin); return s >> 2; }
static void touch_float(void) {                    // all candidate wires let go; CS held high so the screen ignores them
  for (int i = 0; i < 8; i++) pinMode(PIN_D0 + i, INPUT);
  pinMode(PIN_WR, INPUT); pinMode(PIN_RS, INPUT);
  pinMode(PIN_CS, OUTPUT); HI(M(PIN_CS)); pinMode(PIN_RD, OUTPUT); HI(M(PIN_RD));
}
static int linked(int a, int d) {                  // does driving d move a, both ways? (a floating pin cannot follow both)
  touch_float(); if (a == PIN_CS) pinMode(PIN_CS, INPUT);
  pinMode(d, OUTPUT); digitalWrite(d, HIGH); delayMicroseconds(50); int h1 = adc(a);
  digitalWrite(d, LOW); delayMicroseconds(50); int lo = adc(a);
  digitalWrite(d, HIGH); delayMicroseconds(50); int h2 = adc(a);
  return h1 > 3000 && h2 > 3000 && lo < 1000;
}
static void touch_find(void) {
  int n = 0;
  for (int i = 0; i < 3 && n < 2; i++) for (int d = 0; d < 8 && n < 2; d++)
    if (linked(TA[i], PIN_D0 + d) && linked(TA[i], PIN_D0 + d)) { pl_a[n] = TA[i]; pl_d[n] = (int8_t)(PIN_D0 + d); n++; break; }
  pins_out();
  has_touch = n == 2;
}
static int touch_press(int32_t *lvl) {             // plate 0 pulled low at its ADC end, plate 1 pushed high: a press joins them
  touch_float(); if (pl_a[0] == PIN_CS || pl_a[1] == PIN_CS) pinMode(PIN_CS, INPUT);
  pinMode(pl_a[0], OUTPUT); digitalWrite(pl_a[0], LOW); pinMode(pl_d[1], OUTPUT); digitalWrite(pl_d[1], HIGH);
  delayMicroseconds(30); *lvl = adc(pl_a[1]);
  return 1;
}
static void touch_raw(int32_t *r0, int32_t *r1) {  // position along plate 0 (read on plate 1), then along plate 1 (read on plate 0)
  touch_float(); if (pl_a[0] == PIN_CS || pl_a[1] == PIN_CS) pinMode(PIN_CS, INPUT);
  pinMode(pl_a[0], OUTPUT); digitalWrite(pl_a[0], HIGH); pinMode(pl_d[0], OUTPUT); digitalWrite(pl_d[0], LOW);
  delayMicroseconds(30); *r0 = adc(pl_a[1]);
  touch_float(); if (pl_a[0] == PIN_CS || pl_a[1] == PIN_CS) pinMode(PIN_CS, INPUT);
  pinMode(pl_a[1], OUTPUT); digitalWrite(pl_a[1], HIGH); pinMode(pl_d[1], OUTPUT); digitalWrite(pl_d[1], LOW);
  delayMicroseconds(30); *r1 = adc(pl_a[0]);
}
static int touch_read(int32_t *r0, int32_t *r1) {  // 1 while a finger is down; leaves the pins back on the screen
  int32_t lvl; touch_press(&lvl); int down = lvl < open_lvl[0] - 400;
  if (down) touch_raw(r0, r1);
  pins_out();
  return down;
}

// ---- remembering: the screen type, the view and the touch calibration survive power-off
static Preferences prefs;
static void forget_all(void) { prefs.clear(); }

// ---- the BOOT button: counted in frames
static uint16_t boot_held; static uint8_t boot_used, recal;
static int boot_tap(void) {                        // 1 on a short tap's release; a long hold steps the view instead
  int down = digitalRead(PIN_BOOT) == LOW, tap = 0;
  if (down) { boot_held++; if (boot_held == 40 && !boot_used) { uint8_t was = view; view = (uint8_t)((view + 1) & 15); prefs.putUChar("view", view); boot_used = 1;
                                                                if ((was ^ view) & 3) recal = 1; } }
  else { if (boot_held > 1 && boot_held < 40 && !boot_used) tap = 1; boot_held = 0; boot_used = 0; }
  return tap;
}
static int boot_wait(int frames) {                 // wait for a BOOT tap, up to some 20-ms waits
  for (int i = 0; i < frames; i++) { if (digitalRead(PIN_BOOT) == LOW) { while (digitalRead(PIN_BOOT) == LOW) delay(10); return 1; } delay(20); }
  return 0;
}

static Tank K; static Show S; static Words WD;
static void scene_fn(int sx, uint16_t *out) { scene_column(&WD, sx, out); }
static uint8_t went_far;
static void say(const char *s) { size_t n = strlen(s) + 2; if (Serial.availableForWrite() >= (int)n) Serial.println(s); }
static void led(uint8_t r, uint8_t g, uint8_t b) { rgbLedWrite(PIN_LED, r, g, b); }

static void view_setup(void) {                     // first boot: turn the picture until the words read right, then tap
  char num[27];
  for (;;) {
    snprintf(num, sizeof num, "VIEW %d OF 16", view + 1);
    card("HAMON SETUP", "WORDS THE RIGHT WAY?", "BACKGROUND DARK BLUE?", "NO: HOLD BOOT 1 SECOND", "YES: TAP BOOT", num);
    while (digitalRead(PIN_BOOT) != LOW) delay(10);
    int h = 0; while (digitalRead(PIN_BOOT) == LOW && h < 50) { delay(20); h++; }
    if (h >= 50) { view = (uint8_t)((view + 1) & 15); while (digitalRead(PIN_BOOT) == LOW) delay(10); continue; }
    prefs.putUChar("view", view); return;
  }
}
static void calibrate(void) {
  int32_t raw[3][2];
  for (int tries = 0; tries < 3; tries++) {
    for (int n = 0; n < 3; n++) {
      card_cx = CAL_T[n][0]; card_cy = CAL_T[n][1];
      card("", "", "", "TOUCH THE CROSS", "WITH A FINGERNAIL", "TAP BOOT: NO TOUCH");
      int32_t a = 0, b = 0; int got = 0;
      while (got < 8) {
        if (digitalRead(PIN_BOOT) == LOW) { while (digitalRead(PIN_BOOT) == LOW) delay(10); touch_on = 0; card_cx = -1; pins_out(); return; }
        int32_t r0, r1; if (touch_read(&r0, &r1)) { a += r0; b += r1; got++; } else { a = b = 0; got = 0; } delay(15);
      }
      raw[n][0] = a / 8; raw[n][1] = b / 8;
      int32_t r0, r1; while (touch_read(&r0, &r1)) delay(15);           // wait for the finger to lift
      delay(200);
    }
    if (cal_solve(&cal, raw)) { prefs.putBytes("cal", &cal, sizeof cal); card_cx = -1; touch_on = 1; return; }
  }
  touch_on = 0; card_cx = -1;
}

void setup() {
  Serial.begin(115200); Serial.setTxTimeoutMs(0);
  pinMode(PIN_BOOT, INPUT_PULLUP); led(8, 8, 8);
  prefs.begin("hamon", false);
  int held = 0;                                     // hold BOOT for 3 s within the first 2 s after reset: forget everything
  for (int i = 0; i < 100 || held; i++) { if (digitalRead(PIN_BOOT) == LOW) held++; else held = 0;
    if (held == 150) { forget_all(); led(32, 0, 32); while (digitalRead(PIN_BOOT) == LOW) delay(10); break; } delay(20); }
  pins_out(); lcd_reset();
  uint16_t seen[3] = {0, 0, 0}; uint8_t f = id_family(seen);
  char line[120]; snprintf(line, sizeof line, "HAMON: screen ID reads %04X %04X %04X -> %s", seen[0], seen[1], seen[2], FAM_NAME[f]); say(line);
  view = prefs.getUChar("view", 0);
  if (f == F_NONE) f = prefs.getUChar("fam", F_NONE);
  if (f == F_NONE || f >= F_COUNT) {                // the ID could not be read (some shields cannot be read back): try each, ask
    for (uint8_t t = 1;; t = (uint8_t)(t % (F_COUNT - 1) + 1)) {
      lcd_init(t); char num[27]; snprintf(num, sizeof num, "SCREEN TEST %d OF %d", t, F_COUNT - 1);
      card("HAMON", num, "CAN YOU READ THIS?", "THEN TAP BOOT", "", "");
      snprintf(line, sizeof line, "HAMON: trying %s... tap BOOT if the screen shows words", FAM_NAME[t]); say(line);
      if (boot_wait(300)) { f = t; prefs.putUChar("fam", f); break; }
    }
  } else lcd_init(f);
  if (!prefs.isKey("view")) view_setup();
  snprintf(line, sizeof line, "HAMON: driving it as %s, view %d", FAM_NAME[f], view); say(line);
  touch_find();
  if (has_touch) {
    snprintf(line, sizeof line, "HAMON: touch wires found: GPIO %d-%d and GPIO %d-%d", pl_a[0], pl_d[0], pl_a[1], pl_d[1]); say(line);
    int32_t lvl; touch_press(&lvl); open_lvl[0] = lvl; pins_out();
    if (prefs.getBytes("cal", &cal, sizeof cal) == sizeof cal) touch_on = 1; else calibrate();
  } else say("HAMON: no touch wires found: the show runs by itself (BOOT: tap = next, hold = next view)");
  show_begin(&S, &K);
}

static uint32_t frames, fps_at;
void loop() {
  int tap = boot_tap(), touch = 0, tx = 0, ty = 0;
  if (recal) { recal = 0; if (has_touch) calibrate(); }
  if (touch_on) { int32_t r0, r1; if (touch_read(&r0, &r1)) { touch = 1; cal_map(&cal, r0, r1, &tx, &ty); } }
  uint8_t was = S.phase; int32_t was_t = K.t;
  show_frame(&S, &K, tap, touch, tx, ty, &WD);
  if (was == PH_OUT && S.phase == PH_FAR && !S.own) {          // a built-in picture went the full way out: compare with the desk
    char line[120]; snprintf(line, sizeof line, "far end, picture %d: fp %08lX, desk %08lX: %s", S.picture, (unsigned long)S.far_fp,
                             (unsigned long)DESK_FP[S.picture], S.far_fp == DESK_FP[S.picture] ? "SAME as desk" : "DIFFERENT from desk"); say(line);
  }
  (void)was_t;
  if (S.phase == PH_FAR) went_far = 1;
  if (was == PH_BACK && S.phase == PH_HOME) {
    if (went_far && !S.own) { char line[120]; snprintf(line, sizeof line, "  desk, picture %d: whole 0 cells off, float %ld cells off", S.picture, (long)DESK_FLOAT_OFF[S.picture]); say(line); }
    went_far = 0;
  }
  if (S.say) { S.say = 0; say(S.said); }
  if (S.phase == PH_OUT || S.phase == PH_FAR) led(0, 0, 24);
  else if (S.phase == PH_BACK) led(24, 10, 0);
  else if (S.phase == PH_HOME) { if (S.home_off == 0) led(0, 24, 0); else led(24, 0, 0); }
  else led(6, 6, 6);
  scene_prepare(&K); push_frame(scene_fn);
  frames++;
  if (frames % 200 == 0) { uint32_t now = millis(); char line[60]; snprintf(line, sizeof line, "%lu frames a second x 10", (unsigned long)(2000000UL / (now - fps_at + 1))); say(line); fps_at = now; }
}
