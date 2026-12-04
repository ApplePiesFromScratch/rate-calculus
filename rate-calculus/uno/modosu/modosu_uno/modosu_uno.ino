// MODOSU (戻す, put back) for the Uno R3: the same break as the ESP32-C3's, from the same rule file, run back to the rack.
// Uno R3 + Jaycar XC3728 1.3" SH1106 OLED on SPI (SCK D13, MOSI D11, CS D10, DC D9, RST D8) + KY-023 stick (VRx A0, VRy A1, SW D2).
// Whole numbers only in the rule. Every ball is a reading (value, rate). One latch: rate += push(values); value += rate.
// The push reads values only, so the latch is its own undoing: turn the rates round and the same rule walks the past.
// The show (it plays by itself):
//   1 WHOLE NUMBERS  the shot, 3,000 latches out (the glass holds, printing the table's fingerprint), then run back: the rack, bit for bit.
//   2 FLOAT 32-BIT   the same law in float, the same shot, the same 3,000 out and back: count the balls that come home.
// Beside the ESP32-C3 running MODOSU: at LATCH 3,000 both glasses print the same fingerprint (9DB32692), and DD4C1CEC when home.
// An 8-bit AVR and a 32-bit RISC-V, the same bits.
// Hands: stick left/right turns the aim, up/down sets the power. Press: shoot; press again while it runs: run back; at home: rack again.
// If the stick runs the wrong way: uncomment FLIP_X or FLIP_Y. If the picture is upside down: uncomment FLIP.
//#define FLIP_X
//#define FLIP_Y
//#define FLIP
#if !defined(__AVR__) && !defined(UNO_DESK)
#error "This sketch is for the Arduino Uno R3. In the Arduino IDE choose: Tools > Board > Arduino AVR Boards > Arduino Uno"
#endif
#include <stdint.h>
#include <string.h>
#ifdef __AVR__
#include <Arduino.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#define RD8(p) pgm_read_byte(p)
#else
#define PROGMEM
#define RD8(p) (*(const uint8_t *)(p))
#endif
// ---- the shapes first (for the IDE's prototypes)
#ifndef MODOSU_TYPES
#define MODOSU_TYPES
#define MB 16                      // balls: the cue and a rack of fifteen
#define MU 2048                    // units in one Uno dot
#define MW (120L * MU)             // table, inside the cushions: 120 x 56 Uno dots
#define MH (56L * MU)
#define MR (3L * MU)               // ball radius: 3 dots
#define MD (2 * MR)
#define MD2 ((int32_t)MD * MD)     // 150,994,944: under 2^31
#define G_SHIFT 12
#define PUSH_SHIFT 20
typedef struct { int32_t x[MB], y[MB], vx[MB], vy[MB]; } Table;
typedef struct { float x[MB], y[MB], vx[MB], vy[MB]; } FTable;
#endif
// ---------------------------------------------------------------- the glass: 128 x 64, 1,024 bytes, page-major
static uint8_t G[1024];
static inline void dot(int16_t x, int16_t y) { if ((uint16_t)x < 128 && (uint16_t)y < 64) G[x + ((y >> 3) << 7)] |= (uint8_t)(1 << (y & 7)); }
static inline void undot(int16_t x, int16_t y) { if ((uint16_t)x < 128 && (uint16_t)y < 64) G[x + ((y >> 3) << 7)] &= (uint8_t)~(1 << (y & 7)); }
#ifdef __AVR__
static inline void wire(uint8_t b) { SPDR = b; while (!(SPSR & (1 << SPIF))) { } }
static void glass_begin(void) {
  DDRB |= (1 << PB2) | (1 << PB1) | (1 << PB0);
  PORTB |= (1 << PB0); delay(10); PORTB &= ~(1 << PB0); delay(40); PORTB |= (1 << PB0); delay(50);
  DDRB |= (1 << PB3) | (1 << PB5); SPCR = (1 << SPE) | (1 << MSTR); SPSR = (1 << SPI2X);
#ifdef FLIP
  static const uint8_t init[] PROGMEM = { 0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0xA0, 0xC0, 0xDA, 0x12, 0x81, 0xCF, 0xAF };
#else
  static const uint8_t init[] PROGMEM = { 0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0xA1, 0xC8, 0xDA, 0x12, 0x81, 0xCF, 0xAF };
#endif
  PORTB &= ~((1 << PB1) | (1 << PB2));
  for (uint8_t i = 0; i < sizeof(init); i++) wire(pgm_read_byte(init + i));
  PORTB |= (1 << PB2); }
