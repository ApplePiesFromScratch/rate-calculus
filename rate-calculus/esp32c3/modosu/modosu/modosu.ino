// MODOSU (戻す, put back): a break on two tables, run back. ESP32-C3 SuperMini + 2.0" ST7789 (320 x 240), whole numbers only.
// Top table: whole numbers. Every ball is a reading (value, rate). One latch: rate += push(values); value += rate.
// The push reads values only, so the latch is its own undoing: turn the rates round and the same rule walks the past.
// Bottom table: the same law in 32-bit float, started from the same rack and the same shot.
// Shoot, let it run, run it back. The whole-number rack comes back bit for bit after any number of touches.
// The float rack comes back after a short run, and not after a long one: its rounding is not its own undoing.
// Hands: stick turns the aim (left/right) and sets the power (up/down). A shoot. B run back now. C hold. Press: rack again.
// Left alone for 20 seconds it plays its own show: the same shot run back after 1,200 latches, then after 3,000.
// The rule (modosu_core.h) is the same file as the Uno's: in the show, both boards print the same fingerprint at the same latch.
// Wiring: SCK 4, MOSI 6, RST 10, DC 5, CS 7, BL 3V3. Stick VRx 0, VRy 1, press 2. Buttons A 3, B 20, C 21 (to ground).
// Arduino IDE: "ESP32C3 Dev Module", core 3.x, USB CDC On Boot: Enabled. Serial Monitor 115200: the boot checks and real frame times.
// ---- fixes (uncomment):
//#define RGB_ORDER
//#define NO_INVERT
//#define ROT180
//#define SAFE_SPI
//#define FLIP_X
//#define FLIP_Y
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
#endif
#pragma GCC optimize("O2")
#ifndef FRAMES
#define FRAMES 0
#endif
#if !defined(DESK) && !defined(MOUTH_FIFO) && FRAMES == 0
#define ON_BOARD 1
#include <esp_task_wdt.h>
#endif
#define PIN_SCK 4
#define PIN_MOSI 6
#define PIN_RST 10
#define PIN_DC 5
#define PIN_CS 7
#define PIN_JX 0
#define PIN_JY 1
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
static void commas(char *o, uint64_t v) { char t[32]; int n = 0; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); int k = 0; for (int i = n - 1; i >= 0; i--) { o[k++] = t[i]; if (i && i % 3 == 0) o[k++] = ','; } o[k] = 0; }
static const char *C1(uint64_t v) { static char b[4][32]; static int i; i = (i + 1) & 3; commas(b[i], v); return b[i]; }
static int32_t isqrt32u(uint32_t v) { uint32_t r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (int32_t)r; }
static uint16_t C_GROUND, C_FELT, C_FELT2, C_FELTF, C_FELTF2, C_WOOD, C_WOOD2, C_EX, C_FL, C_BAD, C_OK, C_DIM, C_WHITE, C_INK, C_SOFT, C_RING, C_RINGF, C_AIM;
static uint16_t BALL_C[16][4];                                 // every ball: rim, body, light, highlight
static const uint8_t NUM[16] = {0, 1, 9, 2, 10, 8, 3, 11, 4, 12, 5, 13, 6, 14, 7, 15};   // rack place -> ball number (the 8 in the middle)
static void grow_colours(void) {
  C_GROUND = glass(12, 16, 20); C_FELT = glass(18, 92, 52); C_FELT2 = glass(24, 104, 60); C_FELTF = glass(22, 64, 104); C_FELTF2 = glass(28, 74, 118);
  C_WOOD = glass(96, 56, 30); C_WOOD2 = glass(132, 82, 44); C_EX = glass(91, 143, 240); C_FL = glass(240, 150, 70); C_BAD = glass(255, 96, 80); C_OK = glass(110, 225, 160);
  C_DIM = glass(70, 84, 92); C_WHITE = glass(255, 255, 255); C_INK = glass(222, 230, 228); C_SOFT = glass(150, 166, 170); C_RING = glass(70, 150, 100); C_RINGF = glass(80, 120, 170); C_AIM = glass(250, 250, 210);
  static const int B[9][3] = {{236, 234, 222}, {250, 200, 30}, {40, 90, 225}, {222, 44, 40}, {130, 60, 180}, {250, 124, 24}, {24, 150, 70}, {150, 34, 44}, {28, 28, 32}};
  for (int k = 0; k < 16; k++) { int n = NUM[k], c = n > 8 ? n - 8 : n; const int *b = B[c];
    BALL_C[k][0] = glass(b[0] * 5 / 9, b[1] * 5 / 9, b[2] * 5 / 9); BALL_C[k][1] = glass(b[0], b[1], b[2]);
    BALL_C[k][2] = glass((b[0] + 255) / 2, (b[1] + 255) / 2, (b[2] + 255) / 2); BALL_C[k][3] = glass(255, 255, 250);
    if (n == 8) { BALL_C[k][0] = glass(10, 10, 12); BALL_C[k][2] = glass(110, 110, 120); } } }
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
static void say(int x, int y, uint16_t c, const char *fmt, ...) { if (ntx >= NTXT) return; Txt *t = &TXS[ntx++]; t->x = (int16_t)x; t->y = (int16_t)y; t->c = c;
  va_list ap; va_start(ap, fmt); vsnprintf(t->s, sizeof t->s, fmt, ap); va_end(ap);
#ifdef DESK
  { int big = t->s[0] == 1, n = (int)strlen(t->s) - big; if (t->x + (big ? 12 : 6) * n - 1 > SW - 1) fprintf(stderr, "WIDE %d: %s\n", n, t->s + big); }
#endif
}
static void draw_text(const Txt *t) { int big = t->s[0] == 1, sc = big ? 2 : 1; if (t->y > band_y0 + TH || t->y + 7 * sc <= band_y0) return;
  for (int i = big, x = t->x; t->s[i]; i++, x += 6 * sc) { const uint8_t *g = GROW[(uint8_t)t->s[i] & 127]; if (!g) continue;
    for (int r = 0; r < 7 * sc; r++) { int y = t->y + r; if (y < band_y0 || y >= band_y0 + TH) continue; uint16_t *o = OB + (y - band_y0) * SW;
      for (int b = 0; b < 5 * sc; b++) if ((g[r / sc] >> (4 - b / sc)) & 1) { int xx = x + b; if (xx >= 0 && xx < SW) o[xx] = t->c; } } } }

