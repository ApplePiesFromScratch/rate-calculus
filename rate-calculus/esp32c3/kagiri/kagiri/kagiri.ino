// KAGIRI (限り, the limit): how far a rule reaches on this chip. ESP32-C3 SuperMini + 2.0" ST7789 (320 x 240). The math is on the glass.
// The square root of 2 is not its digits: it is the rule x -> (x + 2/x)/2 run on whole numbers p/q, with the bound that says how many
// digits are sure. On p/q the rule squares 1 + root 2 in its own ring, so p*p - 2*q*q = 1 is the rule's own invariant: it proves every
// digit, and it turns p' = p*p + 2*q*q into 2*p*p - 1 (two multiplies a step, not three). Nineteen steps reach 400,005 sure digits,
// as far as this chip's memory goes: Karatsuba where its scratch fits, schoolbook at the last step, which needs none.
// The digits stream out nine at a time (r = r*10^9; d = r/q; r = r - d*q), and at the end r0*10^N = q*D + R is checked modulo three primes.
// Then e by its own rule, 2 + 1/2! + 1/3! + ..., which in its own base is (2; 1, 1, 1, ...): its digits are only a change of base. 50,000 of them.
// A float and a double sit beside each, with how far they are right.
// Hands: A next part, B plant a fault (the division's correction is skipped: the check must turn coral), C hold, press: start again.
// Wiring: SCK 4, MOSI 6, RST 10, DC 5, CS 7, BL 3V3. Stick press 2. Buttons A 3, B 20, C 21 (to ground).
// Arduino IDE: "ESP32C3 Dev Module", core 3.x, USB CDC On Boot: Enabled. Serial Monitor 115200: the checks, and real times per part.
// ---- fixes (uncomment):
//#define RGB_ORDER
//#define NO_INVERT
//#define ROT180
//#define SAFE_SPI
// Bench builds only (set by the tools): DESK, MOUTH_FIFO, NULL_WIRE, FRAMES=n, KAGIRI_PLANT.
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

// ---------------------------------------------------------------- whole-number tools
#ifdef DESK
#define HEAP_DMA(n) malloc(n)
#define FAST
#else
#define HEAP_DMA(n) heap_caps_malloc((n), MALLOC_CAP_DMA)
#define FAST IRAM_ATTR
#endif
static int lg16(uint32_t v) { if (!v) return 0; int b = 31; while (!((v >> b) & 1)) b--; int f = b >= 4 ? (int)((v >> (b - 4)) & 15) : (int)((v << (4 - b)) & 15); return b * 16 + f; }   // 16 log2, never above it
static void commas(char *o, uint64_t v) { char t[32]; int n = 0; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); int k = 0; for (int i = n - 1; i >= 0; i--) { o[k++] = t[i]; if (i && i % 3 == 0) o[k++] = ','; } o[k] = 0; }
static const char *C1(uint64_t v) { static char b[4][32]; static int i; i = (i + 1) & 3; commas(b[i], v); return b[i]; }
static const char *MEGA(uint64_t v) { static char b[4][32]; static int i; i = (i + 1) & 3; if (v < 1000000) commas(b[i], v); else snprintf(b[i], 32, "%lu.%luM", (unsigned long)(v / 1000000), (unsigned long)(v / 100000 % 10)); return b[i]; }

// ---------------------------------------------------------------- colours and letters
static uint16_t C_GROUND, C_DEEP, C_EX, C_FL, C_BAD, C_OK, C_LIME, C_DIM, C_WHITE, C_INK, C_SOFT, C_RULE, C_DIG[10];
static void grow_colours(void) {
  C_GROUND = glass(10, 26, 22); C_DEEP = glass(0, 54, 46); C_EX = glass(91, 143, 240); C_FL = glass(232, 112, 60); C_BAD = glass(255, 111, 89); C_OK = glass(95, 211, 166);
  C_LIME = glass(230, 245, 200); C_DIM = glass(40, 64, 58); C_WHITE = glass(255, 255, 255); C_INK = glass(214, 228, 222); C_SOFT = glass(140, 166, 158); C_RULE = glass(26, 52, 46);
  for (int d = 0; d < 10; d++) C_DIG[d] = glass(120 + d * 13, 150 + d * 10, 200 + d * 5); }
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
static void grow_face(void) { for (int i = 0; FACE_CH[i]; i++) GROW[(uint8_t)FACE_CH[i]] = FACE[i]; for (int i = 0; EXTRA_CH[i]; i++) GROW[(uint8_t)EXTRA_CH[i]] = EXTRA[i];
  for (int c = 'a'; c <= 'z'; c++) GROW[c] = GROW[c - 32]; }
static const uint8_t TINY[10][5] = {{7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 7, 1, 7}, {5, 5, 7, 1, 1}, {7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 2, 2, 2}, {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7}};

// ---------------------------------------------------------------- the band painter
static uint16_t *OB; static int band_y0;
static void rect(int x0, int y0, int w, int h, uint16_t c) {
  int ya = y0 > band_y0 ? y0 : band_y0, yb = y0 + h < band_y0 + TH ? y0 + h : band_y0 + TH; int xa = x0 < 0 ? 0 : x0, xb = x0 + w > SW ? SW : x0 + w;
  for (int y = ya; y < yb; y++) { uint16_t *o = OB + (y - band_y0) * SW; for (int x = xa; x < xb; x++) o[x] = c; } }
static void meter(int x0, int y0, int w, int h, uint64_t num, uint64_t den, uint16_t c) { rect(x0, y0, w, h, C_RULE); if (!den) return; uint64_t f = (uint64_t)w * num / den; if (f > (uint64_t)w) f = w; if (num && f < 1) f = 1; rect(x0, y0, (int)f, h, c); }
#define NTXT 26
static Txt TXS[NTXT]; static int ntx;
static void say(int x, int y, uint16_t c, const char *fmt, ...) { if (ntx >= NTXT) return; Txt *t = &TXS[ntx++]; t->x = (int16_t)x; t->y = (int16_t)y; t->c = c;
  va_list ap; va_start(ap, fmt); vsnprintf(t->s, sizeof t->s, fmt, ap); va_end(ap);
#ifdef DESK
  if (t->x + 6 * (int)strlen(t->s) - 1 > SW - 2) fprintf(stderr, "WIDE %d: %s\n", (int)strlen(t->s), t->s);
#endif
}
static int text_w(const char *s) { return 6 * (int)strlen(s) - 1; }
static void draw_text(const Txt *t) { if (t->y > band_y0 + TH || t->y + 7 <= band_y0) return;
  for (int i = 0, x = t->x; t->s[i]; i++, x += 6) { const uint8_t *g = GROW[(uint8_t)t->s[i] & 127]; if (!g) continue;
    for (int r = 0; r < 7; r++) { int y = t->y + r; if (y < band_y0 || y >= band_y0 + TH) continue; uint16_t *o = OB + (y - band_y0) * SW;
      for (int b = 0; b < 5; b++) if ((g[r] >> (4 - b)) & 1) { int xx = x + b; if (xx >= 0 && xx < SW) o[xx] = t->c; } } } }