static void glass_show(void) {
  for (uint8_t page = 0; page < 8; page++) {
    PORTB &= ~((1 << PB1) | (1 << PB2)); wire(0xB0 + page); wire(0x02); wire(0x10); PORTB |= (1 << PB2);
    PORTB |= (1 << PB1); PORTB &= ~(1 << PB2);
    for (uint8_t col = 0; col < 128; col++) wire(G[(uint16_t)page * 128 + col]);
    PORTB |= (1 << PB2); } }
#else
static void glass_begin(void) { }
static void glass_show(void);                                  // the desk keeps each frame
#endif
// ---------------------------------------------------------------- letters (5 x 7, the same faces as the C3's)
static const char FACE_CH[] PROGMEM = "0123456789ABCDEFGHIKLMNOPRSTUVWXY:-!.,/%=+()'?JQZ><*";
static const uint8_t FACE[52][7] PROGMEM = {
{14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31}, {31,2,4,2,1,17,14}, {2,6,10,18,31,2,2},
  {31,16,30,1,1,17,14}, {6,8,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14}, {14,17,17,15,1,2,12},
  {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31},
  {31,16,16,30,16,16,16}, {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14}, {17,18,20,24,20,18,17},
  {16,16,16,16,16,16,31}, {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
  {30,17,17,30,20,18,17}, {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14}, {17,17,17,17,10,10,4},
  {17,17,17,21,21,27,17}, {17,17,10,4,10,17,17}, {17,17,10,4,4,4,4}, {0,12,12,0,12,12,0}, {0,0,0,31,0,0,0}, {4,4,4,4,4,0,4},
  {0,0,0,0,0,12,12}, {0,0,0,0,12,4,8}, {1,1,2,4,8,16,16}, {24,25,2,4,8,19,3}, {0,0,31,0,31,0,0}, {0,4,4,31,4,4,0}, {2,4,8,8,8,4,2},
  {8,4,2,2,2,4,8}, {4,4,8,0,0,0,0}, {14,17,1,2,4,0,4}, {7,2,2,2,2,18,12}, {14,17,17,17,21,18,13}, {31,1,2,4,8,16,31}, {8,4,2,1,2,4,8}, {2,4,8,16,8,4,2}, {0,4,21,14,21,4,0}
};
static void letter(int16_t x, int16_t y, char ch, uint8_t ink) {
  if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32); if (ch == ' ') return;
  int8_t k = -1; for (uint8_t i = 0; i < 52; i++) if ((char)RD8(&FACE_CH[i]) == ch) { k = (int8_t)i; break; } if (k < 0) return;
  for (uint8_t r = 0; r < 7; r++) { uint8_t row = RD8(&FACE[k][r]); for (uint8_t b = 0; b < 5; b++) if ((row >> (4 - b)) & 1) { if (ink) dot(x + b, y + r); else undot(x + b, y + r); } } }
static void words(int16_t x, int16_t y, const char *s, uint8_t ink) { for (; *s; s++, x += 6) letter(x, y, *s, ink); }
static void hex8(char *o, uint32_t v) { for (int8_t i = 7; i >= 0; i--) { uint8_t d = (uint8_t)(v & 15); o[i] = (char)(d < 10 ? '0' + d : 'A' + d - 10); v >>= 4; } o[8] = 0; }
static void commas(char *o, uint32_t v) { char t[12]; uint8_t n = 0; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); uint8_t k = 0; for (int8_t i = (int8_t)n - 1; i >= 0; i--) { o[k++] = t[i]; if (i && i % 3 == 0) o[k++] = ','; } o[k] = 0; }
static void box(int16_t x0, int16_t y0, int16_t w, int16_t h) {   // a black card with a white edge, for words over the table
  for (int16_t y = y0; y < y0 + h; y++) for (int16_t x = x0; x < x0 + w; x++) { if (y == y0 || y == y0 + h - 1 || x == x0 || x == x0 + w - 1) dot(x, y); else undot(x, y); } }
