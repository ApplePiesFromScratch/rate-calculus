// KAKERU (掛ける, to multiply): what multiplying does, drawn in 3D. ESP32-C3 SuperMini + 2.0" ST7789 (320 x 240), whole numbers only.
// Six scenes, each with what is often taught (amber) beside what the picture shows (green), and a live check (the lamps).
//   1 A BOX GROWS         width x depth x height: the growth is slabs + rods + corner, exactly. The mix rule gives the slabs.
//   2 TIMES MINUS ONE     a half turn. Twice is a whole turn, so (-1) x (-1) = 1.
//   3 TIMES I             a quarter turn. Twice is a half turn: that is all i x i = -1 says.
//   4 ARROW x ARROW       (a,b)(c,d) = (ac-bd, ad+bc): lengths multiply, turns add. Four whole multiplies, no angle.
//   5 A TURN IN 3D        four whole numbers, composed exactly, beside the usual rounded sin/cos way, which creeps.
//   6 ORDER MATTERS       tilt-then-spin is not spin-then-tilt; the four numbers say so exactly.
// Hands: A next scene, B the other caption, C hold, press: start this scene again.
// Wiring: SCK 4, MOSI 6, RST 10, DC 5, CS 7, BL 3V3. Stick press 2. Buttons A 3, B 20, C 21 (to ground).
// Arduino IDE: "ESP32C3 Dev Module", USB CDC On Boot: Enabled. Serial Monitor 115200: the checks and real frame times.
// Planted faults (uncomment one, see a lamp go red): PLANT_CORNER (scene 1), PLANT_SIGN (scenes 3, 4), PLANT_QUAT (scenes 5, 6).
//#define PLANT_CORNER
//#define PLANT_SIGN
//#define PLANT_QUAT
// ---- fixes (uncomment):
//#define RGB_ORDER
//#define NO_INVERT
//#define ROT180
//#define SAFE_SPI
// Bench builds only (set by the tools): DESK, MOUTH_FIFO, NULL_WIRE, FRAMES=n.
#define NO_FB
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

#ifndef DESK
#include <Arduino.h>
#include "esp_cpu.h"
#include "esp_heap_caps.h"
#ifdef MOUTH_FIFO
#include <SPI.h>
#else
#include "driver/spi_master.h"
#include "driver/gpio.h"
#endif
#include <esp_task_wdt.h>
#endif
#pragma GCC optimize("O2")
#ifndef FRAMES
#define FRAMES 0
#endif
#if !defined(DESK) && !defined(MOUTH_FIFO) && FRAMES == 0
#define ON_BOARD 1
#endif
#define PIN_SCK 4
#define PIN_MOSI 6
#define PIN_RST 10
#define PIN_DC 5
#define PIN_CS 7
#define PIN_JSW 2
#define PIN_A 3
#define PIN_B 20
#define PIN_C 21
#ifdef SAFE_SPI
#define WIRE_HZ 20000000
#else
#define WIRE_HZ 40000000
#endif
#define SW 320
#define SH 240
#define TH 16
#define NTY (SH / TH)
#define STRIP (SW * TH)
// ---------------------------------------------------------------- the shapes of things (first, for the IDE's prototypes)
typedef struct { int16_t x, y; uint16_t c; char s[60]; } Txt;
typedef struct { uint8_t kind; uint16_t c; int32_t x[3], y[3], r; int16_t ya, yb; } Prim;   // a triangle, a thick line or a dot, in 1/16 px
// core.h's shapes (lifted here by assemble.py)
typedef struct { int64_t v, r; } Rd;                  // a reading: (value, rate)
typedef struct { int64_t old_vol, new_vol, slabs, rods, corner, rates_product, mix_rate; } Grow;
typedef struct { int64_t a, b; } Cx;
typedef struct { int64_t c, s, d; } Unit;
typedef struct { int64_t a, b, c, d; } Q4;
typedef struct { int64_t m[3][3], n; } Mat;           // the turn as nine whole numbers over n
typedef struct { int32_t m[3][3]; } Tab;
#if defined(DESK)
#define STAGE(...) do {} while (0)
#elif FRAMES > 0
#define STAGE(...) Serial0.printf(__VA_ARGS__)
#else
#define STAGE(...) Serial.printf(__VA_ARGS__)
#endif

// ---------------------------------------------------------------- the mouths (DESK stream, FIFO for the emulator, a DMA queue for the board)
#ifdef DESK
static void m_cmd(uint8_t c, const uint8_t *p, int n) { desk_cmd(c, p, n); }
static void m_data(const void *p, int nb) { desk_data((const uint8_t *)p, nb); }
static void m_fence(int s) { (void)s; }
static void m_wait(int s) { (void)s; }
static void m_wait_all(void) {}
static void m_begin(void) {}
static void hold_ms(int ms) { (void)ms; }
static uint32_t cyc(void) { return 0; }
#elif defined(MOUTH_FIFO)
static void m_cmd(uint8_t c, const uint8_t *p, int n) {
#ifndef NULL_WIRE
  digitalWrite(PIN_DC, LOW); SPI.write(c); digitalWrite(PIN_DC, HIGH); if (n) SPI.writeBytes(p, n);
#else
  (void)c; (void)p; (void)n;
#endif
}
static void m_data(const void *p, int nb) {
#ifndef NULL_WIRE
  SPI.writeBytes((const uint8_t *)p, nb);
#else
  (void)p; (void)nb;
#endif
}
static void m_fence(int s) { (void)s; }
static void m_wait(int s) { (void)s; }
static void m_wait_all(void) {}
static void m_begin(void) {
#ifndef NULL_WIRE
  pinMode(PIN_DC, OUTPUT); pinMode(PIN_CS, OUTPUT); digitalWrite(PIN_CS, HIGH);
  SPI.begin(PIN_SCK, -1, PIN_MOSI, -1); SPI.beginTransaction(SPISettings(WIRE_HZ, MSBFIRST, SPI_MODE0)); digitalWrite(PIN_CS, LOW);
#endif
}
static void hold_ms(int ms) { delay(ms); }
static uint32_t cyc(void) { return esp_cpu_get_cycle_count(); }
#else
#define QN 64
static spi_device_handle_t dev;
static spi_transaction_t TQ[QN];
static uint8_t PRM[QN][8];
static uint32_t q_in, q_done, q_mark[2];
static void IRAM_ATTR dc_cb(spi_transaction_t *t) { gpio_set_level((gpio_num_t)PIN_DC, (int)(intptr_t)t->user); }
static void q_reap(void) { spi_transaction_t *r; spi_device_get_trans_result(dev, &r, portMAX_DELAY); q_done++; }
static spi_transaction_t *q_slot(int *k) { if (q_in - q_done >= QN) q_reap(); *k = (int)(q_in % QN); spi_transaction_t *t = &TQ[*k]; memset(t, 0, sizeof *t); return t; }
static void q_go(spi_transaction_t *t) { spi_device_queue_trans(dev, t, portMAX_DELAY); q_in++; }
static void m_cmd(uint8_t c, const uint8_t *p, int n) {
  int k; spi_transaction_t *t = q_slot(&k); t->length = 8; t->flags = SPI_TRANS_USE_TXDATA; t->tx_data[0] = c; t->user = (void *)0; q_go(t);
  if (n) { t = q_slot(&k); t->length = 8 * n; t->user = (void *)1;
    if (n <= 4) { t->flags = SPI_TRANS_USE_TXDATA; memcpy(t->tx_data, p, n); } else { memcpy(PRM[k], p, n); t->tx_buffer = PRM[k]; }
    q_go(t); }
}
static void m_data(const void *p, int nb) { int k; spi_transaction_t *t = q_slot(&k); t->length = 8 * nb; t->tx_buffer = p; t->user = (void *)1; q_go(t); }
static void m_fence(int s) { q_mark[s] = q_in; }
static void m_wait(int s) { while ((int32_t)(q_done - q_mark[s]) < 0) q_reap(); }
static void m_wait_all(void) { while (q_done != q_in) q_reap(); }
static void m_begin(void) {
  gpio_set_direction((gpio_num_t)PIN_DC, GPIO_MODE_OUTPUT);
  spi_bus_config_t bus; memset(&bus, 0, sizeof bus);
  bus.mosi_io_num = PIN_MOSI; bus.miso_io_num = -1; bus.sclk_io_num = PIN_SCK; bus.quadwp_io_num = -1; bus.quadhd_io_num = -1;
  bus.max_transfer_sz = STRIP * 2 + 64;
  spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
  spi_device_interface_config_t d; memset(&d, 0, sizeof d);
  d.clock_speed_hz = WIRE_HZ; d.mode = 0; d.spics_io_num = PIN_CS; d.queue_size = QN; d.pre_cb = dc_cb;
  spi_bus_add_device(SPI2_HOST, &d, &dev);
}
static void hold_ms(int ms) { m_wait_all(); delay(ms); }
static uint32_t cyc(void) { return esp_cpu_get_cycle_count(); }
#endif