// ================================================================ the arena (one part at a time owns it)
#define ARENA_WORDS 54000
static uint32_t ARENA[ARENA_WORDS];
static uint64_t w_mul;                                       // word products: the work, counted

// ================================================================ big whole numbers, little-endian 32-bit words
static int bn_len(const uint32_t *a, int n) { while (n > 0 && a[n - 1] == 0) n--; return n; }
static int bn_bits(const uint32_t *a, int n) { n = bn_len(a, n); if (!n) return 0; int b = 32 * (n - 1); uint32_t t = a[n - 1]; while (t) { b++; t >>= 1; } return b; }
static void FAST bn_mul_school(uint32_t *o, const uint32_t *a, int na, const uint32_t *b, int nb) {     // o has na + nb words
  memset(o, 0, (size_t)(na + nb) * 4);
  for (int i = 0; i < na; i++) { uint64_t c = 0, ai = a[i]; if (!ai) continue; for (int j = 0; j < nb; j++) { uint64_t t = ai * b[j] + o[i + j] + c; o[i + j] = (uint32_t)t; c = t >> 32; } o[i + nb] = (uint32_t)c; }
  w_mul += (uint64_t)na * nb; }
static void FAST bn_sqr_school(uint32_t *o, const uint32_t *a, int n) {                                  // the cross terms once, doubled, then the squares
  memset(o, 0, (size_t)2 * n * 4);
  for (int i = 0; i < n; i++) { uint64_t c = 0, ai = a[i]; for (int j = i + 1; j < n; j++) { uint64_t t = ai * a[j] + o[i + j] + c; o[i + j] = (uint32_t)t; c = t >> 32; } o[i + n] = (uint32_t)c; }
  uint32_t top = 0; for (int i = 0; i < 2 * n; i++) { uint32_t v = o[i]; o[i] = (v << 1) | top; top = v >> 31; }
  uint64_t c = 0; for (int i = 0; i < n; i++) { uint64_t t = (uint64_t)a[i] * a[i] + o[2 * i] + c; o[2 * i] = (uint32_t)t; t = (t >> 32) + o[2 * i + 1]; o[2 * i + 1] = (uint32_t)t; c = t >> 32; }
  w_mul += (uint64_t)n * (n + 1) / 2; }
static uint32_t add_into(uint32_t *o, const uint32_t *a, int na, const uint32_t *b, int nb) {             // o = a + b (na >= nb), returns the carry
  uint64_t c = 0; for (int i = 0; i < na; i++) { c += (uint64_t)a[i] + (i < nb ? b[i] : 0); o[i] = (uint32_t)c; c >>= 32; } return (uint32_t)c; }
static void sub_in(uint32_t *a, int na, const uint32_t *b, int nb) { int64_t c = 0; for (int i = 0; i < na; i++) { c += (int64_t)a[i] - (i < nb ? b[i] : 0); a[i] = (uint32_t)c; c >>= 32; } }
static void add_in(uint32_t *a, int na, const uint32_t *b, int nb) { uint64_t c = 0; for (int i = 0; i < na; i++) { c += (uint64_t)a[i] + (i < nb ? b[i] : 0); a[i] = (uint32_t)c; c >>= 32; if (i >= nb && !c) break; } }
#define KT 40
// Karatsuba: o (2n words) = a * b, both n words; w is scratch of at least kara_need(n) words
static int kara_need(int n) { return n <= KT ? 0 : 4 * (n - n / 2 + 1) + kara_need(n - n / 2 + 1); }
static void FAST kara(uint32_t *o, const uint32_t *a, const uint32_t *b, int n, uint32_t *w) {
  if (n <= KT) { bn_mul_school(o, a, n, b, n); return; }
  int h = n / 2, m = n - h;                                  // a = a0 + a1 B^h: a0 has h words, a1 has m
  kara(o, a, b, h, w); kara(o + 2 * h, a + h, b + h, m, w);
  uint32_t *sa = w, *sb = w + (m + 1), *z1 = w + 2 * (m + 1);
  sa[m] = add_into(sa, a + h, m, a, h); sb[m] = add_into(sb, b + h, m, b, h);
  kara(z1, sa, sb, m + 1, w + 4 * (m + 1));
  sub_in(z1, 2 * (m + 1), o, 2 * h); sub_in(z1, 2 * (m + 1), o + 2 * h, 2 * m);
  add_in(o + h, 2 * n - h, z1, 2 * (m + 1)); }
static void FAST kara_sqr(uint32_t *o, const uint32_t *a, int n, uint32_t *w) {
  if (n <= KT) { bn_sqr_school(o, a, n); return; }
  int h = n / 2, m = n - h;
  kara_sqr(o, a, h, w); kara_sqr(o + 2 * h, a + h, m, w);
  uint32_t *sa = w, *z1 = w + 2 * (m + 1);
  sa[m] = add_into(sa, a + h, m, a, h);
  kara_sqr(z1, sa, m + 1, w + 4 * (m + 1));
  sub_in(z1, 2 * (m + 1), o, 2 * h); sub_in(z1, 2 * (m + 1), o + 2 * h, 2 * m);
  add_in(o + h, 2 * n - h, z1, 2 * (m + 1)); }
static const uint32_t PR[3] = {2147483647u, 2147483629u, 2147483587u};
static uint32_t bn_mod(const uint32_t *a, int n, uint32_t m) { uint64_t x = 0; for (int i = n - 1; i >= 0; i--) x = ((x << 32) | a[i]) % m; return (uint32_t)x; }
static uint32_t mulmod(uint32_t a, uint32_t b, uint32_t m) { return (uint32_t)((uint64_t)a * b % m); }

// ================================================================ nine digits a pass (Knuth's one-word quotient step, base 10^9 out)
static int plant;
static uint32_t FAST nine(uint32_t *r, const uint32_t *v, int nv) {     // r (nv + 1 words, r < v, top bit of v set): returns floor(r*10^9 / v), leaves the remainder
  // the quotient from the top words first (it can be off by a little either way), then r*10^9 - d*v in ONE pass, then the correction
  uint64_t t1 = (uint64_t)r[nv - 1] * 1000000000u + (((uint64_t)r[nv - 2] * 1000000000u) >> 32), qh = t1 / v[nv - 1]; if (qh > 999999999u) qh = 999999999u;
  uint32_t ca = 0, cm = 0, br = 0, q32 = (uint32_t)qh;      // two unsigned carry chains and a 32-bit borrow: 21 instructions a word on the C3, against 27 for two passes
  for (int i = 0; i < nv; i++) { uint64_t A = (uint64_t)r[i] * 1000000000u + ca, M = (uint64_t)q32 * v[i] + cm; uint32_t al = (uint32_t)A, ml = (uint32_t)M; ca = (uint32_t)(A >> 32); cm = (uint32_t)(M >> 32);
    uint32_t d = al - ml, b1 = al < ml, d2 = d - br, b2 = d < br; r[i] = d2; br = b1 | b2; }
  int64_t hi = (int64_t)ca - (int64_t)cm - (int64_t)br; w_mul += 2 * (uint64_t)nv;
  if (!plant) {
    while (hi < 0) { uint64_t c2 = 0; for (int i = 0; i < nv; i++) { c2 += (uint64_t)r[i] + v[i]; r[i] = (uint32_t)c2; c2 >>= 32; } hi += (int64_t)c2; qh--; w_mul += nv; }
    for (;;) { int ge = hi > 0; if (!hi) { ge = 1; for (int i = nv - 1; i >= 0; i--) if (r[i] != v[i]) { ge = r[i] > v[i]; break; } } if (!ge) break;
      int64_t c3 = 0; for (int i = 0; i < nv; i++) { c3 += (int64_t)r[i] - v[i]; r[i] = (uint32_t)c3; c3 >>= 32; } hi += c3; qh++; w_mul += nv; } }
  r[nv] = (uint32_t)hi; return (uint32_t)qh; }