// ================================================================ the rule (modosu_core.h, the same file as the Uno's)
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
static Table T, T0, RACK; static FTable F;
static int st, st_frames, show = 1, show_scene, idle_frames, held; static uint32_t n_latch, n_target, frame_n;
static uint32_t books_bad, touches_out; static int32_t off_exact; static float off_float; static int home_float, exact_home, last_exact_home = -1, last_home_float = -1;
static int32_t aim_x = 4096, aim_y = 0, power = 768;                 // the aim: a Minsky pair (turned by carried shears, its own undoing)
static const uint32_t SHOW_N[2] = {1000, 3000};
static void rack(void) { table_rack(&T); RACK = T; ftable_from(&F, &T); st = ST_AIM; st_frames = 0; n_latch = 0; m_hits = 0; memset(m_was, 0, sizeof m_was); }
static void shoot(int32_t vx, int32_t vy) { table_shoot(&T, vx, vy); T0 = T; ftable_from(&F, &T); st = ST_OUT; st_frames = 0; n_latch = 0; m_hits = 0; memset(m_was, 0, sizeof m_was); books_bad = 0; }
static void latch(int dir) {
  int32_t p0x, p0y, p1x, p1y; table_momentum(&T, &p0x, &p0y);
  table_step(&T); ftable_step(&F);
  table_momentum(&T, &p1x, &p1y); if (p1x - p0x != m_wx || p1y - p0y != m_wy) books_bad++;       // the books: only the cushions move the momentum
  if (dir > 0) n_latch++; else n_latch--; }
static void turn_round(void) { table_turn(&T); ftable_turn(&F); }
static void read_home(void) {
  exact_home = table_print(&T) == table_print(&T0); off_exact = table_off(&T, &T0); off_float = ftable_off(&F, &T0);
  home_float = 0; for (int i = 0; i < MB; i++) { float dx = F.x[i] - T0.x[i], dy = F.y[i] - T0.y[i]; if (dx * dx + dy * dy < (float)MU * MU) home_float++; } }