// ---------------------------------------------------------------- the panel
static uint32_t f_bytes;
static int32_t wx0 = -1, wx1 = -1, wy0 = -1, wy1 = -1;
static void cmd(uint8_t c, const uint8_t *p, int n) { f_bytes += 1 + n; m_cmd(c, p, n); }
static void pix(const void *p, int nb) { f_bytes += nb; m_data(p, nb); }
static void window(int x0, int x1, int y0, int y1) {
  if (x0 != wx0 || x1 != wx1) { uint8_t a[4] = {(uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1}; cmd(0x2A, a, 4); wx0 = x0; wx1 = x1; }
  if (y0 != wy0 || y1 != wy1) { uint8_t b[4] = {(uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1}; cmd(0x2B, b, 4); wy0 = y0; wy1 = y1; }
  cmd(0x2C, 0, 0); }
static void panel_begin(void) {
#ifdef ON_BOARD
  pinMode(PIN_RST, OUTPUT); digitalWrite(PIN_RST, HIGH); delay(5); digitalWrite(PIN_RST, LOW); delay(20); digitalWrite(PIN_RST, HIGH); delay(150);
#endif
  m_begin();
  cmd(0x01, 0, 0); hold_ms(150);
  cmd(0x11, 0, 0); hold_ms(120);
  { uint8_t v = 0x55; cmd(0x3A, &v, 1); }
  { uint8_t m = 0x60;
#ifdef ROT180
    m = 0xA0;
#endif
#ifndef RGB_ORDER
    m |= 0x08;
#endif
    cmd(0x36, &m, 1); }
#ifdef NO_INVERT
  cmd(0x20, 0, 0);
#else
  cmd(0x21, 0, 0);
#endif
  cmd(0x13, 0, 0); cmd(0x29, 0, 0);
  wx0 = wx1 = wy0 = wy1 = -1; }
static uint16_t glass(int32_t r, int32_t g, int32_t b) {    // 8-bit channels to 565, in wire order
  r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
  uint16_t v = (uint16_t)(((r * 249 + 1014) >> 11) << 11 | ((g * 253 + 505) >> 10) << 5 | ((b * 249 + 1014) >> 11));
  return (uint16_t)((v >> 8) | (v << 8)); }

// ---------------------------------------------------------------- whole-number tools, colours, letters
#ifdef DESK
#define HEAP_DMA(n) malloc(n)
#define FAST
#else
#define HEAP_DMA(n) heap_caps_malloc((n), MALLOC_CAP_DMA)
#define FAST IRAM_ATTR
#endif
static void commas(char *o, int64_t sv) { char t[32]; int n = 0, neg = sv < 0; uint64_t v = neg ? (uint64_t)(-sv) : (uint64_t)sv;
  do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); int k = 0; if (neg) o[k++] = '-';
  for (int i = n - 1; i >= 0; i--) { o[k++] = t[i]; if (i && i % 3 == 0) o[k++] = ','; } o[k] = 0; }
static const char *C1(int64_t v) { static char b[8][32]; static int i; i = (i + 1) & 7; commas(b[i], v); return b[i]; }
static uint16_t C_GROUND, C_DEEP, C_GRID, C_AXIS, C_TOLD, C_HERE, C_BAD, C_OK, C_LIME, C_DIM, C_WHITE, C_INK, C_SOFT;
static uint16_t C_CORE[3], C_SLAB[3], C_ROD[3], C_CORN[3], C_Z, C_W, C_ZW, C_ONE, C_TRAIL;
static uint16_t FACE_C[6][16];                                 // six face colours, sixteen shades each
static void tri_col(uint16_t *o, int r, int g, int b) { o[0] = glass(r, g, b); o[1] = glass(r * 3 / 4, g * 3 / 4, b * 3 / 4); o[2] = glass(r / 2, g / 2, b / 2); }
static void grow_colours(void) {
  C_GROUND = glass(12, 18, 30); C_DEEP = glass(22, 34, 54); C_GRID = glass(36, 52, 78); C_AXIS = glass(80, 104, 140);
  C_TOLD = glass(240, 170, 70); C_HERE = glass(110, 220, 160); C_BAD = glass(255, 96, 80); C_OK = glass(95, 211, 166);
  C_LIME = glass(230, 245, 200); C_DIM = glass(50, 64, 84); C_WHITE = glass(255, 255, 255); C_INK = glass(214, 224, 236); C_SOFT = glass(140, 156, 176);
  tri_col(C_CORE, 120, 136, 160); tri_col(C_SLAB, 90, 150, 245); tri_col(C_ROD, 245, 160, 60); tri_col(C_CORN, 255, 90, 120);
  C_Z = glass(110, 200, 255); C_W = glass(250, 200, 90); C_ZW = glass(130, 240, 160); C_ONE = glass(200, 200, 210); C_TRAIL = glass(90, 130, 180);
  static const int F[6][3] = {{235, 70, 70}, {245, 150, 50}, {240, 240, 240}, {245, 215, 60}, {70, 120, 240}, {60, 190, 110}};
  for (int f = 0; f < 6; f++) for (int k = 0; k < 16; k++) { int m = 70 + k * 185 / 15; FACE_C[f][k] = glass(F[f][0] * m / 255, F[f][1] * m / 255, F[f][2] * m / 255); } }
static const char FACE_CH[] = "0123456789ABCDEFGHIKLMNOPRSTUVWXY:-!.,/%=+()'?JQZ><*";
static const uint8_t FACE[52][7] = {
  {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31}, {31,2,4,2,1,17,14}, {2,6,10,18,31,2,2},
  {31,16,30,1,1,17,14}, {6,8,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14}, {14,17,17,15,1,2,12},
  {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31},
  {31,16,16,30,16,16,16}, {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14}, {17,18,20,24,20,18,17},
  {16,16,16,16,16,16,31}, {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
  {30,17,17,30,20,18,17}, {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14}, {17,17,17,17,10,10,4},
  {17,17,17,21,21,27,17}, {17,17,10,4,10,17,17}, {17,17,10,4,4,4,4}, {0,12,12,0,12,12,0}, {0,0,0,31,0,0,0}, {4,4,4,4,4,0,4},
  {0,0,0,0,0,12,12}, {0,0,0,0,12,4,8}, {1,1,2,4,8,16,16}, {24,25,2,4,8,19,3}, {0,0,31,0,31,0,0}, {0,4,4,31,4,4,0}, {2,4,8,8,8,4,2},
  {8,4,2,2,2,4,8}, {4,4,8,0,0,0,0}, {14,17,1,2,4,0,4}, {7,2,2,2,2,18,12}, {14,17,17,17,21,18,13}, {31,1,2,4,8,16,31}, {8,4,2,1,2,4,8}, {2,4,8,16,8,4,2}, {0,4,21,14,21,4,0}};
static uint8_t GLYPH[128];
static const char EXTRA_CH[] = "^;_[]|";
static const uint8_t EXTRA[6][7] = {{4, 10, 17, 0, 0, 0, 0}, {0, 12, 12, 0, 12, 4, 8}, {0, 0, 0, 0, 0, 0, 31}, {14, 8, 8, 8, 8, 8, 14}, {14, 2, 2, 2, 2, 2, 14}, {4, 4, 4, 4, 4, 4, 4}};
static const uint8_t *GROW[128];
static void grow_face(void) { for (int i = 0; FACE_CH[i]; i++) GROW[(uint8_t)FACE_CH[i]] = FACE[i]; for (int i = 0; EXTRA_CH[i]; i++) GROW[(uint8_t)EXTRA_CH[i]] = EXTRA[i]; for (int c = 'a'; c <= 'z'; c++) GROW[c] = GROW[c - 32]; }
static uint16_t *OB; static int band_y0;
static void rect(int x0, int y0, int w, int h, uint16_t c) {
  int ya = y0 > band_y0 ? y0 : band_y0, yb = y0 + h < band_y0 + TH ? y0 + h : band_y0 + TH; int xa = x0 < 0 ? 0 : x0, xb = x0 + w > SW ? SW : x0 + w;
  for (int y = ya; y < yb; y++) { uint16_t *o = OB + (y - band_y0) * SW; for (int x = xa; x < xb; x++) o[x] = c; } }
#define NTXT 26
static Txt TXS[NTXT]; static int ntx;
static int say(int x, int y, uint16_t c, const char *fmt, ...) { if (ntx >= NTXT) return x; Txt *t = &TXS[ntx++]; t->x = (int16_t)x; t->y = (int16_t)y; t->c = c;
  va_list ap; va_start(ap, fmt); vsnprintf(t->s, sizeof t->s, fmt, ap); va_end(ap);
#ifdef DESK
  if (t->x + 6 * (int)strlen(t->s) - 1 > SW - 2) fprintf(stderr, "WIDE %d: %s\n", (int)strlen(t->s), t->s);
#endif
  return x + 6 * (int)strlen(t->s); }
static void draw_text(const Txt *t) { if (t->y > band_y0 + TH || t->y + 7 <= band_y0) return;
  for (int i = 0, x = t->x; t->s[i]; i++, x += 6) { const uint8_t *g = GROW[(uint8_t)t->s[i] & 127]; if (!g) continue;
    for (int r = 0; r < 7; r++) { int y = t->y + r; if (y < band_y0 || y >= band_y0 + TH) continue; uint16_t *o = OB + (y - band_y0) * SW;
      for (int b = 0; b < 5; b++) if ((g[r] >> (4 - b)) & 1) { int xx = x + b; if (xx >= 0 && xx < SW) o[xx] = t->c; } } } }

// ================================================================ the arithmetic (core.h, word for word)
// core.h  KAKERU's arithmetic (掛ける, to multiply). Desk and chip run this same text. Whole numbers only, except the two
// "usual way" twins that stand beside the rule for comparison (a 1/4096 rounded turning table, and float32).
// Nothing here reads a clock. A count of latches says where a scene is; it is a counter, not something the rule depends on.

// ---- the mouth: the one place a fraction becomes a whole number (nearest, an exact half to the even neighbour)
static int32_t land(int64_t n, int64_t d) {          // d > 0
  int64_t q = n / d, r = n % d; if (r < 0) { r += d; q--; }
  int64_t t = 2 * r; if (t > d || (t == d && (q & 1))) q++;
  return (int32_t)q;
}

// ---- 1. a product of readings: the book's mix rule, and a box whose three edges grow
static Rd mix(Rd a, Rd b) { Rd o; o.v = a.v * b.v; o.r = a.r * b.v + a.v * b.r; return o; }   // Unit 3: the two strips
static Grow box_latch(Rd x, Rd y, Rd z) {             // what one latch adds to x*y*z, split into its pieces
  Grow g;
  g.old_vol = x.v * y.v * z.v;
  g.new_vol = (x.v + x.r) * (y.v + y.r) * (z.v + z.r);
  g.slabs = x.r * y.v * z.v + x.v * y.r * z.v + x.v * y.v * z.r;            // one rate, two sizes: three flat slabs
  g.rods = x.r * y.r * z.v + x.r * y.v * z.r + x.v * y.r * z.r;             // two rates, one size: three thin rods
  g.corner = x.r * y.r * z.r;                                               // three rates: one small cube
  g.rates_product = g.corner;                                               // "the rate of a product is the product of the rates"
  g.mix_rate = mix(mix(x, y), z).r;                                         // the mix rule, applied twice
  return g;
}
static int box_sums(const Grow *g) {                  // 1 if the pieces add up to the growth exactly
#ifdef PLANT_CORNER
  return g->old_vol + g->slabs + g->rods == g->new_vol;                     // planted fault: the corner "is too small to count"
#else
  return g->old_vol + g->slabs + g->rods + g->corner == g->new_vol;
#endif
}

// ---- 2. complex numbers as pairs of whole numbers: (a, b) means a + b·i
static Cx cmul(Cx z, Cx w) {
  Cx o;
#ifdef PLANT_SIGN
  o.a = z.a * w.a + z.b * w.b;                        // planted fault: the classic sign slip (i·i taken as +1)
#else
  o.a = z.a * w.a - z.b * w.b;                        // i·i = -1: the b·b part lands on the a side, turned round
#endif
  o.b = z.a * w.b + z.b * w.a;
  return o;
}
static int64_t norm2(Cx z) { return z.a * z.a + z.b * z.b; }                 // length squared, a whole number
static int lengths_multiply(Cx z, Cx w) { return norm2(cmul(z, w)) == norm2(z) * norm2(w); }   // |zw|² = |z|²|w|², exactly

// a turn with no angle: the heading (P:Q). Its arrow end is (Q²-P², 2PQ) over P²+Q², exactly on the circle, for any whole P, Q.
static Unit heading_unit(int64_t P, int64_t Q) { Unit u; u.c = Q * Q - P * P; u.s = 2 * P * Q; u.d = P * P + Q * Q; return u; }
static int on_circle(Unit u) { return u.c * u.c + u.s * u.s == u.d * u.d; }
static Cx turn_by(Cx z, Unit u, int32_t *x, int32_t *y, int32_t scale) {   // z turned by u; the arrow end, landed for the glass
  Cx t; t.a = z.a * u.c - z.b * u.s; t.b = z.a * u.s + z.b * u.c;
  *x = land(t.a * scale, u.d); *y = land(t.b * scale, u.d);
  return t;
}
// The path a scene's heading walks: P climbs from 0 to N with Q at N (a quarter turn), then Q falls to 0 (a half turn),
// then to -N (three quarters), then P falls back to 0 (a whole turn). One whole number moves one step a latch.
static void heading_walk(int k, int N, int64_t *P, int64_t *Q) {   // k = 0 .. 4N
  if (k <= N) { *P = k; *Q = N; }
  else if (k <= 2 * N) { *P = N; *Q = 2 * N - k; }
  else if (k <= 3 * N) { *P = N; *Q = 2 * N - k; }
  else { *P = 4 * N - k; *Q = -N; }
}

// ---- 3. a turn in 3D: four whole numbers (a, b, c, d). The plane's (P:Q) is this with two of the four at zero.
static Q4 qmul(Q4 p, Q4 q) {                          // Hamilton's rule (1843): turn q first, then p
  Q4 o;
  o.a = p.a * q.a - p.b * q.b - p.c * q.c - p.d * q.d;
  o.b = p.a * q.b + p.b * q.a + p.c * q.d - p.d * q.c;
  o.c = p.a * q.c - p.b * q.d + p.c * q.a + p.d * q.b;
  o.d = p.a * q.d + p.b * q.c - p.c * q.b + p.d * q.a;
  return o;
}
static int64_t q_n(Q4 q) { return q.a * q.a + q.b * q.b + q.c * q.c + q.d * q.d; }
static Mat q_matrix(Q4 q) {
  Mat M; int64_t a = q.a, b = q.b, c = q.c, d = q.d;
  M.n = q_n(q);
  M.m[0][0] = a * a + b * b - c * c - d * d; M.m[0][1] = 2 * (b * c - a * d);         M.m[0][2] = 2 * (b * d + a * c);
  M.m[1][0] = 2 * (b * c + a * d);         M.m[1][1] = a * a - b * b + c * c - d * d; M.m[1][2] = 2 * (c * d - a * b);
#ifdef PLANT_QUAT
  M.m[2][0] = 2 * (b * d + a * c);                    // planted fault: one sign wrong in one entry
#else
  M.m[2][0] = 2 * (b * d - a * c);
#endif
  M.m[2][1] = 2 * (c * d + a * b); M.m[2][2] = a * a - b * b - c * c + d * d;
  return M;
}
static int rigid(const Mat *M) {                      // M·Mᵀ = n²·I, every entry checked: lengths and square corners kept, exactly
  for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
    int64_t s = M->m[i][0] * M->m[j][0] + M->m[i][1] * M->m[j][1] + M->m[i][2] * M->m[j][2];
    if (s != (i == j ? M->n * M->n : 0)) return 0; }
  return 1;
}
static void q_apply(const Mat *M, const int32_t v[3], int32_t out[3], int32_t scale) {   // landed once, for the glass
  for (int i = 0; i < 3; i++) out[i] = land((M->m[i][0] * v[0] + M->m[i][1] * v[1] + M->m[i][2] * v[2]) * scale, M->n);
}
static Q4 q_keep_small(Q4 q) {                        // halve all four (with the mouth) while any passes 2^12: still an exact turn
  for (;;) {
    int64_t m = q.a < 0 ? -q.a : q.a; int64_t t;
    t = q.b < 0 ? -q.b : q.b; if (t > m) m = t; t = q.c < 0 ? -q.c : q.c; if (t > m) m = t; t = q.d < 0 ? -q.d : q.d; if (t > m) m = t;
    if (m <= 4096) return q;
    q.a = land(q.a, 2); q.b = land(q.b, 2); q.c = land(q.c, 2); q.d = land(q.d, 2);
  }
}

// ---- the usual way, for comparison: corners kept in 1/16 pixel, turned each latch by the same turn's table rounded to 1/4096,
// products floored by a shift. This is how a great many small-chip 3D demos spin a model.
static Tab usual_table(const Mat *M) { Tab t; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) t.m[i][j] = land(M->m[i][j] * 4096, M->n); return t; }
static void usual_turn(const Tab *t, int32_t v[3]) {
  int32_t o[3];
  for (int i = 0; i < 3; i++) o[i] = (int32_t)(((int64_t)t->m[i][0] * v[0] + (int64_t)t->m[i][1] * v[1] + (int64_t)t->m[i][2] * v[2]) >> 12);
  v[0] = o[0]; v[1] = o[1]; v[2] = o[2];
}
static uint32_t isqrt64(uint64_t n) { uint64_t r = 0, b = (uint64_t)1 << 62; while (b > n) b >>= 2;
  while (b) { if (n >= r + b) { n -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (uint32_t)r; }

// ================================================================ the picture: a list of triangles, thick lines and dots (1/16 px), painted in order
#define KY0 13
#define KY1 164
#define NPR 400
static Prim PR[NPR]; static int npr;
static void clip_y(Prim *p, int32_t lo, int32_t hi) { int32_t a = lo / 16 - 1, b = hi / 16 + 1; p->ya = (int16_t)(a < KY0 ? KY0 : a); p->yb = (int16_t)(b >= KY1 ? KY1 - 1 : b); }
static void p_tri(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint16_t c) {
  if (npr >= NPR) return; Prim *p = &PR[npr++]; p->kind = 0; p->c = c;
  if ((int64_t)(x1 - x0) * (y2 - y0) - (int64_t)(y1 - y0) * (x2 - x0) < 0) { int32_t t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }   // one winding
  p->x[0] = x0; p->y[0] = y0; p->x[1] = x1; p->y[1] = y1; p->x[2] = x2; p->y[2] = y2;
  int32_t lo = y0 < y1 ? y0 : y1; lo = lo < y2 ? lo : y2; int32_t hi = y0 > y1 ? y0 : y1; hi = hi > y2 ? hi : y2; clip_y(p, lo, hi); }
static void p_quad(const int32_t *q, uint16_t c) { p_tri(q[0], q[1], q[2], q[3], q[4], q[5], c); p_tri(q[0], q[1], q[4], q[5], q[6], q[7], c); }
static void p_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t r16, uint16_t c) {
  if (npr >= NPR) return; Prim *p = &PR[npr++]; p->kind = 1; p->c = c; p->x[0] = x0; p->y[0] = y0; p->x[1] = x1; p->y[1] = y1; p->r = r16;
  p->x[2] = (int32_t)isqrt64((uint64_t)((int64_t)(x1 - x0) * (x1 - x0) + (int64_t)(y1 - y0) * (y1 - y0)));
  clip_y(p, (y0 < y1 ? y0 : y1) - r16, (y0 > y1 ? y0 : y1) + r16); }
static void p_dot(int32_t x, int32_t y, int32_t r16, uint16_t c) { if (npr >= NPR) return; Prim *p = &PR[npr++]; p->kind = 2; p->c = c; p->x[0] = x; p->y[0] = y; p->r = r16; clip_y(p, y - r16, y + r16); }
static void FAST paint_prims(void) {
  for (int k = 0; k < npr; k++) { const Prim *p = &PR[k]; if (p->yb < band_y0 || p->ya >= band_y0 + TH) continue;
    int ya = p->ya > band_y0 ? p->ya : band_y0, yb = p->yb < band_y0 + TH - 1 ? p->yb : band_y0 + TH - 1;
    if (p->kind == 0) {
      int32_t lo = p->x[0] < p->x[1] ? p->x[0] : p->x[1]; lo = lo < p->x[2] ? lo : p->x[2]; int32_t hi = p->x[0] > p->x[1] ? p->x[0] : p->x[1]; hi = hi > p->x[2] ? hi : p->x[2];
      int xa = lo / 16 - 1, xb = hi / 16 + 1; if (xa < 0) xa = 0; if (xb >= SW) xb = SW - 1;
      for (int y = ya; y <= yb; y++) { uint16_t *o = OB + (y - band_y0) * SW; int32_t py = y * 16 + 8;
        for (int x = xa; x <= xb; x++) { int32_t px = x * 16 + 8; int in = 1;
          for (int e = 0; e < 3 && in; e++) { int f = e == 2 ? 0 : e + 1; if ((p->x[f] - p->x[e]) * (py - p->y[e]) - (p->y[f] - p->y[e]) * (px - p->x[e]) < 0) in = 0; }   // fits 32 bits: the glass is 5120 x 3840 sixteenths
          if (in) o[x] = p->c; } } }
    else if (p->kind == 1) {                                     // a thick line: per row, only where the line can be; per pixel, multiplies only
      int32_t x0 = p->x[0], y0 = p->y[0], dx = p->x[1] - x0, dy = p->y[1] - y0, L = p->x[2], r = p->r;
      int64_t l2 = (int64_t)dx * dx + (int64_t)dy * dy, r2 = (int64_t)r * r, rl = r2 * l2; int32_t ady = dy < 0 ? -dy : dy;
      int32_t ext_lo = (dx < 0 ? x0 + dx : x0) - r, ext_hi = (dx < 0 ? x0 : x0 + dx) + r;
      for (int y = ya; y <= yb; y++) { uint16_t *o = OB + (y - band_y0) * SW; int32_t qy = y * 16 + 8 - y0;
        int32_t lo = ext_lo, hi = ext_hi;
        if ((int64_t)ady * 8 > L) { int32_t xc = x0 + (int32_t)((int64_t)dx * qy / dy), w = (int32_t)((int64_t)r * L / ady) + 24; if (xc - w > lo) lo = xc - w; if (xc + w < hi) hi = xc + w; }
        int xa = lo / 16 - 1, xb = hi / 16 + 1; if (xa < 0) xa = 0; if (xb >= SW) xb = SW - 1;
        for (int x = xa; x <= xb; x++) { int32_t qx = x * 16 + 8 - x0; int64_t t = (int64_t)qx * dx + (int64_t)qy * dy; int in;
          if (t <= 0) in = (int64_t)qx * qx + (int64_t)qy * qy <= r2;
          else if (t >= l2) { int64_t ex = qx - dx, ey = qy - dy; in = ex * ex + ey * ey <= r2; }
          else { int64_t cr = (int64_t)qx * dy - (int64_t)qy * dx; in = cr * cr <= rl; }
          if (in) o[x] = p->c; } } }
    else {
      int64_t r2 = (int64_t)p->r * p->r; int xa = (p->x[0] - p->r) / 16 - 1, xb = (p->x[0] + p->r) / 16 + 1; if (xa < 0) xa = 0; if (xb >= SW) xb = SW - 1;
      for (int y = ya; y <= yb; y++) { uint16_t *o = OB + (y - band_y0) * SW; int64_t dy = y * 16 + 8 - p->y[0];
        for (int x = xa; x <= xb; x++) { int64_t dx = x * 16 + 8 - p->x[0]; if (dx * dx + dy * dy <= r2) o[x] = p->c; } } } } }
static void p_arrow(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c) {   // a shaft and a head, in screen sixteenths
  int32_t dx = x1 - x0, dy = y1 - y0; int32_t l = (int32_t)isqrt64((uint64_t)((int64_t)dx * dx + (int64_t)dy * dy)); if (l < 16) { p_dot(x1, y1, 40, c); return; }
  int32_t hl = 160 < l / 2 ? 160 : l / 2, hw = hl * 5 / 8;                          // head length and half width
  int32_t bx = x1 - dx * hl / l, by = y1 - dy * hl / l;
  p_line(x0, y0, bx, by, 36, c); p_tri(x1, y1, bx - dy * hw / l, by + dx * hw / l, bx + dy * hw / l, by - dx * hw / l, c); }

// ---------------------------------------------------------------- the flat plane, tilted back in 3D (cos 3/5, sin 4/5), with a little perspective
static int32_t PL_CX = 160 * 16, PL_CY = 96 * 16, PL_S = 16;     // centre, and sixteenths of a pixel per plane unit
static void plane_pt(int64_t u, int64_t v, int64_t den, int32_t *sx, int32_t *sy) {   // the plane point (u/den, v/den)
  int64_t X = u * PL_S / den, Yd = v * PL_S / den;                                    // flat, in 1/16 px
  int64_t up = Yd * 3 / 5, away = Yd * 4 / 5, E = 16 * 420;                           // tilted back; the eye 420 px off
  *sx = PL_CX + (int32_t)(X * E / (E + away));
  *sy = PL_CY - (int32_t)(up * E / (E + away));
}
static void plane_grid(int R, const Cx *ring) {                  // grid lines out to R (about eight each way), axes, and the circle through *ring
  int st = R / 4 > 1 ? R / 4 : 1, lim = (R / st + 1) * st;
  for (int g = -lim; g <= lim; g += st) { int32_t a, b, c, d;
    plane_pt(g, -lim, 1, &a, &b); plane_pt(g, lim, 1, &c, &d); p_line(a, b, c, d, g ? 9 : 14, g ? C_GRID : C_AXIS);
    plane_pt(-lim, g, 1, &a, &b); plane_pt(lim, g, 1, &c, &d); p_line(a, b, c, d, g ? 9 : 14, g ? C_GRID : C_AXIS); }
  if (!ring) return;
  int32_t px = 0, py = 0;                                         // 64 exact points: the ring point turned by headings (no angle anywhere)
  for (int k = 0; k <= 64; k++) { int64_t P, Q; heading_walk(k, 16, &P, &Q); Unit u = heading_unit(P, Q); int32_t x, y;
    plane_pt(ring->a * u.c - ring->b * u.s, ring->a * u.s + ring->b * u.c, u.d, &x, &y);
    if (k) p_line(px, py, x, y, 10, C_AXIS); px = x; py = y; } }

// ---------------------------------------------------------------- cubes: eight corners turned by an exact four-number turn, or kept the usual way
static const int8_t CUBE_FACE[6][4] = {{1, 3, 7, 5}, {0, 4, 6, 2}, {2, 6, 7, 3}, {0, 1, 5, 4}, {4, 5, 7, 6}, {0, 2, 3, 1}};   // +x -x +y -y +z -z, outward
static void cube_corners(int32_t h, int32_t c[8][3]) { for (int i = 0; i < 8; i++) { c[i][0] = (i & 1) ? h : -h; c[i][1] = (i & 2) ? h : -h; c[i][2] = (i & 4) ? h : -h; } }
static void persp(int32_t cx16, int32_t cy16, const int32_t v[3], int32_t *sx, int32_t *sy) {   // v in 1/16 px; z toward the eye
  int64_t F = 16 * 520, d = F - v[2]; *sx = cx16 + (int32_t)((int64_t)v[0] * F / d); *sy = cy16 - (int32_t)((int64_t)v[1] * F / d); }
static void draw_cube(int32_t cx16, int32_t cy16, int32_t w[8][3], const int64_t nz[6], int64_t nd) {   // w: corners in 1/16 px; nz/nd: each face's facing
  int32_t sx[8], sy[8]; for (int i = 0; i < 8; i++) persp(cx16, cy16, w[i], &sx[i], &sy[i]);
  for (int f = 0; f < 6; f++) { const int8_t *q = CUBE_FACE[f];
    int64_t area = 0; for (int e = 0; e < 4; e++) { int a = q[e], b = q[(e + 1) & 3]; area += (int64_t)sx[a] * sy[b] - (int64_t)sx[b] * sy[a]; }
    if (area >= 0) continue;                                       // facing away (screen y runs down)
    int64_t lit = nz[f] > 0 ? nz[f] : 0; int shade = (int)(4 + lit * 11 / (nd ? nd : 1)); if (shade > 15) shade = 15;
    int32_t qd[8] = {sx[q[0]], sy[q[0]], sx[q[1]], sy[q[1]], sx[q[2]], sy[q[2]], sx[q[3]], sy[q[3]]}; p_quad(qd, FACE_C[f][shade]);
    for (int e = 0; e < 4; e++) { int a = q[e], b = q[(e + 1) & 3]; p_line(sx[a], sy[a], sx[b], sy[b], 9, C_GROUND); } } }
static void exact_cube(int32_t cx16, int32_t cy16, Q4 q, int32_t h) {
  Mat M = q_matrix(q); int32_t c[8][3], w[8][3]; cube_corners(h, c); for (int i = 0; i < 8; i++) q_apply(&M, c[i], w[i], 16);
  int64_t nz[6]; for (int f = 0; f < 6; f++) { int ax = f / 2; nz[f] = (f & 1) ? -M.m[2][ax] : M.m[2][ax]; }   // the face normal's toward-the-eye part, exactly
  draw_cube(cx16, cy16, w, nz, M.n); }

// ================================================================ the scenes
enum { S_BOX, S_HALF, S_QUARTER, S_ARROWS, S_TURN3D, S_ORDER, NS };
static const char *TITLE[NS] = {"1  A BOX GROWS: WIDTH x DEPTH x HEIGHT", "2  TIMES MINUS ONE", "3  TIMES I", "4  ARROW TIMES ARROW",
                                "5  A TURN IN 3D: FOUR WHOLE NUMBERS", "6  ORDER MATTERS IN 3D"};
static const int SC_LEN[NS] = {520, 300, 260, 520, 900, 330};
static int scene, sc_f, held, ghost = 1, page_pick = -1; static uint32_t frame_n;
static int lamp[4]; static uint32_t lamp_bad[NS];                 // a lamp that ever went red, per scene (the trace reads these)
// scene 1
static Rd BX, BY, BZ; static Grow BG; static int box_step;
#define BOX_STEPS 6
#define BOX_LATCH 80
static const Rd BOX0[3] = {{40, 6}, {32, 5}, {24, 7}};
// scenes 2-4
#define HN 24
static int64_t hP, hQ; static Unit hU; static int on_circ_ok;
static const Cx Z0 = {3, 1};
static const Cx PAIRS[4][2] = {{{2, 1}, {2, 1}}, {{1, 2}, {3, -1}}, {{3, 1}, {1, 1}}, {{3, 4}, {1, 2}}};
// scenes 5-6
#define CUBE_H 36
static Q4 TURNQ, STEP = {200, 1, 2, 3}; static Tab UT; static int32_t UC[8][3]; static int t3_rigid, t3_lat;
static Q4 OL, OR; static int order_ok;
static const Q4 BASE = {12, -3, 4, 0};                             // a resting tilt, so three faces show
static void scene_begin(int s) {
  scene = s; sc_f = 0; page_pick = -1;
  if (s == S_BOX) { BX = BOX0[0]; BY = BOX0[1]; BZ = BOX0[2]; box_step = 0; BG = box_latch(BX, BY, BZ); }
  if (s == S_TURN3D) { TURNQ.a = 1; TURNQ.b = TURNQ.c = TURNQ.d = 0; Mat S = q_matrix(STEP); UT = usual_table(&S); cube_corners(CUBE_H * 16, UC); t3_rigid = 1; t3_lat = 0; }
}
static void scene_frame(void) {
  sc_f++;
  if (scene == S_BOX) {                                            // a latch every BOX_LATCH frames: the edges take their rates
    int st = sc_f / BOX_LATCH; if (st > box_step && box_step < BOX_STEPS - 1) { BX.v += BX.r; BY.v += BY.r; BZ.v += BZ.r; box_step = st; BG = box_latch(BX, BY, BZ); }
    lamp[0] = box_sums(&BG); lamp[1] = BG.mix_rate == BG.slabs; lamp[2] = BG.rates_product != BG.slabs; }
  else if (scene == S_HALF || scene == S_QUARTER) {                // the heading walks one whole number a latch, pausing at each turn
    int k = sc_f - 30, top = scene == S_HALF ? 4 * HN : 2 * HN, stop = scene == S_HALF ? 2 * HN : HN;
    if (k < 0) k = 0; if (k > stop) { k -= 50; if (k < stop) k = stop; } if (k > top) k = top;
    heading_walk(k, HN, &hP, &hQ); hU = heading_unit(hP, hQ); on_circ_ok = on_circle(hU);
    Cx m1 = {-1, 0}, I = {0, 1}, one = {1, 0};
    if (scene == S_HALF) { Cx t = cmul(cmul(Z0, m1), m1); Cx mm = cmul(m1, m1); lamp[0] = on_circ_ok; lamp[1] = t.a == Z0.a && t.b == Z0.b && mm.a == one.a && mm.b == 0; }
    else { Cx ii = cmul(I, I), zi = cmul(Z0, I); lamp[0] = on_circ_ok; lamp[1] = ii.a == -1 && ii.b == 0; lamp[2] = zi.a == -Z0.b && zi.b == Z0.a; } }
  else if (scene == S_ARROWS) { int p = (sc_f / 130) & 3; lamp[0] = lengths_multiply(PAIRS[p][0], PAIRS[p][1]); }
  else if (scene == S_TURN3D) {                                    // two latches a frame: the exact turn composed and kept small; the usual cube turned
    for (int k = 0; k < 2; k++) { TURNQ = q_keep_small(qmul(STEP, TURNQ)); Mat M = q_matrix(TURNQ); if (!rigid(&M)) t3_rigid = 0; for (int i = 0; i < 8; i++) usual_turn(&UT, UC[i]); t3_lat++; }
    lamp[0] = t3_rigid; }
  else {                                                           // order: each quarter turn walks its heading (Q:P) one step a latch
    int ka = sc_f - 20, kb = sc_f - 20 - HN - 25; if (ka < 0) ka = 0; if (ka > HN) ka = HN; if (kb < 0) kb = 0; if (kb > HN) kb = HN;
    Q4 tA = {HN, ka, 0, 0}, sA = {HN, 0, kb, 0}, sB = {HN, 0, ka, 0}, tB = {HN, kb, 0, 0};
    OL = qmul(sA, qmul(tA, BASE)); OR = qmul(tB, qmul(sB, BASE));  // left: tilt then spin. right: spin then tilt
    Q4 T1 = {1, 1, 0, 0}, S1 = {1, 0, 1, 0}; Q4 ts = qmul(S1, T1), st = qmul(T1, S1);
    Mat a = q_matrix(OL), b = q_matrix(OR);
    order_ok = ts.d == -1 && st.d == 1 && ts.a == 1 && ts.b == 1 && ts.c == 1 && st.a == 1 && st.b == 1 && st.c == 1;
    lamp[0] = rigid(&a) && rigid(&b); lamp[1] = order_ok; }
  for (int i = 0; i < 4; i++) if (lamp[i] == 0) lamp_bad[scene]++; }
static int scene_done(void) { return sc_f >= SC_LEN[scene]; }

// ---------------------------------------------------------------- building each scene's picture
static void box_view(int64_t x0, int64_t y0, int64_t z0, int32_t *sx, int32_t *sy, int32_t s16) {   // a fixed view from above and in front
  *sx = 160 * 16 + (int32_t)((x0 - y0) * 7 * s16 / 8); *sy = 84 * 16 + (int32_t)((x0 + y0) * s16 / 2 - z0 * s16); }
static void box_piece(int64_t xa, int64_t xb, int64_t ya, int64_t yb, int64_t za, int64_t zb, const uint16_t *c, int32_t s) {
  if (xa >= xb || ya >= yb || za >= zb) return; int32_t q[8], a, b;
  box_view(xa, yb, zb, &a, &b, s); q[0] = a; q[1] = b; box_view(xb, yb, zb, &a, &b, s); q[2] = a; q[3] = b; box_view(xb, ya, zb, &a, &b, s); q[4] = a; q[5] = b; box_view(xa, ya, zb, &a, &b, s); q[6] = a; q[7] = b; p_quad(q, c[0]);   // top
  box_view(xb, ya, za, &a, &b, s); q[0] = a; q[1] = b; box_view(xb, yb, za, &a, &b, s); q[2] = a; q[3] = b; box_view(xb, yb, zb, &a, &b, s); q[4] = a; q[5] = b; box_view(xb, ya, zb, &a, &b, s); q[6] = a; q[7] = b; p_quad(q, c[1]);   // +x
  box_view(xa, yb, za, &a, &b, s); q[0] = a; q[1] = b; box_view(xb, yb, za, &a, &b, s); q[2] = a; q[3] = b; box_view(xb, yb, zb, &a, &b, s); q[4] = a; q[5] = b; box_view(xa, yb, zb, &a, &b, s); q[6] = a; q[7] = b; p_quad(q, c[2]); }  // +y
static void build_box(void) {
  int ph = sc_f - box_step * BOX_LATCH;                           // frames since this latch began
  int show = ph < 14 ? 0 : ph < 30 ? 1 : ph < 44 ? 2 : 3;         // the pieces appear in turn: slabs, rods, corner
  if (box_step == 0 && sc_f < 14) show = 0;
  int32_t s = 16;                                                 // sixteenths per unit, fixed for the scene (fits the last step)
  int64_t gap = ph < 14 ? 0 : ph < 64 ? (ph - 14 < 8 ? ph - 14 : 8) : ph < 74 ? 8 - (ph - 64) * 8 / 10 : 0;   // the pieces pulled apart, then pushed home
  int64_t xs[2] = {BX.v, BX.r}, ys[2] = {BY.v, BY.r}, zs[2] = {BZ.v, BZ.r};
  for (int sum = 0; sum <= 3; sum++) for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) for (int k = 0; k < 2; k++) {   // far cells first
    if (i + j + k != sum) continue; int n = i + j + k; if (n > show) continue;
    const uint16_t *c = n == 0 ? C_CORE : n == 1 ? C_SLAB : n == 2 ? C_ROD : C_CORN;
    int64_t ox = i * gap, oy = j * gap, oz = k * gap;
    box_piece(ox + (i ? xs[0] : 0), ox + (i ? xs[0] + xs[1] : xs[0]), oy + (j ? ys[0] : 0), oy + (j ? ys[0] + ys[1] : ys[0]), oz + (k ? zs[0] : 0), oz + (k ? zs[0] + zs[1] : zs[0]), c, s); } }