static uint32_t FAST one_digit(uint32_t *r, const uint32_t *v, int nv) {   // the first way (MISERU's): r = r*10, then take v away until it cannot
  uint64_t c = 0; for (int i = 0; i <= nv; i++) { uint64_t t = (uint64_t)r[i] * 10u + c; r[i] = (uint32_t)t; c = t >> 32; } w_mul += nv;
  uint32_t d = 0;
  for (;;) { int ge = 1; if (r[nv]) ge = 1; else { for (int i = nv - 1; i >= 0; i--) if (r[i] != v[i]) { ge = r[i] > v[i]; break; } } w_mul += nv / 4 + 1;
    if (!ge) break; sub_in(r, nv + 1, v, nv); w_mul += nv; d++; }
  return d; }
static int norm_shift(const uint32_t *v, int nv) { uint32_t t = v[nv - 1]; int s = 0; while (!(t & 0x80000000u)) { t <<= 1; s++; } return s; }
static void shl_bits(uint32_t *a, int n, int s) { if (!s) return; for (int i = n - 1; i > 0; i--) a[i] = (a[i] << s) | (a[i - 1] >> (32 - s)); a[0] <<= s; }

// ================================================================ the wall of digits (the last 1,540 out), and the stream's books
#define WCOLS 70
#define WROWS 22
#define WALL (WCOLS * WROWS)
static uint8_t wall[WALL]; static uint32_t wall_n, wall_base;   // wall holds digits wall_base+1 .. wall_base+wall_n
static uint32_t dig_hash, dig_count; static char dig_tail[48]; static char dig_at[3][48]; static const uint32_t AT[3] = {1000, 100000, 300000};
static void wall_reset(void) { wall_n = 0; wall_base = 0; }
static void wall_push(uint8_t d) { if (wall_n == WALL) { memmove(wall, wall + WCOLS, WALL - WCOLS); wall_n -= WCOLS; wall_base += WCOLS; } wall[wall_n++] = d; }
static void digit_out(uint8_t d) { dig_count++; dig_hash = (dig_hash ^ (uint32_t)(d + '0')) * 16777619u; wall_push(d);
  memmove(dig_tail, dig_tail + 1, 39); dig_tail[39] = (char)('0' + d); dig_tail[40] = 0;
  for (int k = 0; k < 3; k++) if (dig_count > AT[k] && dig_count <= AT[k] + 40) { dig_at[k][dig_count - AT[k] - 1] = (char)('0' + d); dig_at[k][dig_count - AT[k]] = 0; } }
static void stream_reset(void) { dig_hash = 2166136261u; dig_count = 0; memset(dig_tail, '0', 40); dig_tail[40] = 0; for (int k = 0; k < 3; k++) dig_at[k][0] = 0; wall_reset(); }

// ================================================================ the show
enum { PH_INTRO, PH_STEPS, PH_STREAM, PH_E, PH_DONE, NPH };
static int phase, ph_t, held, ghost = 1; static uint32_t frame_n;
static int lamp[4];
// --- root 2
#define STEPS 19
#define ROOT_CHUNKS 44445                                   // 400,005 digits
static uint32_t *P, *Q; static int nP, nQ, r_step, r_exact_checked, r_norm_ok, r_mod_ok, r_kara, r_sure_bits; static uint64_t r_mul_step, r_plain_step, r_mul_total_steps;
static int intro_digits_ok; static char ROOT60[64]; static char root_tail[48]; static uint32_t root_hash; static char root_at[3][48], root_tail_all[48]; static uint64_t r_three;
static uint32_t *R0, *V; static int nV; static uint32_t chunks_done; static uint32_t m_r0[3], m_v[3], m_D[3], m_P10[3]; static int conv_ok, agree_ok;
static uint8_t preview[WALL]; static int preview_n; static uint64_t conv_mul, steps_mul; static uint32_t race_one, race_nine;   // the boot race: work for 900 digits each way
static uint32_t sure_digits(int qbits) { int64_t s = (int64_t)2 * (qbits - 1) * 30103 / 100000 - 1; return s < 1 ? 1 : (uint32_t)s; }
// --- e
#define E_DIGITS 50000
#define E_GUARD 12
static uint16_t *EA; static uint32_t *ELF; static int eN, eUse, e_guard_ok, e_bound_ok; static uint32_t e_out; static char e_guard[16];

static void root_preview(void);
static void root_layout(int n, uint32_t **p, uint32_t **q) { *p = ARENA + 2 * n + 8; *q = ARENA + 3 * n + 16; }
// One step of the rule on (P, Q). P' = 2P^2 - 1 and Q' = 2PQ = (P+Q)^2 - P^2 - Q^2 = (P+Q)^2 - P^2 - (P^2 - 1)/2: two squarings, no multiply.
// Step 1 uses the full p*p + 2*q*q, since 1/1 has p*p - 2*q*q = -1. Where Karatsuba's scratch fits, a step is done at once; beyond, the
// schoolbook squarings go a few rows a frame (sq_*), so the glass keeps moving.
static int st_n, st_k, st_state; static uint32_t *st_NQ, *st_NP, *st_T; static uint64_t st_w0;
static uint32_t *sq_o; static const uint32_t *sq_a; static int sq_n, sq_i;
static void sq_begin(uint32_t *o, const uint32_t *a, int n) { sq_o = o; sq_a = a; sq_n = n; sq_i = 0; memset(o, 0, (size_t)2 * n * 4); }
static int FAST sq_run(uint64_t budget) {                    // returns 1 when the square is whole
  uint64_t used = 0; uint32_t *o = sq_o; const uint32_t *a = sq_a; int n = sq_n;
  while (sq_i < n && used < budget) { int i = sq_i++; uint64_t c = 0, ai = a[i]; for (int j = i + 1; j < n; j++) { uint64_t t = ai * a[j] + o[i + j] + c; o[i + j] = (uint32_t)t; c = t >> 32; } o[i + n] = (uint32_t)c; used += (uint64_t)(n - 1 - i); }
  w_mul += used; if (sq_i < n) return 0;
  uint32_t top = 0; for (int i = 0; i < 2 * n; i++) { uint32_t v = o[i]; o[i] = (v << 1) | top; top = v >> 31; }
  uint64_t c = 0; for (int i = 0; i < n; i++) { uint64_t t = (uint64_t)a[i] * a[i] + o[2 * i] + c; o[2 * i] = (uint32_t)t; t = (t >> 32) + o[2 * i + 1]; o[2 * i + 1] = (uint32_t)t; c = t >> 32; }
  w_mul += (uint64_t)n; return 1; }