static void step_show(void) {
  st_frames++;
  if (st == ST_AIM) { if (show && st_frames >= 45) shoot(768, 16); return; }
  if (st == ST_OUT) { if (held) return; for (int k = 0; k < LPF; k++) { if (show && n_latch >= n_target) break; latch(+1); }
    touches_out = m_hits;
    if (show && n_latch >= n_target) { st = ST_HELD; st_frames = 0; } return; }
  if (st == ST_HELD) { if (st_frames >= 50) { turn_round(); st = ST_BACK; st_frames = 0; } return; }
  if (st == ST_BACK) { if (held) return; for (int k = 0; k < LPF && n_latch > 0; k++) latch(-1);
    if (n_latch == 0) { turn_round(); read_home(); last_exact_home = exact_home; last_home_float = home_float; st = ST_HOME; st_frames = 0; } else { off_exact = table_off(&T, &T0); off_float = ftable_off(&F, &T0); } return; }
  if (st == ST_HOME) { if (show && st_frames >= 110) { show_scene = (show_scene + 1) % 2; n_target = SHOW_N[show_scene]; rack(); } } }

// ---------------------------------------------------------------- hands (board only)
#ifdef ON_BOARD
static int pa, pb, pc, pp;
static int stick(int pin) { int v = analogRead(pin) - 2048; if (v > -420 && v < 420) return 0; return v > 0 ? (v - 420) / 400 + 1 : -((-v - 420) / 400 + 1); }
static void hands(void) {
  int a = !digitalRead(PIN_A), b = !digitalRead(PIN_B), c = !digitalRead(PIN_C), p = !digitalRead(PIN_JSW);
  int sx = stick(PIN_JX), sy = stick(PIN_JY);
#ifdef FLIP_X
  sx = -sx;
#endif
#ifdef FLIP_Y
  sy = -sy;
#endif
  int any = a || b || c || p || sx || sy;
  if (any) { idle_frames = 0; if (show) { show = 0; rack(); } } else if (++idle_frames > 600 && !show) { show = 1; show_scene = 0; n_target = SHOW_N[0]; rack(); }
  if (!show) {
    if (st == ST_AIM) { for (int k = 0; k < (sx < 0 ? -sx : sx); k++) { if (sx > 0) { aim_x -= aim_y >> 6; aim_y += aim_x >> 6; } else { aim_y -= aim_x >> 6; aim_x += aim_y >> 6; } }
      power += sy * -12; if (power < 192) power = 192; if (power > 1536) power = 1536;
      if (a && !pa) shoot(aim_x * power / 4096, aim_y * power / 4096); }
    if (b && !pb && st == ST_OUT) { turn_round(); st = ST_BACK; st_frames = 0; }
    if (p && !pp) rack(); }
  if (c && !pc) held = !held;
  pa = a; pb = b; pc = c; pp = p; }
#endif

// ================================================================ the glass
#define TOPY 0
#define BOTY 120
#define FX0 4                                                  // felt starts here; 2 px a dot, so a unit is 1/1024 px
static int16_t BX[2][MB], BY[2][MB];                           // this frame's ball centres on the glass, per table
static void place_balls(void) {
  for (int i = 0; i < MB; i++) { BX[0][i] = (int16_t)(FX0 + (T.x[i] >> 10)); BY[0][i] = (int16_t)(TOPY + 4 + (T.y[i] >> 10));
    float fx = F.x[i] / 1024.0f, fy = F.y[i] / 1024.0f; if (fx < -40) fx = -40; if (fx > 300) fx = 300; if (fy < -40) fy = -40; if (fy > 160) fy = 160;
    BX[1][i] = (int16_t)(FX0 + (int)fx); BY[1][i] = (int16_t)(BOTY + 4 + (int)fy); } }
static void table_band(int ty, uint16_t felt, uint16_t felt2, uint16_t ring) {
  rect(0, ty, 248, 120, C_WOOD); rect(1, ty + 1, 246, 2, C_WOOD2); rect(FX0, ty + 4, 240, 112, felt);
  rect(FX0 + 60, ty + 4, 1, 112, felt2);                      // the head string
  { int sx = FX0 + (int)((MW * 3 / 4 - 2 * MD) >> 10), sy = ty + 4 + (int)((MH / 2) >> 10); rect(sx - 1, sy, 3, 1, felt2); rect(sx, sy - 1, 1, 3, felt2); }   // the foot spot
  for (int k = 0; k < 6; k++) { int dx = FX0 + 30 + k * 36; rect(dx, ty + 1, 2, 2, C_INK); rect(dx, ty + 117, 2, 2, C_INK); }   // diamonds
  if (st == ST_BACK || st == ST_HOME) for (int i = 0; i < MB; i++) {                 // where every ball started: the rings it must land in
    int cx = FX0 + (int)(T0.x[i] >> 10), cy = ty + 4 + (int)(T0.y[i] >> 10);
    for (int a = -7; a <= 7; a++) for (int b = -7; b <= 7; b++) { int r2 = a * a + b * b; if (r2 < 44 || r2 > 56) continue; int y = cy + b, x = cx + a; if (y >= band_y0 && y < band_y0 + TH && x >= FX0 && x < FX0 + 240) OB[(y - band_y0) * SW + x] = ring; } } }