static void build_turn(void) {                                     // scenes 2 and 3: one arrow, turned by the heading, with its trail
  PL_CX = 160 * 16; PL_CY = 92 * 16; PL_S = 16 * 19; plane_grid(4, &Z0);
  int32_t ox, oy, x, y; plane_pt(0, 0, 1, &ox, &oy);
  int k = sc_f - 30, top = scene == S_HALF ? 4 * HN : 2 * HN, stop = scene == S_HALF ? 2 * HN : HN; if (k < 0) k = 0; if (k > stop) { k -= 50; if (k < stop) k = stop; } if (k > top) k = top;
  for (int j = 0; j <= k; j += 2) { int64_t P, Q; heading_walk(j, HN, &P, &Q); Unit u = heading_unit(P, Q); Cx t; t.a = Z0.a * u.c - Z0.b * u.s; t.b = Z0.a * u.s + Z0.b * u.c; plane_pt(t.a, t.b, u.d, &x, &y); p_dot(x, y, 22, C_TRAIL); }
  plane_pt(Z0.a, Z0.b, 1, &x, &y); p_arrow(ox, oy, x, y, C_DIM);
  Cx t; t.a = Z0.a * hU.c - Z0.b * hU.s; t.b = Z0.a * hU.s + Z0.b * hU.c; plane_pt(t.a, t.b, hU.d, &x, &y); p_arrow(ox, oy, x, y, C_Z); }