// ================================================================ the rule (modosu_core.h, word for word: the same file as the C3's)
// modosu_core.h  MODOSU's rule: a 16-ball break on an ideal table, in whole numbers, that runs back to the rack exactly.
// The same file is pasted word for word into the ESP32-C3 sketch and the Uno sketch, and included by the desk twin.
// Only int32 state and int32 products: the 8-bit AVR and the 32-bit RISC-V do the same arithmetic on the same bits.
//
// Each ball is a reading: a value (x, y) and a rate slot (vx, vy) = how far it went last latch.
// One latch:     rate += push(values);   value += rate
// The push depends only on the values (where every ball is now), never on the rates. That is what makes the latch its own undoing:
// Run back:      value -= rate;   rate = -rate        (step to the latch before, facing the other way)
// then the same forward latch walks the past, newest first, and lands on every earlier state bit for bit.
//
// The push between two balls closer than a diameter: f = (((D2 - r2) >> 12) * dx) >> 20, rounded to nearest, given to one ball and taken from the other.
// The same whole number both ways, so the books of momentum close exactly every latch (walls aside).
// The cushion: a ball past the cushion line is pushed back by (depth * 9 + 64) >> 7.
// No friction and no pockets: both throw information away, and a rule that throws information away cannot be run back.
#ifndef MODOSU_CORE_H
#define MODOSU_CORE_H
#include <stdint.h>
#include <string.h>
// ---- the shapes (an IDE wants types first: the sketch assemblers lift this block to the top; the guard skips the second copy)
#ifndef MODOSU_TYPES
#define MODOSU_TYPES
#define MB 16                      // balls: the cue and a rack of fifteen
#define MU 2048                    // units in one Uno dot
#define MW (120L * MU)             // table, inside the cushions: 120 x 56 Uno dots
#define MH (56L * MU)
#define MR (3L * MU)               // ball radius: 3 dots
#define MD (2 * MR)
#define MD2 ((int32_t)MD * MD)     // 150,994,944: under 2^31
#define G_SHIFT 12
#define PUSH_SHIFT 20
typedef struct { int32_t x[MB], y[MB], vx[MB], vy[MB]; } Table;
typedef struct { float x[MB], y[MB], vx[MB], vy[MB]; } FTable;
#endif


// the rack: the apex ball on the foot spot, rows touching (each row back 7/8 of a diameter, a little over sqrt(3)/2: no ball starts pushed)
static void table_rack(Table *t) {
  int k = 1; int32_t fx = MW * 3 / 4 - 2 * MD, fy = MH / 2;
  for (int row = 0; row < 5; row++) for (int j = 0; j <= row; j++) {
    t->x[k] = fx + row * (MD * 7 / 8) + row * 64; t->y[k] = fy - row * (MR + 32) + j * (MD + 64); t->vx[k] = 0; t->vy[k] = 0; k++; }
  t->x[0] = MW / 5; t->y[0] = MH / 2; t->vx[0] = 0; t->vy[0] = 0; }

// the shot: the cue ball's rate slot, a whole-number pair
static void table_shoot(Table *t, int32_t vx, int32_t vy) { t->vx[0] = vx; t->vy[0] = vy; }

static uint32_t m_contacts;        // pairs touching at this latch (a count, for the glass)
static uint32_t m_hits;            // touches begun: a pair that was apart last latch and touches now (approximate count, display only)
static uint8_t m_was[(MB * (MB - 1) / 2 + 7) / 8];
static int32_t m_wx, m_wy;         // this latch's cushion pushes, summed: the only thing allowed to change the momentum
// Planted faults (bench builds only), each beside the check that must catch it:
//   MODOSU_PLANT_BOOKS  one push is given a unit more than it is taken: the momentum books must open
//   MODOSU_PLANT_RATE   a little drag that reads the rate: the push no longer depends on values alone, and the run back must miss

