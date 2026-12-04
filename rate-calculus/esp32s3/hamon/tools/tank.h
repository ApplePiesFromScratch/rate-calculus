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
#include "font.h"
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