static void build_arrows(void) {                                   // scene 4: the triangle (0, 1, w) and the same shape (0, z, zw)
  int p = (sc_f / 130) & 3, f = sc_f % 130; Cx z = PAIRS[p][0], w = PAIRS[p][1], zw = cmul(z, w);
  int64_t big = norm2(zw); int R = 1; while ((int64_t)R * R < big) R++; if (R < 3) R = 3;
  PL_CX = 160 * 16; PL_CY = 96 * 16; PL_S = 16 * 96 / R; plane_grid(R, 0);
  int32_t o[2], one[2], wp[2], zp[2], zwp[2]; plane_pt(0, 0, 1, &o[0], &o[1]); plane_pt(1, 0, 1, &one[0], &one[1]); plane_pt(w.a, w.b, 1, &wp[0], &wp[1]); plane_pt(z.a, z.b, 1, &zp[0], &zp[1]);
  int g = f < 20 ? 0 : f > 80 ? 60 : f - 20;                       // the moving point: 1 -> w on the small triangle, z -> zw on the big one
  Cx m = {60 + g * (w.a - 1), g * w.b}; Cx zm = cmul(z, m); int32_t mp[2], zmp[2]; plane_pt(m.a, m.b, 60, &mp[0], &mp[1]); plane_pt(zm.a, zm.b, 60, &zmp[0], &zmp[1]);
  plane_pt(zw.a, zw.b, 1, &zwp[0], &zwp[1]);
  p_line(one[0], one[1], mp[0], mp[1], 14, C_W); p_line(o[0], o[1], one[0], one[1], 14, C_W); p_line(o[0], o[1], mp[0], mp[1], 14, C_W);
  p_line(zp[0], zp[1], zmp[0], zmp[1], 14, C_ZW); p_line(o[0], o[1], zp[0], zp[1], 14, C_ZW); p_line(o[0], o[1], zmp[0], zmp[1], 14, C_ZW);
  p_arrow(o[0], o[1], wp[0], wp[1], C_W); p_arrow(o[0], o[1], zp[0], zp[1], C_Z); if (g == 60) p_arrow(o[0], o[1], zwp[0], zwp[1], C_ZW);
  p_dot(one[0], one[1], 36, C_ONE); }