// one latch forward
static void table_step(Table *t) {
  int32_t ax[MB], ay[MB];
  for (int i = 0; i < MB; i++) { ax[i] = 0; ay[i] = 0; }
  uint32_t contacts = 0; int p = 0;
  for (int i = 0; i < MB; i++) for (int j = i + 1; j < MB; j++, p++) {
    int32_t dx = t->x[i] - t->x[j], dy = t->y[i] - t->y[j];
    uint8_t touch = 0;
    if (dx < MD && dx > -MD && dy < MD && dy > -MD) {
      int32_t r2 = (int32_t)dx * dx + (int32_t)dy * dy;
      if (r2 < MD2) {
        int32_t g = (MD2 - r2) >> G_SHIFT;                     // how deep, as a difference of squares: no root
        int32_t fx = (g * dx + (1L << (PUSH_SHIFT - 1))) >> PUSH_SHIFT, fy = (g * dy + (1L << (PUSH_SHIFT - 1))) >> PUSH_SHIFT;
        ax[i] += fx; ay[i] += fy; ax[j] -= fx; ay[j] -= fy; touch = 1; contacts++;
#ifdef MODOSU_PLANT_BOOKS
        if (i == 0) ax[i] += 1;
#endif
      } }
    uint8_t bit = (uint8_t)(1 << (p & 7)), was = m_was[p >> 3] & bit;
    if (touch && !was) m_hits++;
    if (touch) m_was[p >> 3] |= bit; else m_was[p >> 3] &= (uint8_t)~bit; }
  int32_t wx = 0, wy = 0;
  for (int i = 0; i < MB; i++) {
    int32_t x = t->x[i], y = t->y[i], bx = 0, by = 0;
    if (x < MR) bx += ((MR - x) * 9 + 64) >> 7;
    if (x > MW - MR) bx -= ((x - (MW - MR)) * 9 + 64) >> 7;
    if (y < MR) by += ((MR - y) * 9 + 64) >> 7;
    if (y > MH - MR) by -= ((y - (MH - MR)) * 9 + 64) >> 7;
    ax[i] += bx; ay[i] += by; wx += bx; wy += by;
#ifdef MODOSU_PLANT_RATE
    ax[i] -= t->vx[i] >> 9; ay[i] -= t->vy[i] >> 9;
#endif
  }
  m_wx = wx; m_wy = wy;
  for (int i = 0; i < MB; i++) { t->vx[i] += ax[i]; t->vy[i] += ay[i]; t->x[i] += t->vx[i]; t->y[i] += t->vy[i]; }
  m_contacts = contacts; }

// face the other way: step to the latch before, rate turned round. Then table_step walks the past.
static void table_turn(Table *t) { for (int i = 0; i < MB; i++) { t->x[i] -= t->vx[i]; t->y[i] -= t->vy[i]; t->vx[i] = -t->vx[i]; t->vy[i] = -t->vy[i]; } }

// the books
static void table_momentum(const Table *t, int32_t *px, int32_t *py) { int32_t a = 0, b = 0; for (int i = 0; i < MB; i++) { a += t->vx[i]; b += t->vy[i]; } *px = a; *py = b; }
static uint32_t table_print(const Table *t) {           // FNV-1a over every value and rate, low byte first: the same bytes on any chip
  uint32_t h = 0x811c9dc5u; const int32_t *s[4] = {t->x, t->y, t->vx, t->vy};
  for (int a = 0; a < 4; a++) for (int i = 0; i < MB; i++) { uint32_t v = (uint32_t)s[a][i]; for (int b = 0; b < 4; b++) { h = (h ^ (v & 255u)) * 0x01000193u; v >>= 8; } }
  return h; }
static int32_t table_off(const Table *a, const Table *b) {   // how far, in units, the farthest ball is from where it was (the larger of |dx|, |dy|)
  int32_t m = 0; for (int i = 0; i < MB; i++) { int32_t dx = a->x[i] - b->x[i], dy = a->y[i] - b->y[i]; if (dx < 0) dx = -dx; if (dy < 0) dy = -dy; if (dx > m) m = dx; if (dy > m) m = dy; } return m; }

