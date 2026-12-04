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