static void build_turn3d(void) {
  exact_cube(84 * 16, 92 * 16, TURNQ, CUBE_H);
  int32_t w[8][3]; for (int i = 0; i < 8; i++) for (int j = 0; j < 3; j++) w[i][j] = UC[i][j];
  int64_t nz[6]; for (int f = 0; f < 6; f++) { const int8_t *q = CUBE_FACE[f]; int64_t ax = w[q[1]][0] - w[q[0]][0], ay = w[q[1]][1] - w[q[0]][1], az = w[q[1]][2] - w[q[0]][2];
    int64_t bx = w[q[3]][0] - w[q[0]][0], by = w[q[3]][1] - w[q[0]][1]; (void)az; nz[f] = (ax * by - ay * bx); }   // facing, from the corners themselves
  int64_t nd = 0; for (int f = 0; f < 6; f++) { int64_t a = nz[f] < 0 ? -nz[f] : nz[f]; if (a > nd) nd = a; }
  draw_cube(236 * 16, 92 * 16, w, nz, nd);
  p_line(160 * 16, (KY0 + 4) * 16, 160 * 16, (KY1 - 4) * 16, 8, C_DIM); }
static void build_order(void) { exact_cube(84 * 16, 92 * 16, OL, 34); exact_cube(236 * 16, 92 * 16, OR, 34); p_line(160 * 16, (KY0 + 4) * 16, 160 * 16, (KY1 - 4) * 16, 8, C_DIM); }