// the float twin: the same law with the floor taken out (what a float program would write). Floats on both chips are 32-bit.
static void ftable_from(FTable *f, const Table *t) { for (int i = 0; i < MB; i++) { f->x[i] = t->x[i]; f->y[i] = t->y[i]; f->vx[i] = t->vx[i]; f->vy[i] = t->vy[i]; } }
static void ftable_step(FTable *t) {
  float ax[MB], ay[MB];
  for (int i = 0; i < MB; i++) { ax[i] = 0; ay[i] = 0; }
  for (int i = 0; i < MB; i++) for (int j = i + 1; j < MB; j++) {
    float dx = t->x[i] - t->x[j], dy = t->y[i] - t->y[j];
    if (dx < MD && dx > -MD && dy < MD && dy > -MD) { float r2 = dx * dx + dy * dy;
      if (r2 < (float)MD2) { float g = (float)MD2 - r2; float fx = g * dx * (1.0f / 4294967296.0f), fy = g * dy * (1.0f / 4294967296.0f); ax[i] += fx; ay[i] += fy; ax[j] -= fx; ay[j] -= fy; } } }
  for (int i = 0; i < MB; i++) { float x = t->x[i], y = t->y[i];
    if (x < MR) ax[i] += (MR - x) * (9.0f / 128.0f);
    if (x > MW - MR) ax[i] -= (x - (MW - MR)) * (9.0f / 128.0f);
    if (y < MR) ay[i] += (MR - y) * (9.0f / 128.0f);
    if (y > MH - MR) ay[i] -= (y - (MH - MR)) * (9.0f / 128.0f); }
  for (int i = 0; i < MB; i++) { t->vx[i] += ax[i]; t->vy[i] += ay[i]; t->x[i] += t->vx[i]; t->y[i] += t->vy[i]; } }
static void ftable_turn(FTable *t) { for (int i = 0; i < MB; i++) { t->x[i] -= t->vx[i]; t->y[i] -= t->vy[i]; t->vx[i] = -t->vx[i]; t->vy[i] = -t->vy[i]; } }
static uint32_t ftable_print(const FTable *t) {         // the float table's fingerprint: FNV-1a over the bits of every float
  uint32_t h = 0x811c9dc5u; const float *s[4] = {t->x, t->y, t->vx, t->vy};
  for (int a = 0; a < 4; a++) for (int i = 0; i < MB; i++) { uint32_t v; memcpy(&v, &s[a][i], 4); for (int b = 0; b < 4; b++) { h = (h ^ (v & 255u)) * 0x01000193u; v >>= 8; } }
  return h; }
static float ftable_off(const FTable *a, const Table *b) { float m = 0; for (int i = 0; i < MB; i++) { float dx = a->x[i] - b->x[i], dy = a->y[i] - b->y[i]; if (dx < 0) dx = -dx; if (dy < 0) dy = -dy; if (dx > m) m = dx; if (dy > m) m = dy; } return m; }
#endif

// ================================================================ the show
#define LPF 8                                                  // latches a frame
enum { ST_AIM, ST_OUT, ST_HELD, ST_BACK, ST_HOME };
static union { Table T; FTable F; } U;                         // one table at a time: the whole-number scene, then the float scene
static int32_t RKX[MB], RKY[MB];                               // the rack, kept to measure the float table's homecoming
static uint8_t st, mode, show = 1, use_float; static uint16_t st_frames, idle; static uint32_t n_latch, print0, print_held, frame_n;
static uint8_t home_n, exact_home, books_bad_seen; static uint32_t books_bad;
static int32_t aim_x = 4096, aim_y = 0, power = 768;
#define SHOW_N 3000
static void rack(void) { table_rack(&U.T); for (uint8_t i = 0; i < MB; i++) { RKX[i] = U.T.x[i]; RKY[i] = U.T.y[i]; } st = ST_AIM; st_frames = 0; n_latch = 0; m_hits = 0; memset(m_was, 0, sizeof m_was); }
static void shoot(int32_t vx, int32_t vy) {
  table_shoot(&U.T, vx, vy); print0 = table_print(&U.T); books_bad = 0;
  if (use_float) { for (uint8_t k = 0; k < 4 * MB; k++) { int32_t v; memcpy(&v, (uint8_t *)&U + 4 * k, 4); float f = (float)v; memcpy((uint8_t *)&U + 4 * k, &f, 4); } print0 = ftable_print(&U.F); }   // the same rack and shot, as floats, in place
  st = ST_OUT; st_frames = 0; n_latch = 0; m_hits = 0; memset(m_was, 0, sizeof m_was); }
static void latch(int8_t dir) {
  if (use_float) ftable_step(&U.F);
  else { int32_t p0x, p0y, p1x, p1y; table_momentum(&U.T, &p0x, &p0y); table_step(&U.T); table_momentum(&U.T, &p1x, &p1y); if (p1x - p0x != m_wx || p1y - p0y != m_wy) books_bad++; }
  if (dir > 0) n_latch++; else n_latch--; }