static void FAST ball_band(int tb, int ylo, int yhi) {
  for (int i = MB - 1; i >= 0; i--) { int cx = BX[tb][i], cy = BY[tb][i]; if (cy + 6 < band_y0 || cy - 6 >= band_y0 + TH) continue; int n = NUM[i];
    for (int b = -6; b <= 6; b++) { int y = cy + b; if (y < band_y0 || y >= band_y0 + TH || y < ylo || y >= yhi) continue; uint16_t *o = OB + (y - band_y0) * SW;
      for (int a = -6; a <= 6; a++) { int r2 = a * a + b * b; if (r2 > 40) continue; int x = cx + a; if (x < 0 || x >= 248) continue;
        int h2 = (a + 2) * (a + 2) + (b + 2) * (b + 2); int lv = r2 > 27 ? 0 : h2 < 3 ? 3 : h2 < 11 ? 2 : 1;
        uint16_t c = BALL_C[i][lv]; if (n > 8 && (b < -2 || b > 2) && lv) c = lv == 3 ? BALL_C[i][3] : glass(238, 236, 226);
        if (n > 8 && (b < -2 || b > 2) && !lv) c = glass(150, 148, 140);
        o[x] = c; } } } }
static void aim_band(void) {
  if (st != ST_AIM) return; int32_t ax = show ? 4096 : aim_x, ay = show ? 85 : aim_y;
  for (int tb = 0; tb < 2; tb++) { int cx = BX[tb][0], cy = BY[tb][0];
    for (int k = 4; k < 30; k += 2) { int xx = cx + (int)((int64_t)ax * k * 3 / 4096), yy = cy + (int)((int64_t)ay * k * 3 / 4096);
      if (yy >= band_y0 && yy < band_y0 + TH && xx >= FX0 && xx < FX0 + 240) OB[(yy - band_y0) * SW + xx] = C_AIM; } } }