// ---------------------------------------------------------------- the words: what is often taught (amber), what the picture shows (green)
#define LY(i) (KY1 + 2 + 9 * (i))
static int page(void) { return page_pick >= 0 ? page_pick : (sc_f / 170) & 1; }
static void told(int a, const char *s1, const char *s2) { say(4, LY(a), C_TOLD, "%s", s1); if (s2) say(4, LY(a + 1), C_TOLD, "%s", s2); }
static void here(int a, const char *s1, const char *s2) { say(4, LY(a), C_HERE, "%s", s1); if (s2) say(4, LY(a + 1), C_HERE, "%s", s2); }
static void edge_stats(int32_t *lo, int32_t *hi, int32_t *slid) {  // the usual cube's edges in tenths of a percent of the start; its centre's slide in px
  static const int E[12][2] = {{0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7}}; *lo = 1 << 30; *hi = 0;
  for (int e = 0; e < 12; e++) { int64_t d2 = 0; for (int j = 0; j < 3; j++) { int64_t d = UC[E[e][0]][j] - UC[E[e][1]][j]; d2 += d * d; } int32_t l = (int32_t)(isqrt64((uint64_t)d2) * 1000 / (2 * CUBE_H * 16)); if (l < *lo) *lo = l; if (l > *hi) *hi = l; }
  int64_t cx = 0, cy = 0, cz = 0; for (int i = 0; i < 8; i++) { cx += UC[i][0]; cy += UC[i][1]; cz += UC[i][2]; } cx /= 8; cy /= 8; cz /= 8;
  *slid = (int32_t)(isqrt64((uint64_t)(cx * cx + cy * cy + cz * cz)) / 16); }