static void turn_round(void) { if (use_float) ftable_turn(&U.F); else table_turn(&U.T); }
static uint32_t now_print(void) { return use_float ? ftable_print(&U.F) : table_print(&U.T); }
static void read_home(void) {
  exact_home = now_print() == print0; home_n = 0;
  for (uint8_t i = 0; i < MB; i++) { int32_t dx, dy;
    if (use_float) { float fx = U.F.x[i] - (float)RKX[i], fy = U.F.y[i] - (float)RKY[i]; if (fx < 0) fx = -fx; if (fy < 0) fy = -fy; dx = fx > 1e8f ? 100000000L : (int32_t)fx; dy = fy > 1e8f ? 100000000L : (int32_t)fy; }
    else { dx = U.T.x[i] - RKX[i]; dy = U.T.y[i] - RKY[i]; if (dx < 0) dx = -dx; if (dy < 0) dy = -dy; }
    if (dx < MU && dy < MU) home_n++; }
  if (exact_home) home_n = MB; }
static void step_show(void) {
  st_frames++;
  if (st == ST_AIM) { if (show && st_frames >= 45) shoot(768, 16); return; }
  if (st == ST_OUT) { for (uint8_t k = 0; k < LPF; k++) { if (show && n_latch >= SHOW_N) break; latch(+1); } if (show && n_latch >= SHOW_N) { st = ST_HELD; st_frames = 0; print_held = now_print(); } return; }
  if (st == ST_HELD) { if (st_frames >= 60) { turn_round(); st = ST_BACK; st_frames = 0; } return; }
  if (st == ST_BACK) { for (uint8_t k = 0; k < LPF && n_latch > 0; k++) latch(-1); if (n_latch == 0) { turn_round(); read_home(); st = ST_HOME; st_frames = 0; } return; }
  if (st == ST_HOME) { if (show && st_frames >= 120) { use_float = !use_float; rack(); } } }

// ---------------------------------------------------------------- hands
#ifdef __AVR__
static int8_t stick(uint8_t pin) { int16_t v = (int16_t)analogRead(pin) - 511; if (v > -110 && v < 110) return 0; return (int8_t)(v > 0 ? (v - 110) / 100 + 1 : -((-v - 110) / 100 + 1)); }
static uint8_t was_down = 1;
static void hands(void) {
  int8_t sx = stick(A0), sy = stick(A1); uint8_t down = !digitalRead(2), click = down && !was_down; was_down = down;
#ifdef FLIP_X
  sx = (int8_t)-sx;
#endif
#ifdef FLIP_Y
  sy = (int8_t)-sy;
#endif
  if (sx || sy || down) { idle = 0; if (show) { show = 0; use_float = 0; rack(); return; } } else if (++idle > 400 && !show) { show = 1; use_float = 0; rack(); }
  if (show) return;
  if (st == ST_AIM) { int8_t n = sx < 0 ? (int8_t)-sx : sx; for (int8_t k = 0; k < n; k++) { if (sx > 0) { aim_x -= aim_y >> 6; aim_y += aim_x >> 6; } else { aim_y -= aim_x >> 6; aim_x += aim_y >> 6; } }
    power -= sy * 12; if (power < 192) power = 192; if (power > 1536) power = 1536;
    if (click) shoot(aim_x * power / 4096, aim_y * power / 4096); }
  else if (st == ST_OUT && click) { turn_round(); st = ST_BACK; st_frames = 0; }
  else if (st == ST_HOME && click) rack(); }
#else
static void hands(void) { }
#endif

// ---------------------------------------------------------------- the picture
#define BX0 4
#define BY0 4
static void ball(int16_t cx, int16_t cy, uint8_t num) {
  static const int8_t HALF[5] = {1, 2, 2, 2, 1};             // half-widths of the drawn disc, rows -2..2 (a dot inside the 3-dot ball, so racked balls show a gap)
  for (int8_t r = 0; r < 5; r++) { int8_t dy = (int8_t)(r - 2), h = (int8_t)HALF[r];
    for (int8_t dx = (int8_t)-h; dx <= h; dx++) { uint8_t rim = (r == 0 || r == 4 || dx == -h || dx == h);
      uint8_t on = num == 0 ? rim : num > 8 ? (rim || dy == 0) : 1;
      if (num == 8 && dx == 0 && dy == 0) on = 0;
      if (on) dot(cx + dx, cy + dy); else undot(cx + dx, cy + dy); } } }