// ---------------------------------------------------------------- the words (a column of 11 letters at the right)
#define PX0 252
#define LH 10
static void compose(void) {
  ntx = 0; int y = 4;
  say(PX0, y, C_OK, "WHOLE"); y += LH; say(PX0, y, C_OK, "NUMBERS"); y += LH + 3;
  say(PX0, y, C_INK, "LATCH"); y += LH; say(PX0, y, C_INK, "%s", C1(n_latch)); y += LH + 3;
  if (st == ST_OUT || st == ST_HELD) { say(PX0, y, C_SOFT, "TOUCHES"); y += LH; say(PX0, y, C_SOFT, "%s", C1(touches_out)); y += LH + 3; }
  else if (st == ST_BACK) { say(PX0, y, C_SOFT, "FARTHEST"); y += LH; say(PX0, y, C_SOFT, "%s DOT", C1((uint64_t)(off_exact / MU))); y += LH + 3; }
  else if (st == ST_HOME) { say(PX0, y, exact_home ? C_OK : C_BAD, exact_home ? "HOME:" : "MISSED BY"); y += LH; say(PX0, y, exact_home ? C_OK : C_BAD, exact_home ? "BIT FOR BIT" : "%s UNITS", C1((uint64_t)off_exact)); y += LH + 3; }
  else { y += 2 * LH + 3; }
  say(PX0, y, C_DIM, "PRINT"); y += LH; say(PX0, y, C_SOFT, "%08X", (unsigned)table_print(&T)); y += LH + 3;
  say(PX0, y, books_bad ? C_BAD : C_DIM, books_bad ? "BOOKS OPEN" : "BOOKS SHUT");
  y = 124;
  say(PX0, y, C_FL, "FLOAT"); y += LH; say(PX0, y, C_FL, "32-BIT"); y += LH + 3;
  say(PX0, y, C_SOFT, "SAME RACK,"); y += LH; say(PX0, y, C_SOFT, "SAME SHOT"); y += LH + 3;
  if (st == ST_HELD || st == ST_OUT) { say(PX0, y, C_DIM, "PRINT"); y += LH; say(PX0, y, C_SOFT, "%08X", (unsigned)ftable_print(&F)); }
  if (st == ST_BACK) { say(PX0, y, C_SOFT, "FARTHEST"); y += LH; say(PX0, y, C_SOFT, "%s DOT", C1((uint64_t)(off_float / MU))); }
  else if (st == ST_HOME) { say(PX0, y, home_float == MB ? C_OK : C_BAD, "HOME %d/16", home_float); y += LH; say(PX0, y, home_float == MB ? C_SOFT : C_BAD, "OFF %s DOT", C1((uint64_t)(off_float / MU))); }
  y = 216;
  static const char *SW_[5] = {"AIM", "OUT", "TURNING", "RUN BACK", "HOME"};
  say(PX0, y, held ? C_BAD : C_INK, "%s", held ? "HELD" : SW_[st]); y += LH;
  if (show) say(PX0, y, C_DIM, "SHOW %d/2", show_scene + 1); else say(PX0, y, C_DIM, "POWER %d", (int)power);
  if (st == ST_HOME && st_frames > 10) {
    say(16, TOPY + 14, C_OK, exact_home ? "\001BACK, EXACTLY" : "\001MISSED");
    say(16, BOTY + 14, home_float == MB ? C_OK : C_BAD, home_float == MB ? "\001BACK" : "\001%d OF 16 HOME", home_float);
    if (exact_home) say(16, TOPY + 34, C_INK, "%s LATCHES OUT AND BACK", C1(show ? SHOW_N[show_scene] : n_target));
  }
  if (st == ST_AIM && show) { say(16, TOPY + 14, C_INK, show_scene ? "RUN BACK AFTER 3,000 LATCHES" : "RUN BACK AFTER 1,000 LATCHES"); }
}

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
static void band(void) {
  for (int k = 0; k < SW * TH; k++) OB[k] = C_GROUND;
  if (band_y0 < 120) { table_band(TOPY, C_FELT, C_FELT2, C_RING); ball_band(0, TOPY + 1, TOPY + 119); }
  if (band_y0 + TH > 120) { table_band(BOTY, C_FELTF, C_FELTF2, C_RINGF); ball_band(1, BOTY + 1, BOTY + 119); }
  aim_band(); rect(249, 0, 1, 240, glass(30, 40, 46));
  for (int i = 0; i < ntx; i++) draw_text(&TXS[i]); }
void frame(void) {
  uint32_t c0 = cyc(); f_bytes = 0; f_tiles = 0;
#ifdef ON_BOARD
  hands();
#endif
  step_show(); compose(); place_balls();
  uint32_t c1 = cyc(); wire_print = 0x811c9dc5u;
  for (int b = 0; b < NTY; b++) { band_y0 = b * TH; int s = (int)(slot_n++ & 1); OB = RB[s]; m_wait(s); band(); send_band(b, OB); m_fence(s); }
  uint32_t c2 = cyc(); c_world = c1 - c0; c_draw = c2 - c1; frame_n++; }
static uint32_t glass_print(void) { return wire_print; }
static void say_line(char *b, int n) { snprintf(b, n, "st %d scene %d latch %lu print %08lx books_bad %lu touches %lu home %d float_home %d off %ld foff %ld", st, show_scene, (unsigned long)n_latch, (unsigned long)table_print(&T), (unsigned long)books_bad, (unsigned long)m_hits, st == ST_HOME ? exact_home : -1, st == ST_HOME ? home_float : -1, (long)off_exact, (long)off_float); { int k = (int)strlen(b); snprintf(b + k, n - k, " fprint %08lx", (unsigned long)ftable_print(&F)); } }
// boot: the rule run out 3,000 and back on the show's shot, before the glass lights: the chip checks its own undoing
static char checks_line[200];
static void boot_checks(void) { Table a, b; table_rack(&a); table_shoot(&a, 768, 16); b = a; uint32_t p0 = table_print(&a);
  for (int k = 0; k < 3000; k++) table_step(&b); uint32_t pn = table_print(&b); table_turn(&b); for (int k = 0; k < 3000; k++) table_step(&b); table_turn(&b);
  snprintf(checks_line, sizeof checks_line, "CHECKS out-and-back 3000: %s (rack %08lx, at 3000 %08lx, back %08lx)", table_print(&b) == p0 ? "EXACT" : "MISSED", (unsigned long)p0, (unsigned long)pn, (unsigned long)table_print(&b)); }