static int st_rows_total, st_rows_done;
static void root_finish(void);
static void root_step_begin(void) {                          // sets up a step; returns with st_state 1 (squaring T), or the step done
  int n = nP > nQ ? nP : nQ; st_n = n; st_w0 = w_mul;
  st_NQ = ARENA; st_NP = ARENA + 3 * n + 16; uint32_t *W = ARENA + 5 * n + 24;
  for (int i = nP; i < n; i++) P[i] = 0; for (int i = nQ; i <= n; i++) Q[i] = 0;
  if (r_step == 0) { memset(st_NQ, 0, 6 * 4); memset(st_NP, 0, 6 * 4); st_NQ[0] = 2; st_NP[0] = 3; st_k = 0; root_finish(); return; }   // 1/1 -> 3/2 by the full rule
  Q[n] = add_into(Q, Q, n, P, n); st_T = Q;                  // T = P + Q, where Q was (Q itself is no longer needed)
  int need_w = kara_need(n + 1); st_k = n + 1 > KT && 5 * n + 24 + need_w + 8 <= ARENA_WORDS;
  if (st_k) { kara_sqr(st_NQ, st_T, n + 1, W); kara_sqr(st_NP, P, n, W); root_finish(); return; }
  if (n < 2000) { bn_sqr_school(st_NQ, st_T, n + 1); bn_sqr_school(st_NP, P, n); root_finish(); return; }
  sq_begin(st_NQ, st_T, n + 1); st_state = 1; st_rows_total = 2 * n + 1; st_rows_done = 0; }
static void root_step_run(void) {                            // a frame's share of a big step
  if (st_state == 1) { int was = sq_i; if (sq_run(1200000)) { st_state = 2; st_rows_done += st_n + 1 - was; sq_begin(st_NP, P, st_n); } else st_rows_done += sq_i - was; }
  else if (st_state == 2) { int was = sq_i; int done = sq_run(1200000); st_rows_done += sq_i - was; if (done) { st_state = 0; root_finish(); } } }
static void root_finish(void) {
  int n = st_n; uint32_t *NQ = st_NQ, *NP = st_NP;
  if (r_step > 0) {                                          // Q' = S - P^2 - (P^2 >> 1)   (P^2 is odd, so (P^2 - 1)/2 = P^2 >> 1)
    NQ[2 * n + 2] = 0; NP[2 * n] = 0; NP[2 * n + 1] = 0;
    sub_in(NQ, 2 * n + 3, NP, 2 * n);
    int64_t c = 0; for (int i = 0; i < 2 * n + 3; i++) { uint32_t h = i < 2 * n ? ((NP[i] >> 1) | (i + 1 < 2 * n ? NP[i + 1] << 31 : 0)) : 0; c += (int64_t)NQ[i] - h; NQ[i] = (uint32_t)c; c >>= 32; }
    shl_bits(NP, 2 * n + 1, 1); int64_t d = -1; for (int i = 0; d && i < 2 * n + 1; i++) { d += NP[i]; NP[i] = (uint32_t)d; d >>= 32; } }   // P' = 2P^2 - 1
  r_kara = st_k; r_mul_step = w_mul - st_w0; r_plain_step = (uint64_t)n * n + (uint64_t)n * (n + 1) / 2; r_three = 3 * (uint64_t)n * n; steps_mul += r_mul_step;
  int m = bn_len(NP, 2 * n + 2), mq = bn_len(NQ, 2 * n + 3), mm = m > mq ? m : mq;
  if (r_step + 1 == STEPS) { P = NP; Q = NQ; }                 // the last step stays where it is: the stream works in place
  else { uint32_t *np2, *nq2; root_layout(mm, &np2, &nq2);
    if (mm < 200) { static uint32_t tp[440], tq[440]; memcpy(tp, NP, (size_t)m * 4); memcpy(tq, NQ, (size_t)mq * 4); memcpy(np2, tp, (size_t)m * 4); memcpy(nq2, tq, (size_t)mq * 4); }
    else { memmove(nq2, NQ, (size_t)mq * 4); memmove(np2, NP, (size_t)m * 4); }
    P = np2; Q = nq2; }
  nP = m; nQ = mq; r_step++;
  r_sure_bits = bn_bits(Q, nQ);
  r_mod_ok = 1; for (int k = 0; k < 3; k++) { uint32_t pm = bn_mod(P, nP, PR[k]), qm = bn_mod(Q, nQ, PR[k]); uint32_t l = mulmod(pm, pm, PR[k]), rr = (uint32_t)(((uint64_t)2 * mulmod(qm, qm, PR[k]) + 1) % PR[k]); if (l != rr) r_mod_ok = 0; }
  int nn = nP > nQ ? nP : nQ; uint32_t *A = ARENA + 4 * nn + 24, *B = A + 2 * nn + 4;
  r_exact_checked = 0;
  if (r_step <= 16 && 4 * nn + 24 + 4 * nn + 8 <= ARENA_WORDS) { for (int i = nP; i < nn; i++) P[i] = 0; for (int i = nQ; i < nn; i++) Q[i] = 0;
    uint64_t w1 = w_mul; bn_sqr_school(A, P, nn); bn_sqr_school(B, Q, nn); shl_bits(B, 2 * nn, 1); { static const uint32_t ONE[1] = {1}; add_in(B, 2 * nn, ONE, 1); }
    r_norm_ok = memcmp(A, B, (size_t)2 * nn * 4) == 0; r_exact_checked = 1; w_mul = w1; } else r_norm_ok = r_mod_ok;
  if (r_step < STEPS) root_preview(); }
static void root_step(void) { root_step_begin(); while (st_state) root_step_run(); }
// digits of P/Q after the point: R = (P - Q) and V = Q, both shifted until V's top bit is set
static void root_prepare(uint32_t *r, uint32_t *v, int *nv) {
  int n = nQ; memcpy(v, Q, (size_t)n * 4); memcpy(r, P, (size_t)nP * 4); for (int i = nP; i <= n + 1; i++) r[i] = 0;
  sub_in(r, n + 2, v, n); int s = norm_shift(v, n); shl_bits(v, n, s); shl_bits(r, n + 1, s); r[n + 1] = 0; *nv = n; }