static void compose(void) {
  ntx = 0; for (int i = 0; i < 4; i++) lamp[i] = lamp[i] < 0 ? -1 : lamp[i];
  say(4, 2, C_LIME, "%s", TITLE[scene]);
  if (scene == S_BOX) {
    int ph = sc_f - box_step * BOX_LATCH, show = ph < 14 ? 0 : ph < 30 ? 1 : ph < 44 ? 2 : 3;
    say(4, LY(0), C_INK, "EDGES %s x %s x %s, GROWING %s, %s, %s A STEP", C1(BX.v), C1(BY.v), C1(BZ.v), C1(BX.r), C1(BY.r), C1(BZ.r));
    say(4, LY(1), C_INK, "VOLUME %s -> %s: GREW %s", C1(BG.old_vol), C1(BG.new_vol), C1(BG.new_vol - BG.old_vol));
    int x = say(4, LY(2), C_INK, "= ");
    if (show >= 1) x = say(x, LY(2), C_SLAB[0], "SLABS %s ", C1(BG.slabs));
    if (show >= 2) x = say(x, LY(2), C_ROD[0], "+ RODS %s ", C1(BG.rods));
    if (show >= 3) x = say(x, LY(2), C_CORN[0], "+ CORNER %s", C1(BG.corner));
    if (page() == 0) { told(3, "OFTEN TAUGHT: THE THIN PIECES ARE 'INFINITELY", "SMALL', SO THEY VANISH AND ONLY THE SLABS COUNT.");
      here(5, "HERE NOTHING VANISHES: EVERY PIECE IS COUNTED, AND", "THE SUM IS THE GROWTH EXACTLY, TO THE LAST UNIT."); }
    else { say(4, LY(3), C_TOLD, "OFTEN GUESSED: A PRODUCT'S RATE = RATES MULTIPLIED:");
      say(4, LY(4), C_TOLD, "%s x %s x %s = %s. THAT IS ONLY THE CORNER.", C1(BX.r), C1(BY.r), C1(BZ.r), C1(BG.rates_product));
      say(4, LY(5), C_HERE, "THE RATE IS THE SLABS, %s: THE MIX RULE TWICE.", C1(BG.mix_rate));
      here(6, "RODS AND CORNER ARE HOW THE SLABS THEMSELVES GROW.", 0); }
    lamp[3] = -1; }
  else if (scene == S_HALF || scene == S_QUARTER) {
    Cx m1 = {-1, 0}, I = {0, 1}; Cx a = cmul(Z0, scene == S_HALF ? m1 : I), b = cmul(a, scene == S_HALF ? m1 : I);
    int k = sc_f - 30, stop = scene == S_HALF ? 2 * HN : HN;
    if (scene == S_HALF) { say(4, LY(0), C_INK, "(3, 1) x (-1) = (%d, %d): THE ARROW, HALF TURNED", (int)a.a, (int)a.b);
      if (k > stop + 50) say(4, LY(1), C_INK, "(%d, %d) x (-1) = (%d, %d): A WHOLE TURN, HOME EXACTLY", (int)a.a, (int)a.b, (int)b.a, (int)b.b); }
    else { say(4, LY(0), C_INK, "(3, 1) x I = (%d, %d): A QUARTER TURN", (int)a.a, (int)a.b);
      if (k > stop + 50) say(4, LY(1), C_INK, "(%d, %d) x I = (%d, %d) = (3, 1) x (-1): A HALF TURN", (int)a.a, (int)a.b, (int)b.a, (int)b.b); }
    say(4, LY(2), C_SOFT, "TURN (P:Q) = (%d:%d). TIP ON THE CIRCLE: %s", (int)hP, (int)hQ, on_circ_ok ? "EXACTLY" : "NO");
    if (scene == S_HALF) {
      if (page() == 0) { told(3, "OFTEN TAUGHT: 'TWO NEGATIVES MAKE A POSITIVE', A", "RULE TO LEARN BY HEART.");
        here(5, "HERE: TIMES -1 IS A HALF TURN. TWO HALF TURNS ARE A", "WHOLE TURN, SO (-1) x (-1) = 1. NOTHING TO MEMORISE."); }
      else { told(3, "OFTEN SAID: TURNING NEEDS ANGLES, SIN, COS AND PI.", 0);
        here(4, "HERE A TURN IS TWO WHOLE NUMBERS (P:Q). THE TIP IS", "(Q*Q-P*P, 2PQ) / (P*P+Q*Q): ON THE CIRCLE FOR ANY");
        here(6, "WHOLE P AND Q, EXACTLY. NO ANGLE IS EVER MADE.", 0); } }
    else {
      if (page() == 0) { told(3, "OFTEN TAUGHT: I IS THE SQUARE ROOT OF -1, AN", "'IMAGINARY' ONE: NO NUMBER ON A LINE SQUARES TO -1.");
        here(5, "TRUE ON A LINE. I IS A QUARTER TURN. DONE TWICE,", "IT IS A HALF TURN, x(-1): ALL THAT I x I = -1 SAYS."); }
      else { told(3, "OFTEN THOUGHT: IMAGINARY MEANS LESS REAL.", 0);
        here(4, "I IS AS PLAIN AS -1: -1 IS A HALF TURN, I A QUARTER.", "BOTH ARE INSTRUCTIONS; NEITHER IS A THING TO FIND.");
        lamp[3] = -1; } } }
  else if (scene == S_ARROWS) {
    int p = (sc_f / 130) & 3; Cx z = PAIRS[p][0], w = PAIRS[p][1], zw = cmul(z, w);
    say(4, LY(0), C_INK, "(%d,%d) x (%d,%d) = (%d*%d - %d*%d, %d*%d + %d*%d) = (%d,%d)", (int)z.a, (int)z.b, (int)w.a, (int)w.b, (int)z.a, (int)w.a, (int)z.b, (int)w.b, (int)z.a, (int)w.b, (int)z.b, (int)w.a, (int)zw.a, (int)zw.b);
    say(4, LY(1), C_INK, "LENGTH SQUARED: %s x %s = %s = %s + %s", C1(norm2(z)), C1(norm2(w)), C1(norm2(z) * norm2(w)), C1(zw.a * zw.a), C1(zw.b * zw.b));
    say(4, LY(2), C_SOFT, "TRIANGLE (0, 1, W) AND (0, Z, ZW): ONE SHAPE");
    if (page() == 0) { told(3, "OFTEN TAUGHT: TO MULTIPLY, CHANGE TO ANGLES WITH", "SIN, COS AND PI, ADD THE ANGLES, THEN CHANGE BACK.");
      here(5, "HERE: FOUR WHOLE MULTIPLIES. LENGTHS MULTIPLY AND", "TURNS ADD; NO ANGLE APPEARS, NOTHING IS ROUNDED."); }
    else { told(3, "OFTEN SAID: COMPLEX NUMBERS ARE ABSTRACT.", 0);
      here(4, "THEY ARE ARROWS, WITH ONE RULE: (A,B)(C,D) =", "(AC-BD, AD+BC). ITS ONE SPECIAL PART IS I x I = -1,"); here(6, "THE -BD: TWO QUARTER TURNS MAKE A HALF TURN.", 0); }
    lamp[1] = lamp[2] = lamp[3] = -1; }
  else if (scene == S_TURN3D) {
    int32_t lo, hi, slid; edge_stats(&lo, &hi, &slid);
    say(4, LY(0), t3_rigid ? C_OK : C_BAD, "LEFT (%lld,%lld,%lld,%lld), %d TURNS: %s", (long long)TURNQ.a, (long long)TURNQ.b, (long long)TURNQ.c, (long long)TURNQ.d, t3_lat, t3_rigid ? "RIGID" : "NOT RIGID");
    say(4, LY(1), C_INK, "RIGHT: THE USUAL WAY, SIN/COS ROUNDED TO 1/4096");
    say(4, LY(2), C_TOLD, "RIGHT: EDGES %d.%d%% TO %d.%d%% OF START. SLID %d PX", lo / 10, lo % 10, hi / 10, hi % 10, slid);
    int pg = page_pick >= 0 ? page_pick : (sc_f / 170) % 3;
    if (pg == 0) { told(3, "OFTEN ASKED: ADD A THIRD PART TO COMPLEX NUMBERS TO", "TURN IN 3D? NO 3-PART NUMBER MULTIPLIES THAT WAY.");
      here(5, "A 3D TURN TAKES FOUR WHOLE NUMBERS (HAMILTON, 1843).", "THE FLAT TURN (P:Q) IS THIS WITH TWO OF FOUR AT 0."); }
    else if (pg == 1) { told(3, "OFTEN ASSUMED: SPINNING A MODEL AGAIN AND AGAIN", "KEEPS IT RIGID.");
      here(5, "THE ROUNDED WAY CREEPS: WATCH THE RIGHT CUBE WANDER.", "THE FOUR NUMBERS COMPOSE EXACTLY: NOTHING CREEPS."); }
    else { told(3, "THE USUAL CURE: RECOMPUTE FROM AN ANGLE COUNTER", "EVERY FRAME. IT WORKS, BUT THE COUNT IS TIME ITSELF.");
      here(5, "HERE THE TURN ITSELF IS KEPT AND COMPOSED: FOUR", "NUMBERS, HALVED WHEN THEY GROW; STILL AN EXACT TURN."); }
    lamp[1] = lamp[2] = lamp[3] = -1; }
  else {
    say(4, LY(0), C_INK, "LEFT: TILT, THEN SPIN.      RIGHT: SPIN, THEN TILT.");
    say(4, LY(1), C_INK, "TILT (1,1,0,0) AND SPIN (1,0,1,0): QUARTER TURNS");
    say(4, LY(2), order_ok ? C_OK : C_BAD, "SPIN x TILT = (1,1,1,-1)   TILT x SPIN = (1,1,1,1)");
    told(3, "OFTEN TAUGHT: ORDER NEVER MATTERS IN MULTIPLYING.", 0);
    here(4, "TRUE FOR NUMBERS, AND FOR TURNS IN ONE FLAT PLANE.", "IN 3D THE TURNS GO ROUND DIFFERENT AXES, SO ORDER");
    here(6, "MATTERS, AND THE FOUR-NUMBER RULE SAYS SO EXACTLY.", 0);
    lamp[2] = lamp[3] = -1; } }