static const uint8_t NUM_U[16] = {0, 1, 9, 2, 10, 8, 3, 11, 4, 12, 5, 13, 6, 14, 7, 15};
static void draw(void) {
  memset(G, 0, sizeof G);
  for (int16_t x = 3; x <= 124; x++) { dot(x, 3); dot(x, 60); } for (int16_t y = 3; y <= 60; y++) { dot(3, y); dot(124, y); }
  for (uint8_t k = 0; k < 6; k++) { dot(19 + k * 18, 1); dot(19 + k * 18, 62); }
  if (st == ST_BACK || st == ST_HOME) for (uint8_t i = 0; i < MB; i++) { int16_t cx = (int16_t)(BX0 + (RKX[i] >> 11)), cy = (int16_t)(BY0 + (RKY[i] >> 11)); dot(cx - 4, cy); dot(cx + 4, cy); dot(cx, cy - 4); dot(cx, cy + 4); }
  for (int8_t i = MB - 1; i >= 0; i--) { int32_t x, y;
    if (use_float) { float fx = U.F.x[i], fy = U.F.y[i]; if (fx < -40000.0f) fx = -40000.0f; if (fx > 300000.0f) fx = 300000.0f; if (fy < -40000.0f) fy = -40000.0f; if (fy > 160000.0f) fy = 160000.0f; x = (int32_t)fx; y = (int32_t)fy; }
    else { x = U.T.x[i]; y = U.T.y[i]; }
    ball((int16_t)(BX0 + (x >> 11)), (int16_t)(BY0 + (y >> 11)), NUM_U[i]); }
  if (st == ST_AIM) { int32_t ax = show ? 4096 : aim_x, ay = show ? 85 : aim_y; int16_t cx = (int16_t)(BX0 + (U.T.x[0] >> 11)), cy = (int16_t)(BY0 + (U.T.y[0] >> 11));
    for (int16_t k = 3; k < 16; k += 2) dot(cx + (int16_t)(ax * k * 2 / 4096), cy + (int16_t)(ay * k * 2 / 4096)); }
  char a[16], b[16];
  if (st == ST_AIM && show) { box(4, 4, 74, 29); words(7, 7, use_float ? "FLOAT" : "WHOLE", 1); words(7, 15, use_float ? "32-BIT" : "NUMBERS", 1); words(7, 23, "3,000 OUT", 1); }
  if (st == ST_HELD) { box(4, 4, 74, 29); commas(b, n_latch); strcpy(a, "LATCH "); strcat(a, b); words(7, 7, a, 1); words(7, 15, use_float ? "FLOAT PRINT" : "PRINT", 1); hex8(a, print_held); words(7, 23, a, 1); }
  if (st == ST_HOME && st_frames > 6) { box(4, 2, 62, 29);
    if (use_float) { words(7, 5, "FLOAT", 1); commas(b, home_n); strcpy(a, b); strcat(a, "/16 HOME"); words(7, 13, a, 1); hex8(a, now_print()); words(7, 21, a, 1); }
    else { words(7, 5, exact_home ? "BACK," : "MISSED", 1); words(7, 13, exact_home ? "EXACTLY" : "", 1); hex8(a, now_print()); words(7, 21, a, 1); } }
  if (!show && st == ST_AIM) { commas(b, (uint32_t)power); strcpy(a, "POWER "); strcat(a, b); words(6, 52, a, 1); }
  if (books_bad && !use_float) { words(70, 52, "BOOKS!", 1); } }

void setup(void) {
#ifdef __AVR__
  pinMode(2, INPUT_PULLUP);
#endif
  glass_begin(); rack(); }
void loop(void) {
#ifdef __AVR__
#ifndef NO_PACE
  static uint32_t last; while ((uint32_t)(millis() - last) < 33) { } last = millis();
#endif
#endif
  hands(); step_show(); draw(); glass_show(); frame_n++;
#ifndef __AVR__
  if (st == ST_HELD && st_frames == 1) fprintf(stderr, "HELD frame %lu %s latch %lu print %08lx\n", (unsigned long)frame_n, use_float ? "float" : "whole", (unsigned long)n_latch, (unsigned long)print_held);
  if (st == ST_HOME && st_frames == 1) fprintf(stderr, "HOME frame %lu %s exact %d home %d/16 print %08lx books_bad %lu\n", (unsigned long)frame_n, use_float ? "float" : "whole", exact_home, home_n, (unsigned long)now_print(), (unsigned long)books_bad);
#endif
}