static void root_preview(void) {                            // the first 1,540 digits of this step's P/Q, onto the wall
  int n = nQ; uint32_t *r = ARENA + 4 * n + 32, *v = r + n + 4; if (6 * n + 40 > ARENA_WORDS) { return; }
  int nv; root_prepare(r, v, &nv); uint64_t w0 = w_mul;
  uint32_t sure = sure_digits(r_sure_bits); if (sure > WALL) sure = WALL;
  wall_reset(); int got = 0;
  while (got < (int)sure) { uint32_t d = nine(r, v, nv); char t[10]; for (int k = 8; k >= 0; k--) { t[k] = (char)('0' + d % 10); d /= 10; }
    for (int k = 0; k < 9 && got < (int)sure; k++, got++) { wall_push((uint8_t)(t[k] - '0')); preview[got] = (uint8_t)(t[k] - '0'); } }
  preview_n = got; w_mul = w0; }
static void root_begin_stream(void) {
  int n = nQ; R0 = P; V = Q;                                // in place: P becomes the remainder, Q the divisor
  memmove(ARENA, Q, (size_t)n * 4); V = ARENA;                // Q' to the front, then the remainder P - Q where P was
  for (int i = nP; i <= n + 1; i++) P[i] = 0;
  sub_in(P, n + 2, V, n); int s = norm_shift(V, n); shl_bits(V, n, s); shl_bits(P, n + 1, s); P[n + 1] = 0; R0 = P; nV = n;
  for (int k = 0; k < 3; k++) { m_r0[k] = bn_mod(R0, n + 1, PR[k]); m_v[k] = bn_mod(V, n, PR[k]); m_D[k] = 0; m_P10[k] = 1; }
  chunks_done = 0; stream_reset(); conv_ok = -1; agree_ok = 1; conv_mul = 0; }
static void root_chunks(int k) {
  uint64_t w0 = w_mul;
  for (int j = 0; j < k && chunks_done < ROOT_CHUNKS; j++) { uint32_t d = nine(R0, V, nV); chunks_done++;
    for (int i = 0; i < 3; i++) { m_D[i] = (uint32_t)(((uint64_t)m_D[i] * 1000000000u + d) % PR[i]); m_P10[i] = mulmod(m_P10[i], 1000000000u, PR[i]); }
    char t[10]; for (int q = 8; q >= 0; q--) { t[q] = (char)('0' + d % 10); d /= 10; }
    for (int q = 0; q < 9; q++) { uint8_t v = (uint8_t)(t[q] - '0'); if (dig_count < (uint32_t)preview_n && preview[dig_count] != v) agree_ok = 0; digit_out(v); } }
  conv_mul += w_mul - w0;
  if (chunks_done == ROOT_CHUNKS && conv_ok < 0) { conv_ok = 1;      // r0 * 10^N = V * D + R, modulo three primes
    for (int i = 0; i < 3; i++) { uint32_t rm = bn_mod(R0, nV + 1, PR[i]); uint32_t l = mulmod(m_r0[i], m_P10[i], PR[i]); uint32_t rr = (uint32_t)(((uint64_t)mulmod(m_v[i], m_D[i], PR[i]) + rm) % PR[i]); if (l != rr) conv_ok = 0; } } }
// the boot race: 900 digits of the step-12 P/Q, one digit a pass against nine a pass, by words touched
static void boot_race(void) {
  uint32_t *r = ARENA + 4 * 200, *v = r + 300; int nv;
  root_prepare(r, v, &nv); uint64_t w0 = w_mul; for (int i = 0; i < 900; i++) one_digit(r, v, nv); race_one = (uint32_t)(w_mul - w0);
  root_prepare(r, v, &nv); w0 = w_mul; for (int i = 0; i < 100; i++) nine(r, v, nv); race_nine = (uint32_t)(w_mul - w0); }
static void root_restart(void) { st_state = 0; P = ARENA + 64; Q = ARENA + 128; P[0] = 1; Q[0] = 1; nP = nQ = 1; r_step = 0; steps_mul = 0; }

// ---------------------------------------------------------------- e by its rule: (2; 1, 1, 1, ...) in base 1/2, 1/3, 1/4, ..., changed to base ten 4 digits a pass
static void e_begin(void) {
  ELF = ARENA; EA = (uint16_t *)(ARENA + 20000);
  uint32_t need = (uint32_t)(E_DIGITS + E_GUARD + 4) * 3322 / 1000 * 16;   // log2(10^(N+guard)) in sixteenths, rounded up enough
  uint32_t acc = 0; int n = 1; ELF[0] = ELF[1] = 0;
  while (acc < need + 16 * 8) { n++; acc += (uint32_t)lg16((uint32_t)n); ELF[n] = acc; }   // ELF[n] <= 16 log2(n!): so n!*n > 10^(N+guard) holds where it says
  eN = n; eUse = n; for (int i = 2; i <= n; i++) EA[i] = 1; e_out = 0; stream_reset(); e_bound_ok = 1; e_guard_ok = -1; }
static int e_pass(void) {                                    // 4 digits; returns 0 when done
  if (e_out >= E_DIGITS + E_GUARD) return 0;
  uint32_t rem = E_DIGITS + E_GUARD - e_out; uint32_t need = rem * 3322 / 1000 * 16 + 16 * 8;
  while (eUse > 3 && ELF[eUse - 1] >= need) eUse--;          // terms the remaining digits no longer need are dropped
  uint32_t c = 0;
  for (int i = eUse; i >= 2; i--) { uint32_t x = (uint32_t)EA[i] * 10000u + c; EA[i] = (uint16_t)(x % (uint32_t)i); c = x / (uint32_t)i; }
  w_mul += (uint64_t)eUse;
  char t[4]; for (int k = 3; k >= 0; k--) { t[k] = (char)('0' + c % 10); c /= 10; }
  for (int k = 0; k < 4; k++) { if (e_out < E_DIGITS) digit_out((uint8_t)(t[k] - '0')); else if (e_out - E_DIGITS < E_GUARD) { e_guard[e_out - E_DIGITS] = t[k]; e_guard[e_out - E_DIGITS + 1] = 0; } e_out++; }
  if (e_out >= E_DIGITS + E_GUARD) { int nines = 0; for (int k = 0; k < 10; k++) if (e_guard[k] == '9') nines++; e_guard_ok = nines < 10; }
  return 1; }

// ---------------------------------------------------------------- float and double, read exactly from their bits
static void exact_binary(char *o, uint64_t mant, int frac_bits, int maxd) {   // mant / 2^frac_bits, all its decimal digits (they end)
  uint64_t ip = mant >> frac_bits, f = mant & (((uint64_t)1 << frac_bits) - 1); int k = snprintf(o, 8, "%lu.", (unsigned long)ip);
  while (f && k < maxd) { f *= 10; o[k++] = (char)('0' + (f >> frac_bits)); f &= ((uint64_t)1 << frac_bits) - 1; } o[k] = 0; }