// ---------------------------------------------------------------- hands (board only)
#ifdef ON_BOARD
static int pa, pb, pc, pp;
static void hands(void) { int a = !digitalRead(PIN_A), b = !digitalRead(PIN_B), c = !digitalRead(PIN_C), p = !digitalRead(PIN_JSW);
  if (a && !pa) { ghost = 0; scene_begin((scene + 1) % NS); }
  if (b && !pb) { int pg = page(); page_pick = (scene == S_TURN3D ? (pg + 1) % 3 : !pg); }
  if (c && !pc) held = !held;
  if (p && !pp) scene_begin(scene);
  pa = a; pb = b; pc = c; pp = p; }
#endif

// ---------------------------------------------------------------- the frame
static uint16_t *RB[2]; static uint32_t wire_print, f_tiles, c_world, c_draw, slot_n;
#ifdef DESK
static uint16_t SHOWN[NTY][SW * TH];
#endif
static void FAST send_band(int b, uint16_t *rb) {
#ifndef ON_BOARD
  uint32_t h = 0x811c9dc5u; const uint32_t *q = (const uint32_t *)rb; for (int k = 0; k < SW * TH / 2; k++) { h = (h ^ q[k]) * 0x01000193u; h ^= h >> 15; }
  wire_print = (wire_print ^ h) * 0x01000193u;
#endif
#ifdef DESK
  memcpy(SHOWN[b], rb, sizeof SHOWN[b]);
#endif
  window(0, SW - 1, b * TH, b * TH + TH - 1); pix(rb, SW * TH * 2); f_tiles++; }
static void strip_band(void) {
  rect(0, 230, SW, 10, C_DEEP);
  for (int i = 0; i < NS; i++) rect(6 + i * 14, 232, 10, 6, i == scene ? C_LIME : C_DIM);
  if (held) rect(96, 232, 6, 6, C_WHITE);
  for (int i = 0; i < 4; i++) { if (lamp[i] < 0) continue; rect(SW - 16 - (3 - i) * 16, 231, 12, 8, lamp[i] ? C_OK : C_BAD); } }
static void band(void) { for (int k = 0; k < SW * TH; k++) OB[k] = C_GROUND; if (band_y0 < KY0) rect(0, 0, SW, KY0 - 1, C_DEEP);
  paint_prims(); for (int i = 0; i < ntx; i++) draw_text(&TXS[i]); if (band_y0 + TH > 230) strip_band(); }
static void build(void) { npr = 0;
  if (scene == S_BOX) build_box(); else if (scene == S_HALF || scene == S_QUARTER) build_turn(); else if (scene == S_ARROWS) build_arrows();
  else if (scene == S_TURN3D) build_turn3d(); else build_order(); }
void frame(void) {
  uint32_t c0 = cyc(); f_bytes = 0; f_tiles = 0;
#ifdef ON_BOARD
  hands();
#endif
  for (int i = 0; i < 4; i++) lamp[i] = -1;
  if (!held) scene_frame();
  if (scene_done() && !held && ghost) { scene_begin((scene + 1) % NS); scene_frame(); }
  compose(); build();
  uint32_t c1 = cyc(); wire_print = 0x811c9dc5u;
  for (int b = 0; b < NTY; b++) { band_y0 = b * TH; int s = (int)(slot_n++ & 1); OB = RB[s]; m_wait(s); band(); send_band(b, OB); m_fence(s); }
  uint32_t c2 = cyc(); c_world = c1 - c0; c_draw = c2 - c1; frame_n++; }
static uint32_t glass_print(void) { return wire_print; }
static void say_line(char *b, int n) {
  int32_t lo = 0, hi = 0, slid = 0; if (scene == S_TURN3D) edge_stats(&lo, &hi, &slid);
  snprintf(b, n, "scene %d f %d lamps %d %d %d %d box %lld=%lld+%lld+%lld+%lld mix %lld head %d:%d q %lld,%lld,%lld,%lld usual %d-%d slid %d prims %d",
           scene, sc_f, lamp[0], lamp[1], lamp[2], lamp[3], (long long)BG.new_vol, (long long)BG.old_vol, (long long)BG.slabs, (long long)BG.rods, (long long)BG.corner, (long long)BG.mix_rate,
           (int)hP, (int)hQ, (long long)TURNQ.a, (long long)TURNQ.b, (long long)TURNQ.c, (long long)TURNQ.d, (int)lo, (int)hi, (int)slid, npr); }
static char checks_line[200];
static void boot_checks(void) {                                    // the rules, checked once at power-up over many values (as core_test does on the desk)
  int box = 1, cx = 1, q = 1; uint32_t r = 7;
  for (int i = 0; i < 2000; i++) { r = r * 1103515245u + 12345u; int64_t a = (int64_t)(r >> 20) - 2048; r = r * 1103515245u + 12345u; int64_t b = (int64_t)(r >> 20) - 2048;
    r = r * 1103515245u + 12345u; int64_t c = (int64_t)(r >> 20) - 2048; r = r * 1103515245u + 12345u; int64_t d = (int64_t)(r >> 20) - 2048;
    Rd x = {a, b % 40}, y = {b, c % 40}, z = {c, d % 40}; Grow g = box_latch(x, y, z); if (!box_sums(&g) || g.mix_rate != g.slabs) box = 0;
    Cx u = {a, b}, v = {c, d}; if (!lengths_multiply(u, v)) cx = 0;
    Q4 t = {a, b, c, d}; Mat M = q_matrix(t); if (t.a | t.b | t.c | t.d) if (!rigid(&M)) q = 0; }
  snprintf(checks_line, sizeof checks_line, "CHECKS box(growth = slabs+rods+corner, mix = slabs) %s | arrows(|zw|2 = |z|2|w|2) %s | 3D(M*Mt = n*n*I) %s (2000 each)",
           box ? "PASS" : "FAIL", cx ? "PASS" : "FAIL", q ? "PASS" : "FAIL"); }
#ifdef DESK
static uint32_t desk_expected_print(void) { uint32_t h = 0x811c9dc5u;
  for (int b = 0; b < NTY; b++) for (int k = 0; k < SW * TH; k++) { uint16_t v = SHOWN[b][k]; v = (uint16_t)((v >> 8) | (v << 8)); h = (h ^ (v & 255)) * 0x01000193u; h = (h ^ (v >> 8)) * 0x01000193u; } return h; }
static void desk_line(void) { char b[300]; say_line(b, sizeof b); printf("%s", b); }
static void desk_books(void) { printf("%s\n", checks_line); for (int s = 0; s < NS; s++) printf("LAMPS scene %d red on %u frames\n", s, (unsigned)lamp_bad[s]); }
#endif
void setup(void) {
#if !defined(DESK) && FRAMES > 0
  Serial0.begin(921600);
#elif defined(ON_BOARD)
  Serial.begin(115200); Serial.setTxTimeoutMs(0); delay(300);   // a USB print never waits for a host that isn't reading (Hiccup's first cure)
#endif
  STAGE("KAKERU 1 boot\n");
  for (int i = 0; i < 2; i++) RB[i] = (uint16_t *)HEAP_DMA(SW * TH * 2);
  grow_colours(); grow_face(); boot_checks(); STAGE("%s\n", checks_line);
#ifdef ON_BOARD
  pinMode(PIN_A, INPUT_PULLUP); pinMode(PIN_B, INPUT_PULLUP); pinMode(PIN_C, INPUT_PULLUP); pinMode(PIN_JSW, INPUT_PULLUP);
#endif
  panel_begin(); scene_begin(S_BOX); }
#ifndef DESK
static uint32_t rep_n, rep_sum, rep_max, last_us;
static void one_pass(void) {
#if FRAMES == 0 && !defined(MOUTH_FIFO)
  uint32_t now = micros(), us = last_us ? now - last_us : 0; last_us = now;
#endif
  frame();
#if FRAMES > 0
  { char b[300]; say_line(b, sizeof b); Serial0.printf("F %u glass %08x world %u draw %u bytes %u %s\n", (unsigned)frame_n, (unsigned)glass_print(), (unsigned)c_world, (unsigned)c_draw, (unsigned)f_bytes, b); }
  if (frame_n >= FRAMES) { m_wait_all(); Serial0.printf("%s\n", checks_line); for (int s = 0; s < NS; s++) Serial0.printf("LAMPS scene %d red on %u frames\n", s, (unsigned)lamp_bad[s]);
    Serial0.printf("DONE\n"); while (1) delay(1000); }
#elif defined(ON_BOARD)
  if (us) { rep_sum += us; if (us > rep_max) rep_max = us; }
  if (++rep_n >= 100) { if (Serial.availableForWrite() >= 300) Serial.printf("KAKERU REAL frame avg %u us worst %u us | scene %d | %s\n", (unsigned)(rep_sum / rep_n), (unsigned)rep_max, scene, checks_line);
    rep_n = 0; rep_sum = 0; rep_max = 0; }
#endif
}
#if defined(ON_BOARD)
extern bool loopTaskWDTEnabled;
void loop(void) { uint32_t rest_at = xTaskGetTickCount();          // never return on this one-core chip; feed the watchdog; rest a tick each second
  for (;;) { one_pass(); if (loopTaskWDTEnabled) esp_task_wdt_reset(); if (xTaskGetTickCount() - rest_at >= configTICK_RATE_HZ) { rest_at = xTaskGetTickCount(); vTaskDelay(1); } } }
#else
void loop(void) { one_pass(); }
#endif
#endif