#ifdef DESK
static uint32_t desk_expected_print(void) { uint32_t h = 0x811c9dc5u;
  for (int b = 0; b < NTY; b++) for (int k = 0; k < SW * TH; k++) { uint16_t v = SHOWN[b][k]; v = (uint16_t)((v >> 8) | (v << 8)); h = (h ^ (v & 255)) * 0x01000193u; h = (h ^ (v >> 8)) * 0x01000193u; } return h; }
static void desk_line(void) { char b[240]; say_line(b, sizeof b); printf("%s", b); }
static void desk_books(void) { printf("%s\n", checks_line); }
#endif
void setup(void) {
#if !defined(DESK) && FRAMES > 0
  Serial0.begin(921600);
#elif defined(ON_BOARD)
  Serial.begin(115200); Serial.setTxTimeoutMs(0); delay(300);   // a USB print never waits for a host that isn't reading (Hiccup's first cure)
#endif
  STAGE("MODOSU 1 boot\n");
  for (int i = 0; i < 2; i++) RB[i] = (uint16_t *)HEAP_DMA(SW * TH * 2);
  grow_colours(); grow_face(); boot_checks(); STAGE("%s\n", checks_line);
#ifdef ON_BOARD
  pinMode(PIN_A, INPUT_PULLUP); pinMode(PIN_B, INPUT_PULLUP); pinMode(PIN_C, INPUT_PULLUP); pinMode(PIN_JSW, INPUT_PULLUP);
#endif
  panel_begin(); n_target = SHOW_N[0]; rack(); }
#ifndef DESK
static uint32_t rep_n, rep_sum, rep_max, last_us;
static void one_pass(void) {
#if FRAMES == 0 && !defined(MOUTH_FIFO)
  uint32_t now = micros(), us = last_us ? now - last_us : 0; last_us = now;
#endif
  frame();
#if FRAMES > 0
  { char b[240]; say_line(b, sizeof b); Serial0.printf("F %u glass %08x world %u draw %u bytes %u %s\n", (unsigned)frame_n, (unsigned)glass_print(), (unsigned)c_world, (unsigned)c_draw, (unsigned)f_bytes, b); }
  if (frame_n >= FRAMES) { m_wait_all(); Serial0.printf("%s\n", checks_line); Serial0.printf("STACK free %u words\n", (unsigned)uxTaskGetStackHighWaterMark(NULL)); Serial0.printf("HEAP free %u\n", (unsigned)ESP.getFreeHeap()); Serial0.printf("DONE\n"); while (1) delay(1000); }
#elif defined(ON_BOARD)
  if (us) { rep_sum += us; if (us > rep_max) rep_max = us; }
  if (++rep_n >= 100) { if (Serial.availableForWrite() >= 128) Serial.printf("MODOSU REAL frame avg %u us worst %u us | latch %u print %08x books_bad %u\n", (unsigned)(rep_sum / rep_n), (unsigned)rep_max, (unsigned)n_latch, (unsigned)table_print(&T), (unsigned)books_bad); rep_n = 0; rep_sum = 0; rep_max = 0; }
#endif
}
#if defined(ON_BOARD) && FRAMES == 0 && !defined(MOUTH_FIFO)
// The board: loop() never returns. On a single-core chip the core pauses between loop() passes about every 2 seconds;
// this loop feeds the loop watchdog itself and rests one tick a second so the idle task still runs (Hiccup.run's cure).
extern bool loopTaskWDTEnabled;
void loop(void) { uint32_t rest_at = xTaskGetTickCount();
  for (;;) { one_pass(); if (loopTaskWDTEnabled) esp_task_wdt_reset(); if (xTaskGetTickCount() - rest_at >= configTICK_RATE_HZ) { rest_at = xTaskGetTickCount(); vTaskDelay(1); } } }
#else
void loop(void) { one_pass(); }
#endif
#endif