static char F_R2[40], D_R2[64], F_E[40], D_E[64]; static int fr2_ok, dr2_ok, fe_ok, de_ok;
static int agree_n(const char *a, const char *b) { int n = 0; while (a[n] && b[n] && a[n] == b[n]) n++; return n; }
static char E60[64];
static void grow_numbers(void) {
  exact_binary(F_R2, 0xB504F3ull, 23, 34); exact_binary(D_R2, 0x16A09E667F3BCDull, 52, 58);
  exact_binary(F_E, 0xADF854ull, 22, 34); exact_binary(D_E, 0x15BF0A8B145769ull, 51, 58); }

// ================================================================ the glass, part by part
static void wall_band(uint16_t newest) {
  for (int y = band_y0; y < band_y0 + TH; y++) { if (y < 13 || y >= 13 + WROWS * 7) continue; int r = (y - 13) / 7, sub = (y - 13) % 7; if (sub >= 5) continue;
    uint16_t *o = OB + (y - band_y0) * SW; int last_row = wall_n ? (int)(wall_n - 1) / WCOLS : -1;
    for (int c = 0; c < WCOLS; c++) { uint32_t k = (uint32_t)r * WCOLS + c; if (k >= wall_n) break; uint8_t d = wall[k], g = TINY[d][sub]; uint16_t col = r == last_row ? newest : C_DIG[d];
      int x = 11 + c * 4 + (c / 10) * 3; if (g & 4) o[x] = col; if (g & 2) o[x + 1] = col; if (g & 1) o[x + 2] = col; } } }
static void strip_band(void) {
  rect(0, 228, SW, 12, C_DEEP);
  for (int i = 0; i < NPH; i++) rect(6 + i * 14, 231, 10, 6, i == phase ? C_LIME : C_DIM);
  if (plant) rect(80, 231, 6, 6, C_BAD); if (held) rect(92, 231, 6, 6, C_WHITE);
  for (int i = 0; i < 4; i++) { if (lamp[i] < 0) continue; uint16_t c = lamp[i] == 1 ? C_OK : lamp[i] == 0 ? C_BAD : C_DIM; rect(SW - 16 - (3 - i) * 16, 230, 12, 8, c); } }
#define LY(i) (172 + 9 * (i))
static void compose(void) {
  ntx = 0; for (int i = 0; i < 4; i++) lamp[i] = -1;
  if (phase == PH_INTRO) {
    say(4, 2, C_LIME, "KAGIRI: HOW FAR A RULE REACHES ON THIS CHIP");
    say(4, 26, C_INK, "ROOT 2 IS NOT ITS DIGITS. IT IS A RULE:");
    say(4, 38, C_LIME, "  X -> (X + 2/X)/2, RUN ON WHOLE NUMBERS P/Q,");
    say(4, 50, C_INK, "AND A BOUND THAT SAYS HOW MANY DIGITS ARE SURE.");
    int a = agree_n(F_R2, ROOT60), b = agree_n(D_R2, ROOT60);
    say(4, 74, C_SOFT, "FLOAT"); say(46, 74, C_FL, "%.*s", a, F_R2); say(46 + 6 * a, 74, C_BAD, "%s", F_R2 + a);
    say(4, 84, C_SOFT, "DOUBLE"); say(46, 84, C_FL, "%.*s", b, D_R2); say(46 + 6 * b, 84, C_BAD, "%.*s", 44 - b, D_R2 + b);
    say(4, 94, C_SOFT, "RULE"); say(46, 94, C_EX, "%.44s", ROOT60);
    say(4, 110, C_SOFT, "A FLOAT HOLDS %d RIGHT DIGITS, A DOUBLE %d.", a - 2 + 1, b - 2 + 1);
    say(4, 126, C_INK, "IN ITS OWN ALPHABET ROOT 2 = [1; 2, 2, 2, 2, ...]");
    say(4, 136, C_INK, "AND E = (2; 1, 1, 1, ...) IN BASE 1/2, 1/3, 1/4...");
    say(4, 146, C_LIME, "THEIR DIGITS ARE A CHANGE OF BASE INTO TEN.");
    say(4, LY(0), C_SOFT, "THE CHIP: ESP32-C3, 160 MHZ, NO FLOAT UNIT,");
    say(4, LY(1), C_SOFT, "400 KB OF MEMORY. HOW FAR DOES THE RULE REACH?");
    say(4, LY(3), C_INK, "EVERY NUMBER BELOW IS COUNTED ON THE CHIP.");
    lamp[0] = intro_digits_ok; }
  else if (phase == PH_STEPS) {
    say(4, 2, C_LIME, "ROOT 2: STEP %d OF %d   P/Q = 1.", r_step, STEPS);
    say(4, LY(0), C_INK, "P' = 2*P*P - 1    Q' = (P+Q)^2 - P*P - (P*P-1)/2");
    say(4, LY(1), C_SOFT, "P: %s BITS   Q: %s BITS", C1((uint64_t)bn_bits(P, nP)), C1((uint64_t)r_sure_bits));
    say(4, LY(2), r_norm_ok ? C_OK : C_BAD, "P*P - 2*Q*Q = 1  %s", r_exact_checked ? "(CHECKED EXACTLY)" : "(MOD 3 PRIMES; ALGEBRA FORCES IT)");
    say(4, LY(3), C_INK, "SO 0 < P/Q - ROOT 2 < 1/(2*Q*Q): %s SURE DIGITS", C1(sure_digits(r_sure_bits)));
    if (st_state) { say(4, LY(4), C_LIME, "SQUARING %s: ROW %s OF %s", st_state == 1 ? "(P+Q)" : "P", C1((uint64_t)st_rows_done), C1((uint64_t)st_rows_total)); say(4, LY(5), C_SOFT, "SCHOOLBOOK: KARATSUBA'S SCRATCH WOULD NOT FIT"); }
    else { say(4, LY(4), C_SOFT, "TWO SQUARINGS, %s WORD MULTIPLIES (%s)", MEGA(r_mul_step), r_kara ? "KARATSUBA" : "SCHOOLBOOK");
      say(4, LY(5), C_SOFT, "(SCHOOLBOOK P*P+2*Q*Q, 2*P*Q: %s)", MEGA(r_three)); }
    lamp[0] = r_norm_ok; lamp[1] = r_mod_ok; }
  else if (phase == PH_STREAM) {
    say(4, 2, C_LIME, "ROOT 2 = 1.   DIGITS %s TO %s", C1(wall_base + 1), C1(wall_base + wall_n));
    say(4, LY(0), C_INK, "NINE A PASS: R = R*10^9; D = R/Q; R = R - D*Q");
    say(4, LY(1), C_SOFT, "Q: %s BITS, FIXED; R < Q ALWAYS", C1((uint64_t)r_sure_bits));
    say(4, LY(2), C_INK, "%s OF %s DIGITS (SURE TO %s)", C1(dig_count), C1((uint64_t)ROOT_CHUNKS * 9), C1(sure_digits(r_sure_bits)));
    say(4, LY(3), C_SOFT, "ONE DIGIT A PASS: %d.%dX THE WORK (RACED AT BOOT)", race_one / (race_nine ? race_nine : 1), race_one * 10 / (race_nine ? race_nine : 1) % 10);
    say(4, LY(4), C_SOFT, "BASE TEN: %s WORD OPS. ROOT 2 ITSELF: %s", MEGA(conv_mul), MEGA(steps_mul));
    if (conv_ok < 0) say(4, LY(5), C_DIM, "AT THE END: R0*10^N = Q*D + R, MOD 3 PRIMES");
    else say(4, LY(5), conv_ok ? C_OK : C_BAD, "R0*10^N = Q*D + R MOD 3 PRIMES: %s", conv_ok ? "HOLDS" : "FAILS");
    lamp[0] = r_norm_ok; lamp[1] = agree_ok; lamp[2] = conv_ok < 0 ? 2 : conv_ok; }
  else if (phase == PH_E) {
    say(4, 2, C_LIME, "E = 2.   DIGITS %s TO %s", C1(wall_base + 1), C1(wall_base + wall_n));
    say(4, LY(0), C_INK, "E = 2 + 1/2! + 1/3! + ...  TAIL AFTER N < 1/(N!*N)");
    say(4, LY(1), C_SOFT, "N = %s TERMS: N!*N > 10^%s", C1((uint64_t)eN), C1((uint64_t)E_DIGITS + E_GUARD));
    say(4, LY(2), C_INK, "PASS: X = A*10^4 + C; A = X MOD I; C = X/I");
    say(4, LY(3), C_SOFT, "TERMS IN USE %s: THE REST NO DIGIT LEFT NEEDS", C1((uint64_t)eUse));
    { int a = agree_n(F_E, E60), b = agree_n(D_E, E60); say(4, LY(4), C_SOFT, "FLOAT %.*s (%d)  DOUBLE %.*s (%d)", a, F_E, a - 1, b, D_E, b - 1); }
    if (e_guard_ok < 0) say(4, LY(5), C_INK, "%s OF %s DIGITS", C1(dig_count), C1((uint64_t)E_DIGITS));
    else say(4, LY(5), e_guard_ok ? C_OK : C_BAD, "GUARD %.10s: %s", e_guard, e_guard_ok ? "NOT ALL 9S, SO EVERY DIGIT IS SURE" : "ALL 9S: NEED MORE");
    lamp[0] = e_bound_ok; lamp[1] = e_guard_ok < 0 ? 2 : e_guard_ok; }
  else {
    say(4, 2, C_LIME, "WHAT ONE SMALL CHIP REACHED, EVERY DIGIT SURE");
    say(4, 26, C_EX, "ROOT 2: %s DIGITS", C1((uint64_t)ROOT_CHUNKS * 9));
    say(4, 36, C_SOFT, "  PROOF: P*P - 2*Q*Q = 1, Q OF %s BITS", C1((uint64_t)r_sure_bits));
    say(4, 46, C_SOFT, "  LAST: ...%.30s", root_tail);
    say(4, 62, C_EX, "E: %s DIGITS", C1((uint64_t)E_DIGITS));
    say(4, 72, C_SOFT, "  PROOF: %s TERMS, TAIL < 1/(N!*N)", C1((uint64_t)eN));
    say(4, 82, C_SOFT, "  LAST: ...%.30s", dig_tail + 10);
    say(4, 98, C_FL, "A FLOAT: 8 DIGITS. A DOUBLE: 16.");
    say(4, 114, C_INK, "THE NUMBER WAS NEVER ITS DIGITS:");
    say(4, 124, C_INK, "THE RULE REACHES AS FAR AS THE MEMORY ALLOWS,");
    say(4, 134, C_INK, "AND BASE TEN IS WHERE MOST OF THE WORK WENT.");
    say(4, 150, C_SOFT, "ROOT 2: %s WORD OPS TO THE NUMBER,", MEGA(steps_mul));
    say(4, 160, C_SOFT, "        %s MORE TO SAY IT IN BASE TEN.", MEGA(conv_mul));
    lamp[0] = r_norm_ok; lamp[1] = conv_ok; lamp[2] = e_guard_ok; }
}

static void save_root_books(void);
// ---------------------------------------------------------------- the parts
#define HOLD_STEP 14
static void phase_begin(int p) { phase = p; ph_t = 0;
  if (p == PH_INTRO) { wall_reset(); }
  if (p == PH_STEPS) { root_restart(); wall_reset(); }
  if (p == PH_STREAM) { root_begin_stream(); }
  if (p == PH_E) { e_begin(); } }
static uint32_t part_t0; static int e_hold;
static void phase_frame(void) {
  if (phase == PH_INTRO) { if (ph_t >= 150) phase_begin(PH_STEPS); }
  else if (phase == PH_STEPS) { if (st_state) { root_step_run(); ph_t = 2; } else if (ph_t % HOLD_STEP == 1) { if (r_step < STEPS) root_step_begin(); else phase_begin(PH_STREAM); } }
  else if (phase == PH_STREAM) { if (chunks_done < ROOT_CHUNKS) { root_chunks(40); if (chunks_done == ROOT_CHUNKS) { memcpy(root_tail, dig_tail + 10, 31); save_root_books(); e_hold = 0; } } else if (++e_hold > 150) { phase_begin(PH_E); return; } }
  else if (phase == PH_E) { if (e_out < E_DIGITS + E_GUARD) { for (int k = 0; k < 10; k++) e_pass(); e_hold = 0; } else if (++e_hold > 150) { phase_begin(PH_DONE); return; } }
  else if (phase == PH_DONE) { if (ph_t >= 240) { root_tail[0] = 0; phase_begin(PH_INTRO); return; } }
  ph_t++; }

// ---------------------------------------------------------------- hands (board only)
#ifdef ON_BOARD
static int pa, pb, pc, pp;
static void hands(void) { int a = !digitalRead(PIN_A), b = !digitalRead(PIN_B), c = !digitalRead(PIN_C), p = !digitalRead(PIN_JSW);
  if (a && !pa) { ghost = 0; int nx = phase == PH_STEPS ? PH_STREAM : (phase + 1) % NPH; if (nx == PH_STREAM && r_step < STEPS) { while (r_step < STEPS) root_step(); } root_tail[0] = 0; phase_begin(nx); }
  if (b && !pb) { plant = !plant; }
  if (c && !pc) held = !held;
  if (p && !pp) { root_tail[0] = 0; phase_begin(PH_INTRO); }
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
static void band(void) {
  for (int k = 0; k < SW * TH; k++) OB[k] = C_GROUND;
  if (phase == PH_STEPS || phase == PH_STREAM || phase == PH_E) wall_band(C_LIME);
  if (phase == PH_STREAM) meter(4, 168, 312, 2, chunks_done, ROOT_CHUNKS, C_EX);
  if (phase == PH_E) meter(4, 168, 312, 2, e_out, E_DIGITS + E_GUARD, C_EX);
  if (phase == PH_STEPS) { meter(4, 168, 312, 2, (uint64_t)r_step, STEPS, C_LIME); if (st_state) meter(4, 165, 312, 2, (uint64_t)st_rows_done, (uint64_t)st_rows_total, C_EX); }
  for (int i = 0; i < ntx; i++) draw_text(&TXS[i]);
  if (band_y0 + TH > 228) strip_band(); }
void frame(void) {
  uint32_t c0 = cyc(); f_bytes = 0; f_tiles = 0;
#ifdef ON_BOARD
  hands();
#endif
  int was = phase;
  if (!held) phase_frame();
#ifdef ON_BOARD
  if (phase != was) { uint32_t now = micros(); Serial.printf("KAGIRI REAL part %d took %u ms\n", was, (unsigned)((now - part_t0) / 1000)); part_t0 = now; }
#else
  (void)was;
#endif
  compose();
  uint32_t c1 = cyc(); wire_print = 0x811c9dc5u;
  for (int b = 0; b < NTY; b++) { band_y0 = b * TH; int s = (int)(slot_n++ & 1); OB = RB[s]; m_wait(s); band(); send_band(b, OB); m_fence(s); }
  uint32_t c2 = cyc(); c_world = c1 - c0; c_draw = c2 - c1; frame_n++; }
static uint32_t glass_print(void) { return wire_print; }
static void say_line(char *b, int n) { snprintf(b, n, "phase %d t %d step %d digits %lu lamps %d %d %d %d", phase, ph_t, r_step, (unsigned long)dig_count, lamp[0], lamp[1], lamp[2], lamp[3]); }
static char books_line[400];
static void make_books(void) {
  snprintf(books_line, sizeof books_line, "BOOKS root2 %lu hash %08lx at1000 %s at100000 %s at300000 %s tail %s norm %d conv %d agree %d | e %lu hash %08lx tail %s guard %s ok %d | race %lu %lu",
    (unsigned long)((uint64_t)ROOT_CHUNKS * 9), (unsigned long)root_hash, root_at[0], root_at[1], root_at[2], root_tail_all, r_norm_ok, conv_ok, agree_ok,
    (unsigned long)dig_count, (unsigned long)dig_hash, dig_tail, e_guard, e_guard_ok, (unsigned long)race_one, (unsigned long)race_nine); }
static void save_root_books(void) { root_hash = dig_hash; for (int k = 0; k < 3; k++) memcpy(root_at[k], dig_at[k], 48); memcpy(root_tail_all, dig_tail, 48); }
#ifdef DESK
static uint32_t desk_expected_print(void) { uint32_t h = 0x811c9dc5u;
  for (int b = 0; b < NTY; b++) for (int k = 0; k < SW * TH; k++) { uint16_t v = SHOWN[b][k]; v = (uint16_t)((v >> 8) | (v << 8)); h = (h ^ (v & 255)) * 0x01000193u; h = (h ^ (v >> 8)) * 0x01000193u; } return h; }
static void desk_line(void) { char b[160]; say_line(b, sizeof b); printf("%s", b); }
static void desk_books(void) { make_books(); printf("%s\n", books_line); }
#endif
// at boot: the first 60 digits of each by its own rule (for the intro), and the race
static void boot_numbers(void) {
  root_restart(); for (int s = 0; s < 12; s++) root_step(); boot_race();
  root_restart(); for (int s = 0; s < 8; s++) root_step();
  { uint32_t *r = ARENA + 4096, *v = r + 512; int nv; root_prepare(r, v, &nv); int k = 2; ROOT60[0] = '1'; ROOT60[1] = '.';
    while (k < 62) { uint32_t d = nine(r, v, nv); char t[10]; for (int q = 8; q >= 0; q--) { t[q] = (char)('0' + d % 10); d /= 10; } for (int q = 0; q < 9 && k < 62; q++) ROOT60[k++] = t[q]; } ROOT60[k] = 0; }
  { uint16_t a[60]; for (int i = 2; i < 60; i++) a[i] = 1; int k = 2; E60[0] = '2'; E60[1] = '.';
    while (k < 62) { uint32_t c = 0; for (int i = 59; i >= 2; i--) { uint32_t x = (uint32_t)a[i] * 10u + c; a[i] = (uint16_t)(x % (uint32_t)i); c = x / (uint32_t)i; } E60[k++] = (char)('0' + c); } E60[k] = 0; }
  intro_digits_ok = 1; w_mul = 0; }
void setup(void) {
#if !defined(DESK) && FRAMES > 0
  Serial0.begin(921600);
#elif defined(ON_BOARD)
  Serial.begin(115200); delay(300);
#endif
#ifdef KAGIRI_PLANT
  plant = 1;
#endif
  STAGE("KAGIRI 1 boot\n");
  for (int i = 0; i < 2; i++) RB[i] = (uint16_t *)HEAP_DMA(SW * TH * 2);
  grow_colours(); grow_face(); grow_numbers();
  { int p0 = plant; plant = 0; boot_numbers(); plant = p0; }
  STAGE("ROOT60 %s\nE60 %s\nRACE one-digit %u nine-digit %u\n", ROOT60, E60, (unsigned)race_one, (unsigned)race_nine);
#ifdef ON_BOARD
  pinMode(PIN_A, INPUT_PULLUP); pinMode(PIN_B, INPUT_PULLUP); pinMode(PIN_C, INPUT_PULLUP); pinMode(PIN_JSW, INPUT_PULLUP); part_t0 = micros();
#endif
  panel_begin(); phase_begin(PH_INTRO); }
#ifndef DESK
static uint32_t rep_n, rep_sum, rep_max, last_us;
void loop(void) {
#if FRAMES == 0 && !defined(MOUTH_FIFO)
  uint32_t now = micros(), us = last_us ? now - last_us : 0; last_us = now;
#endif
  frame();
#if FRAMES > 0
  { char b[160]; say_line(b, sizeof b); Serial0.printf("F %u glass %08x world %u draw %u bytes %u %s\n", (unsigned)frame_n, (unsigned)glass_print(), (unsigned)c_world, (unsigned)c_draw, (unsigned)f_bytes, b); }
  if (frame_n >= FRAMES) { m_wait_all(); make_books(); Serial0.printf("%s\n", books_line); Serial0.printf("STACK free %u words\n", (unsigned)uxTaskGetStackHighWaterMark(NULL)); Serial0.printf("HEAP free %u\n", (unsigned)ESP.getFreeHeap()); Serial0.printf("DONE\n"); while (1) delay(1000); }
#elif defined(ON_BOARD)
  if (us) { rep_sum += us; if (us > rep_max) rep_max = us; }
  if (++rep_n >= 200) { Serial.printf("KAGIRI REAL frame avg %u us worst %u us | phase %d digits %lu\n", (unsigned)(rep_sum / rep_n), (unsigned)rep_max, phase, (unsigned long)dig_count); rep_n = 0; rep_sum = 0; rep_max = 0; }
#endif
}
#endif
