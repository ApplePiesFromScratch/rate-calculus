// SUGATA (姿, pose): every assembly mode of a 3-RPR parallel robot, live, by exact signs. ESP32-C3 SuperMini + 2.0" ST7789.
// A triangle platform on three straight legs. Set the three leg lengths and the platform has up to six poses (assembly modes):
// the forward kinematics of a parallel robot, the hard direction. The chip finds every one: the platform's turn is a heading
// pair (P : Q), the gap left in leg 1 is a 256-bit whole number, and only its SIGN is read, all round the heading circle, carried
// as a reading (value, rate) so that two poses closer than a step still show. Mediants close in on each.
// On the right, joint space (leg 2 across, leg 3 up, leg 1 held) paints itself in: the count of poses at every setting. Its edges
// are where two poses meet and end (singularities); its sharp points are cusps.
// The show: the legs go once round a cusp. The pose it follows comes back to the same leg lengths as a different pose, and never
// meets another pose on the way: an assembly-mode change with no singularity. Then round again following a pose that does meet one.
// Hands: stick sets legs 2 and 3. A follow the next pose. B the tour. C hold. Press: back to the show.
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
#ifndef SUGATA_TYPES
#define SUGATA_TYPES
#define BL 8                                                   // limbs of 32 bits: whole numbers up to 2^255 in size, with a sign
typedef struct { uint32_t w[BL]; uint8_t n; int8_t neg; } Big;   // sign and size: |a| in n limbs
typedef struct { Big v, r; } BR;                               // a reading of 256-bit whole numbers: (value, rate)
typedef struct { int32_t ax2, ax3, ay3, bx2, bx3, by3; } Robot; // A1 = (0,0), A2 = (ax2, 0), A3 = (ax3, ay3); B1 = (0,0), B2 = (bx2, 0), B3 = (bx3, by3)
typedef struct { int32_t p, q; } Head;                         // a heading pair
typedef struct { Head h; int32_t wx, wy; int16_t lo; uint8_t dip; } Pose;   // a found assembly mode: heading, place (1/256 unit), walk index, found in a dip
typedef struct { Head a, b; int16_t lo; uint8_t dip; } Bracket; // the gap has opposite signs at a and b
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
static uint16_t C_GROUND, C_VIEW, C_GRID, C_BASE, C_LEG, C_GOLD, C_GOLD2, C_GHOST, C_LOOSE, C_BAD, C_OK, C_DIM, C_INK, C_SOFT, C_POS, C_NEG, C_CUR, C_PATH;
static uint16_t MAPC_COL[8];
static void grow_colours(void) {
  C_GROUND = glass(10, 14, 20); C_VIEW = glass(14, 20, 28); C_GRID = glass(24, 32, 42); C_BASE = glass(200, 210, 220); C_LEG = glass(120, 140, 160);
  C_GOLD = glass(255, 200, 60); C_GOLD2 = glass(255, 236, 160); C_GHOST = glass(70, 150, 190); C_LOOSE = glass(150, 90, 90); C_BAD = glass(255, 96, 80); C_OK = glass(110, 225, 160);
  C_DIM = glass(80, 92, 104); C_INK = glass(222, 230, 236); C_SOFT = glass(150, 166, 178); C_POS = glass(40, 52, 70); C_NEG = glass(150, 120, 230); C_CUR = glass(255, 255, 255); C_PATH = glass(255, 255, 255);
  MAPC_COL[0] = glass(22, 22, 26); MAPC_COL[1] = glass(90, 0, 0); MAPC_COL[2] = glass(36, 76, 160); MAPC_COL[3] = glass(90, 0, 0); MAPC_COL[4] = glass(36, 160, 150); MAPC_COL[5] = glass(90, 0, 0);
  MAPC_COL[6] = glass(240, 196, 60); MAPC_COL[7] = glass(255, 0, 255); }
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
static inline void plot(int x, int y, uint16_t c, int x0, int x1, int y0, int y1) { if (y < band_y0 || y >= band_y0 + TH || y < y0 || y > y1 || x < x0 || x > x1) return; OB[(y - band_y0) * SW + x] = c; }
// a line by the carry rule, clipped to a box and to the band; dash: draw 2 of every 4
static void line(int xa, int ya, int xb, int yb, uint16_t c, int thick, int dash, int x0, int x1, int y0, int y1) {
  if ((ya < band_y0 - 2 && yb < band_y0 - 2) || (ya > band_y0 + TH + 1 && yb > band_y0 + TH + 1)) return;
  int dx = xb - xa, dy = yb - ya, sx = dx > 0 ? 1 : -1, sy = dy > 0 ? 1 : -1, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, steep = ay > ax, L = steep ? ay : ax, S = steep ? ax : ay, acc = L / 2;
  int x = xa, y = ya;
  for (int k = 0; k <= L; k++) { if (!dash || (k & 3) < 2) { plot(x, y, c, x0, x1, y0, y1); if (thick) { plot(x + 1, y, c, x0, x1, y0, y1); plot(x, y + 1, c, x0, x1, y0, y1); } }
    if (steep) y += sy; else x += sx; acc += S; if (acc >= L) { acc -= L; if (steep) x += sx; else y += sy; } } }

// ================================================================ the machine (sugata_core.h)
// sugata_core.h  SUGATA's machine: every assembly mode of a planar 3-RPR parallel robot, by exact signs. Whole numbers only.
// The robot: a triangle platform (corners B1, B2, B3 in its own frame) held by three legs from base points A1, A2, A3.
// Each leg is a straight actuator whose reading is its squared length rho_i. Given the three readings, where can the platform be?
// That is the forward (direct) kinematics problem, and a 3-RPR answers it with up to six poses: its assembly modes.
//
// No angle, no root, no trig. The platform's turn is a heading pair (P : Q), its unit (c, s) / d with
//   c = Q^2 - P^2,  s = 2PQ,  d = P^2 + Q^2        (c^2 + s^2 = d^2 exactly).
// With the turn fixed, legs 2 and 3 minus leg 1 are linear in the platform's place w, so w = (Nx, Ny) / Den, whole numbers over
// whole numbers. Leg 1 then asks |w|^2 = rho1. Its gap, cleared of fractions,
//   F(P, Q) = Nx^2 + Ny^2 - rho1 * Den^2,
// is a whole number at every heading, of degree 12 in (P, Q), the same at (P : Q) and (-P : -Q). Every assembly mode is a heading
// where F changes sign. The chip walks the heading circle, reads only the SIGN of F (exact: whole numbers up to 255 bits), and closes
// in on each change by mediants: the heading between (P1 : Q1) and (P2 : Q2) is (P1 + P2 : Q1 + Q2).
// Two poses closer together than one step of the walk would cancel: the gap keeps its sign at both ends. So the gap is carried as
// a READING (value, rate): the heading pair is seeded with a rate along the walk (isolate), and every product is a mix,
// (v1, r1)(v2, r2) = (v1 v2, r1 v2 + v1 r2). Where the gap keeps its sign but its rate turns toward zero and back, there is a dip;
// the chip closes in on where the rate changes sign and reads the gap there. If it crossed, that is two poses (Rolle: between two
// zeros of a polynomial its rate is zero).
// What this certifies: each sign change has a pose on it (between two headings of opposite sign a whole-number polynomial is zero
// somewhere). What it does not: two dips inside one step, or a pose where the gap only touches zero without crossing.
#ifndef SUGATA_CORE_H
#define SUGATA_CORE_H
#include <stdint.h>
#include <string.h>
#ifndef SUGATA_TYPES
#define SUGATA_TYPES
#define BL 8                                                   // limbs of 32 bits: whole numbers up to 2^255 in size, with a sign
typedef struct { uint32_t w[BL]; uint8_t n; int8_t neg; } Big;   // sign and size: |a| in n limbs
typedef struct { Big v, r; } BR;                               // a reading of 256-bit whole numbers: (value, rate)
typedef struct { int32_t ax2, ax3, ay3, bx2, bx3, by3; } Robot; // A1 = (0,0), A2 = (ax2, 0), A3 = (ax3, ay3); B1 = (0,0), B2 = (bx2, 0), B3 = (bx3, by3)
typedef struct { int32_t p, q; } Head;                         // a heading pair
typedef struct { Head h; int32_t wx, wy; int16_t lo; uint8_t dip; } Pose;   // a found assembly mode: heading, place (1/256 unit), walk index, found in a dip
typedef struct { Head a, b; int16_t lo; uint8_t dip; } Bracket; // the gap has opposite signs at a and b
#endif

// sign and size: w[0..n-1] is |a|, low limb first, top limb nonzero (n = 0 is zero, never negative)
static void big_norm(Big *a) { while (a->n && !a->w[a->n - 1]) a->n--; if (!a->n) a->neg = 0; }
static void big_set(Big *a, int64_t v) { uint64_t u = v < 0 ? (uint64_t)0 - (uint64_t)v : (uint64_t)v; a->neg = v < 0; a->w[0] = (uint32_t)u; a->w[1] = (uint32_t)(u >> 32); a->n = 2; big_norm(a); }
static int mag_cmp(const Big *a, const Big *b) { if (a->n != b->n) return a->n > b->n ? 1 : -1; for (int i = a->n - 1; i >= 0; i--) if (a->w[i] != b->w[i]) return a->w[i] > b->w[i] ? 1 : -1; return 0; }
#ifdef SUGATA_OVERFLOW_CHECK
static uint32_t big_overflows;                                 // desk only: results that did not fit in the 255 bits a chip number keeps
#define BIG_OVER(cond) do { if (cond) big_overflows++; } while (0)
#else
#define BIG_OVER(cond) do { } while (0)
#endif
static void mag_add(Big *r, const Big *a, const Big *b) { int n = a->n > b->n ? a->n : b->n; uint64_t c = 0; for (int i = 0; i < n; i++) { c += (uint64_t)(i < a->n ? a->w[i] : 0) + (i < b->n ? b->w[i] : 0); r->w[i] = (uint32_t)c; c >>= 32; }
  if (c) { if (n < BL) r->w[n++] = (uint32_t)c; else BIG_OVER(1); } r->n = (uint8_t)n; }
static void mag_sub(Big *r, const Big *a, const Big *b) { int64_t c = 0; for (int i = 0; i < a->n; i++) { c += (int64_t)a->w[i] - (i < b->n ? b->w[i] : 0); r->w[i] = (uint32_t)c; c >>= 32; } r->n = a->n; }   // |a| >= |b|
static void big_add2(Big *r, const Big *a, const Big *b, int bneg) {
  Big t; if (a->neg == bneg) { mag_add(&t, a, b); t.neg = (int8_t)bneg; }
  else { int k = mag_cmp(a, b); if (k >= 0) { mag_sub(&t, a, b); t.neg = a->neg; } else { mag_sub(&t, b, a); t.neg = (int8_t)bneg; } }
  big_norm(&t); BIG_OVER(t.n == BL && (t.w[BL - 1] >> 31)); *r = t; }
static void big_add(Big *r, const Big *a, const Big *b) { big_add2(r, a, b, b->neg); }
static void big_sub(Big *r, const Big *a, const Big *b) { big_add2(r, a, b, b->n ? !b->neg : 0); }
static void big_mul(Big *r, const Big *a, const Big *b) {
  uint32_t t[2 * BL]; int n = a->n + b->n; if (!a->n || !b->n) { r->n = 0; r->neg = 0; return; }
  memset(t, 0, sizeof(uint32_t) * (size_t)n);
  for (int i = 0; i < a->n; i++) { uint64_t c = 0; uint32_t ai = a->w[i]; for (int j = 0; j < b->n; j++) { c += (uint64_t)ai * b->w[j] + t[i + j]; t[i + j] = (uint32_t)c; c >>= 32; } t[i + b->n] = (uint32_t)c; }
  while (n && !t[n - 1]) n--; BIG_OVER(n > BL || (n == BL && (t[BL - 1] >> 31))); if (n > BL) n = BL;
  memcpy(r->w, t, sizeof(uint32_t) * (size_t)n); r->n = (uint8_t)n; r->neg = (int8_t)((a->neg ^ b->neg) & 1); big_norm(r); }
static int big_sign(const Big *a) { return a->n ? (a->neg ? -1 : 1) : 0; }
static int big_bits(const Big *a) { if (!a->n) return 0; uint32_t t = a->w[a->n - 1]; int b = 32; while (!(t >> (b - 1))) b--; return (a->n - 1) * 32 + b; }
static int64_t big_shr64(const Big *a, int sh) {               // |a| >> sh, with a's sign (toward zero), when it fits in 63 bits
  int lw = sh / 32, lb = sh % 32; uint64_t lo = lw < a->n ? a->w[lw] : 0, hi = lw + 1 < a->n ? a->w[lw + 1] : 0, top = lw + 2 < a->n ? a->w[lw + 2] : 0;
  uint64_t v = lb ? ((lo >> lb) | (hi << (32 - lb)) | (top << (64 - lb))) : (lo | (hi << 32));
  int64_t s = (int64_t)(v & 0x7FFFFFFFFFFFFFFFull); return a->neg ? -s : s; }

static uint32_t f_evals;                                       // gaps read (a count, for the glass)
// readings of 256-bit whole numbers: (value, rate)
static void br_set(BR *a, int64_t v, int64_t r) { big_set(&a->v, v); big_set(&a->r, r); }
static void br_add(BR *o, const BR *a, const BR *b, int wr) { big_add(&o->v, &a->v, &b->v); if (wr) big_add(&o->r, &a->r, &b->r); }
static void br_sub(BR *o, const BR *a, const BR *b, int wr) { big_sub(&o->v, &a->v, &b->v); if (wr) big_sub(&o->r, &a->r, &b->r); }
static void br_mix(BR *o, const BR *a, const BR *b, int wr) {   // (v1 v2, r1 v2 + v1 r2)
  Big v, t1, t2; big_mul(&v, &a->v, &b->v); if (wr) { big_mul(&t1, &a->r, &b->v); big_mul(&t2, &a->v, &b->r); big_add(&o->r, &t1, &t2); } o->v = v; }
// The gap at heading (p : q), with the heading's rate (dp, dq) seeded when wr: returns the sign of the value, puts the sign of the
// rate in *srate; and (optionally) the platform place as two whole numbers over one.
static int gap_reading(const Robot *R, const int32_t rho[3], int32_t p, int32_t q, int32_t dp, int32_t dq, int wr, int *srate, Big *Nx, Big *Ny, Big *Den) {
  f_evals++;
  int64_t P = p, Q = q;
  int64_t c = Q * Q - P * P, s = 2 * P * Q, d = P * P + Q * Q;                  // the unit, and its rate (by the mix rule, by hand)
  int64_t cr = 2 * (Q * dq - P * dp), sr = 2 * (dp * Q + P * dq), dr = 2 * (P * dp + Q * dq);
  BR U2x, U2y, U3x, U3y, D, D2, t1, K2, K3, a, b, nx, ny, den, f;
  br_set(&U2x, c * R->bx2 - d * R->ax2, cr * R->bx2 - dr * R->ax2); br_set(&U2y, s * R->bx2, sr * R->bx2);
  br_set(&U3x, c * R->bx3 - s * R->by3 - d * R->ax3, cr * R->bx3 - sr * R->by3 - dr * R->ax3);
  br_set(&U3y, s * R->bx3 + c * R->by3 - d * R->ay3, sr * R->bx3 + cr * R->by3 - dr * R->ay3);
  br_set(&D, d, dr); br_mix(&D2, &D, &D, wr);
  br_set(&t1, (int64_t)rho[1] - rho[0], 0); br_mix(&K2, &D2, &t1, wr); br_mix(&a, &U2x, &U2x, wr); br_mix(&b, &U2y, &U2y, wr); br_sub(&K2, &K2, &a, wr); br_sub(&K2, &K2, &b, wr);
  br_set(&t1, (int64_t)rho[2] - rho[0], 0); br_mix(&K3, &D2, &t1, wr); br_mix(&a, &U3x, &U3x, wr); br_mix(&b, &U3y, &U3y, wr); br_sub(&K3, &K3, &a, wr); br_sub(&K3, &K3, &b, wr);
  br_mix(&a, &U3y, &K2, wr); br_mix(&b, &U2y, &K3, wr); br_sub(&nx, &a, &b, wr);
  br_mix(&a, &U2x, &K3, wr); br_mix(&b, &U3x, &K2, wr); br_sub(&ny, &a, &b, wr);
  br_mix(&a, &U2x, &U3y, wr); br_mix(&b, &U2y, &U3x, wr); br_sub(&f, &a, &b, wr); br_set(&t1, 2 * d, 2 * dr); br_mix(&den, &t1, &f, wr);
  br_mix(&a, &nx, &nx, wr); br_mix(&b, &ny, &ny, wr); br_add(&f, &a, &b, wr); br_mix(&a, &den, &den, wr); br_set(&t1, rho[0], 0); br_mix(&b, &a, &t1, wr); br_sub(&f, &f, &b, wr);
  if (Nx) { *Nx = nx.v; *Ny = ny.v; *Den = den.v; }
  if (srate) *srate = wr ? big_sign(&f.r) : 0;
  return big_sign(&f.v); }
static int gap_sign(const Robot *R, const int32_t rho[3], int32_t p, int32_t q, Big *Nx, Big *Ny, Big *Den) { return gap_reading(R, rho, p, q, 0, 0, 0, 0, Nx, Ny, Den); }

// Sizes: with legs up to 460 units and |p|, |q| <= 2^15 every product stays under 2^241 (tools/sizes.py; the desk build counts
// any product past 255 bits). Mediants grow the pair, so both closing loops stop at 2^15.
static int head_fits(Head h) { return h.p <= 32768 && h.p >= -32768 && h.q <= 32768 && h.q >= -32768; }
// The walk: the heading circle as the boundary of the square |p|, |q| <= S, half way round (the other half repeats it).
#define WALK_S 64
#define WALK_N (4 * WALK_S)
static Head walk_head(int k) {                                 // k = 0 .. WALK_N: (0, S) .. (S, S) .. (S, -S) .. (0, -S)
  Head h; if (k < WALK_S) { h.p = k; h.q = WALK_S; } else if (k < 3 * WALK_S) { h.p = WALK_S; h.q = WALK_S - (k - WALK_S); } else { h.p = WALK_S - (k - 3 * WALK_S); h.q = -WALK_S; }
  return h; }
static Head walk_dir(int k) { Head d; if (k < WALK_S) { d.p = 1; d.q = 0; } else if (k < 3 * WALK_S) { d.p = 0; d.q = -1; } else { d.p = -1; d.q = 0; } return d; }   // the step from k to k+1
static int8_t WSIGN[WALK_N + 1], WRATE[WALK_N + 1], WRATE_IN[WALK_N + 1];   // the gap's sign at k; its rate's sign along step k (out) and step k-1 (in)
#define MAXP 8
static uint32_t dips_seen, dips_crossed;
// every bracket along the walk: plain sign changes, and dips that cross
static int walk_all(const Robot *R, const int32_t rho[3], Bracket br[MAXP]) {
  int n = 0;
  for (int k = 0; k <= WALK_N; k++) { Head h = walk_head(k), d = walk_dir(k < WALK_N ? k : WALK_N - 1); int sr = 0;
    WSIGN[k] = (int8_t)gap_reading(R, rho, h.p, h.q, d.p, d.q, 1, &sr, 0, 0, 0); WRATE[k] = (int8_t)sr; WRATE_IN[k] = (int8_t)sr;
    if (k == WALK_S || k == 3 * WALK_S) { Head d0 = walk_dir(k - 1); int s0 = 0; gap_reading(R, rho, h.p, h.q, d0.p, d0.q, 1, &s0, 0, 0, 0); WRATE_IN[k] = (int8_t)s0; } }
  // (0 : -S) is (0 : S): the same turn; its rate along the last step is read at k = WALK_N already
  for (int k = 0; k < WALK_N; k++) {
    int s0 = WSIGN[k], s1 = WSIGN[k + 1]; if (k + 1 == WALK_N) s1 = WSIGN[0] ? WSIGN[0] : s1;
    if (s0 && s1 && s0 != s1) { if (n < MAXP) { br[n].a = walk_head(k); br[n].b = walk_head(k + 1); br[n].lo = (int16_t)k; br[n].dip = 0; } n++; continue; }
    if (!s0 || !s1) continue;
    // same sign at both ends: is there a dip toward zero? (rate toward zero at k, away from zero at k+1)
#ifndef SUGATA_PLANT
    if (s0 * WRATE[k] < 0 && s0 * WRATE_IN[k + 1] > 0) {
#else
    if (0) {                                                   // planted fault (bench only): the rate slot ignored, dips never looked into
#endif
      dips_seen++;
      Head a = walk_head(k), b = walk_head(k + 1), d = walk_dir(k); int ra = WRATE[k];
      for (int m = 0; m < 12; m++) { Head c = {a.p + b.p, a.q + b.q}; if (!head_fits(c)) break; int rc = 0, sc = gap_reading(R, rho, c.p, c.q, d.p, d.q, 1, &rc, 0, 0, 0);
        if (sc && sc != s0) {                                  // the dip crosses: two poses, one each side of c
          dips_crossed++;
          if (n < MAXP) { br[n].a = walk_head(k); br[n].b = c; br[n].lo = (int16_t)k; br[n].dip = 1; } n++;
          if (n < MAXP) { br[n].a = c; br[n].b = walk_head(k + 1); br[n].lo = (int16_t)k; br[n].dip = 1; } n++;
          break; }
        if (!rc) break; if (rc == ra) a = c; else b = c; } } }
  return n; }
// close in on a bracket by mediants (the gap's sign only); then the place, to 1/256 unit
#define MEDIANTS 7
static int close_in(const Robot *R, const int32_t rho[3], const Bracket *bk, Pose *out) {
  Head a = bk->a, b = bk->b; int sa = gap_sign(R, rho, a.p, a.q, 0, 0, 0);
  for (int m = 0; m < MEDIANTS; m++) { Head c = {a.p + b.p, a.q + b.q};
    { int32_t g = c.p < 0 ? -c.p : c.p, h = c.q < 0 ? -c.q : c.q; while (h) { int32_t t = g % h; g = h; h = t; } if (g > 1) { c.p /= g; c.q /= g; } }   // the same heading, smallest pair
    if (!head_fits(c)) break; int sc = gap_sign(R, rho, c.p, c.q, 0, 0, 0); if (!sc) { a = c; break; } if (sc == sa) a = c; else b = c; }
  Big Nx, Ny, Den; gap_sign(R, rho, a.p, a.q, &Nx, &Ny, &Den);
  int bits = big_bits(&Nx); { int b2 = big_bits(&Ny), b3 = big_bits(&Den); if (b2 > bits) bits = b2; if (b3 > bits) bits = b3; }
  int sh = bits > 50 ? bits - 50 : 0; int64_t nx = big_shr64(&Nx, sh), ny = big_shr64(&Ny, sh), den = big_shr64(&Den, sh);
  if (!den) return 0;
  out->h = a; out->wx = (int32_t)((nx * 256) / den); out->wy = (int32_t)((ny * 256) / den); out->lo = bk->lo; out->dip = bk->dip; return 1; }
#endif

// ================================================================ the robot, the poses, the following
static const Robot RB0 = {255, 0, 160, 273, 212, 257};       // Wenger and Chablat's 3-RPR (A2 = (15.91, 0), A3 = (0, 10), sides 17.04, 16.54, 20.84) x 16, in half-pixels
#define L1 240                                                // their joint-space slice L1 = 14.98, at this scale
static int32_t L2 = 221, L3 = 170, rho[3];
static Bracket BK[MAXP]; static Pose PS[MAXP]; static int np, np_found; static int8_t STRIPS[WALK_N + 1];   // this setting's walk, kept for the glass
static int32_t CX[MAXP][3], CY[MAXP][3];                      // every pose's corners, in units (whole numbers)
static int64_t LOOSE[MAXP];                                   // the worst leg's |length^2 - rho| for each pose, at its drawn place
static int loose_n;
static void corners(const Pose *P, int32_t *X, int32_t *Y) {
  int64_t p = P->h.p, q = P->h.q, c = q * q - p * p, s = 2 * p * q, d = p * p + q * q; int64_t wx = P->wx, wy = P->wy;   // place in 1/256
  int64_t bx[3] = {0, RB0.bx2, RB0.bx3}, by[3] = {0, 0, RB0.by3};
  for (int i = 0; i < 3; i++) { int64_t xx = wx + (256 * (c * bx[i] - s * by[i])) / d, yy = wy + (256 * (s * bx[i] + c * by[i])) / d; X[i] = (int32_t)((xx + 128) >> 8); Y[i] = (int32_t)((yy + 128) >> 8); } }
static int64_t pose_gap(const int32_t *X, const int32_t *Y) {  // the drawn pose, checked: the worst leg's |length^2 - rho| (whole numbers)
  int64_t ax[3] = {0, RB0.ax2, RB0.ax3}, ay[3] = {0, 0, RB0.ay3}, w = 0;
  for (int i = 0; i < 3; i++) { int64_t dx = X[i] - ax[i], dy = Y[i] - ay[i], g = dx * dx + dy * dy - rho[i]; if (g < 0) g = -g; if (g > w) w = g; } return w; }
static void solve(void) {
  rho[0] = L1 * L1; rho[1] = L2 * L2; rho[2] = L3 * L3;
  np_found = walk_all(&RB0, rho, BK); memcpy(STRIPS, WSIGN, sizeof STRIPS); np = np_found > MAXP ? MAXP : np_found; int k = 0; loose_n = 0;
  for (int i = 0; i < np; i++) if (close_in(&RB0, rho, &BK[i], &PS[k])) { corners(&PS[k], CX[k], CY[k]); LOOSE[k] = pose_gap(CX[k], CY[k]); if (LOOSE[k] > 4 * 2 * 460) loose_n++; k++; }   // loose: a leg off by more than about 4 units
  np = k; }
static int32_t pose_dist(const int32_t *X1, const int32_t *Y1, const int32_t *X2, const int32_t *Y2) { int32_t s = 0; for (int i = 0; i < 3; i++) { int32_t a = X1[i] - X2[i], b = Y1[i] - Y2[i]; s += (a < 0 ? -a : a) + (b < 0 ? -b : b); } return s; }

// following one pose as the legs move: the nearest pose (corner distance) to where it was
static int fol = -1; static int32_t FX[3], FY[3], fol_step, fol_clear, fol_step_max, fol_clear_min; static int sing_at = -1, sing_flash;
static void follow(void) {
  if (fol < 0 || !np) { fol = np ? 0 : -1; if (fol >= 0) { memcpy(FX, CX[fol], sizeof FX); memcpy(FY, CY[fol], sizeof FY); } return; }
  int bi = 0; int32_t bd = 1 << 30; for (int k = 0; k < np; k++) { int32_t d = pose_dist(CX[k], CY[k], FX, FY); if (d < bd) { bd = d; bi = k; } }
  fol_step = bd; fol_clear = 1 << 30; for (int k = 0; k < np; k++) if (k != bi) { int32_t d = pose_dist(CX[k], CY[k], CX[bi], CY[bi]); if (d < fol_clear) fol_clear = d; }
  fol = bi; memcpy(FX, CX[fol], sizeof FX); memcpy(FY, CY[fol], sizeof FY); }
static void follow_pick(int k) { if (k >= 0 && k < np) { fol = k; memcpy(FX, CX[k], sizeof FX); memcpy(FY, CY[k], sizeof FY); } }

// ================================================================ joint space, painted in a few settings a frame
#define MN 56
#define MAP_X0 204
#define MAP_Y0 14
static uint8_t MAPC[MN][MN];                                  // poses found at (L2, L3) = cell (i, j), j up; 255: not yet
static int map_next; static uint32_t map_dips;
static int32_t map_L(int i) { return 60 + (400 * i + (MN - 1) / 2) / (MN - 1); }
static void map_cells(int k) { for (int q = 0; q < k && map_next < MN * MN; q++, map_next++) { int i = map_next % MN, j = map_next / MN; int32_t r[3] = {L1 * L1, map_L(i) * map_L(i), map_L(j) * map_L(j)}; Bracket b[MAXP];
    uint32_t d0 = dips_crossed; int n = walk_all(&RB0, r, b); map_dips += dips_crossed - d0; MAPC[j][i] = (uint8_t)(n > 7 ? 7 : n); } }

// ================================================================ the show
// The tour: the legs go once round a circle about the cusp at the bottom of the six-pose region, centre (221, 125), radius 45,
// starting at the top. The circle's points are heading units: (L2, L3) = centre + 45 (-s, c) / d along the walk of headings, so
// the last point is the first point exactly (the same leg lengths, to the unit).
#define TOUR_S 120
#define TOUR_N (4 * TOUR_S)
static void tour_point(int k, int32_t *a, int32_t *b) { Head h; if (k < TOUR_S) { h.p = k; h.q = TOUR_S; } else if (k < 3 * TOUR_S) { h.p = TOUR_S; h.q = TOUR_S - (k - TOUR_S); } else { h.p = TOUR_S - (k - 3 * TOUR_S); h.q = -TOUR_S; }
  int64_t c = (int64_t)h.q * h.q - (int64_t)h.p * h.p, s = 2 * (int64_t)h.p * h.q, d = (int64_t)h.p * h.p + (int64_t)h.q * h.q;
  *a = 221 + (int32_t)((-45 * s) / d); *b = 125 + (int32_t)((45 * c) / d); }
enum { PH_TOUR1, PH_HOLD1, PH_TOUR2, PH_HOLD2, PH_FREE };
static int phase, ph_k, ph_frames, show = 1, held, idle_frames, start_np, start_fol, end_as = -1; static int32_t SX[MAXP][3], SY[MAXP][3];
static uint32_t frame_n;
static void start_tour(int which) { phase = which == 1 ? PH_TOUR1 : PH_TOUR2; ph_k = 0; ph_frames = 0; tour_point(0, &L2, &L3); solve();
  start_np = np; for (int k = 0; k < np; k++) { memcpy(SX[k], CX[k], sizeof SX[k]); memcpy(SY[k], CY[k], sizeof SY[k]); }
  start_fol = which == 1 ? 1 : 4; if (start_fol >= np) start_fol = 0; follow_pick(start_fol); fol_step_max = 0; fol_clear_min = 1 << 30; sing_at = -1; sing_flash = 0; end_as = -1; }
static void step_show(void) {
  ph_frames++;
  if (phase == PH_TOUR1 || phase == PH_TOUR2) {
    if (held) return; ph_k++; tour_point(ph_k, &L2, &L3); solve(); follow();
    if (fol_step > fol_step_max) fol_step_max = fol_step; if (fol_clear < fol_clear_min) fol_clear_min = fol_clear;
    if (fol_step > 150 && sing_at < 0) { sing_at = ph_k; sing_flash = 70; }
    if (ph_k >= TOUR_N) { end_as = -1; for (int k = 0; k < start_np; k++) if (pose_dist(SX[k], SY[k], FX, FY) <= 6) end_as = k; phase = phase == PH_TOUR1 ? PH_HOLD1 : PH_HOLD2; ph_frames = 0; }
    return; }
  if (phase == PH_HOLD1) { if (ph_frames >= 110) start_tour(2); return; }
  if (phase == PH_HOLD2) { if (ph_frames >= 110) start_tour(1); return; } }

// ---------------------------------------------------------------- hands (board only)
#ifdef ON_BOARD
static int pa, pb, pc, pp;
static int stick(int pin) { int v = analogRead(pin) - 2048; if (v > -420 && v < 420) return 0; return v > 0 ? (v - 420) / 400 + 1 : -((-v - 420) / 400 + 1); }
static void hands(void) {
  int a = !digitalRead(PIN_A), b = !digitalRead(PIN_B), c = !digitalRead(PIN_C), p = !digitalRead(PIN_JSW); int sx = stick(PIN_JX), sy = stick(PIN_JY);
#ifdef FLIP_X
  sx = -sx;
#endif
#ifdef FLIP_Y
  sy = -sy;
#endif
  if (sx || sy || a) { idle_frames = 0; if (show) { show = 0; phase = PH_FREE; } } else if (++idle_frames > 900 && !show) { show = 1; start_tour(1); }
  if (!show) { if (sx || sy) { L2 += sx; L3 -= sy; if (L2 < 60) L2 = 60; if (L2 > 460) L2 = 460; if (L3 < 60) L3 = 60; if (L3 > 460) L3 = 460; solve(); follow(); }
    if (a && !pa && np) follow_pick((fol + 1) % np); }
  if (b && !pb) { show = 1; start_tour(1); }
  if (c && !pc) held = !held;
  if (p && !pp) { show = 1; start_tour(1); }
  pa = a; pb = b; pc = c; pp = p; }
#endif

// ================================================================ the glass
#define VX0 0
#define VY0 12
#define VW 200
#define VH 200
#define VS 5                                                  // units per pixel
static inline int vx(int32_t X) { return VX0 + VW / 2 + (X - 32) / VS; }
static inline int vy(int32_t Y) { return VY0 + VH / 2 - (Y - 67) / VS; }
static void robot_band(const int32_t *X, const int32_t *Y, uint16_t c, int thick, int dash, int legs) {
  int ax[3] = {vx(0), vx(RB0.ax2), vx(RB0.ax3)}, ay[3] = {vy(0), vy(0), vy(RB0.ay3)}, px[3], py[3]; for (int i = 0; i < 3; i++) { px[i] = vx(X[i]); py[i] = vy(Y[i]); }
  if (legs) for (int i = 0; i < 3; i++) line(ax[i], ay[i], px[i], py[i], legs == 2 ? C_LEG : c, 0, legs != 2, VX0, VX0 + VW - 1, VY0, VY0 + VH - 1);
  for (int i = 0; i < 3; i++) line(px[i], py[i], px[(i + 1) % 3], py[(i + 1) % 3], c, thick, dash, VX0, VX0 + VW - 1, VY0, VY0 + VH - 1);
  for (int i = 0; i < 3; i++) for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) plot(px[i] + a, py[i] + b, c, VX0, VX0 + VW - 1, VY0, VY0 + VH - 1); }
static void view_band(void) {
  if (band_y0 + TH <= VY0 || band_y0 >= VY0 + VH) return;
  rect(VX0, VY0, VW, VH, C_VIEW);
  for (int g = 0; g < VW; g += 20) rect(VX0 + g, VY0, 1, VH, C_GRID); for (int g = 0; g < VH; g += 20) rect(VX0, VY0 + g, VW, 1, C_GRID);
  if ((phase == PH_HOLD1 || phase == PH_HOLD2) && start_fol < start_np) robot_band(SX[start_fol], SY[start_fol], C_SOFT, 0, 1, 0);   // where the followed pose started
  for (int k = 0; k < np; k++) if (k != fol) robot_band(CX[k], CY[k], LOOSE[k] > 4 * 2 * 460 ? C_LOOSE : C_GHOST, 0, LOOSE[k] > 4 * 2 * 460, 0);
  if (fol >= 0 && fol < np) robot_band(CX[fol], CY[fol], C_GOLD, 1, 0, 2);
  int ax[3] = {vx(0), vx(RB0.ax2), vx(RB0.ax3)}, ay[3] = {vy(0), vy(0), vy(RB0.ay3)};
  for (int i = 0; i < 3; i++) { line(ax[i], ay[i], ax[(i + 1) % 3], ay[(i + 1) % 3], C_DIM, 0, 1, VX0, VX0 + VW - 1, VY0, VY0 + VH - 1); for (int a = -2; a <= 2; a++) for (int b = -2; b <= 2; b++) plot(ax[i] + a, ay[i] + b, C_BASE, VX0, VX0 + VW - 1, VY0, VY0 + VH - 1); } }
static int map_x(int32_t L) { return MAP_X0 + (L - 60) * 111 / 400; }
static int map_y(int32_t L) { return MAP_Y0 + 111 - (L - 60) * 111 / 400; }
static void map_band(void) {
  if (band_y0 + TH <= MAP_Y0 || band_y0 >= MAP_Y0 + 112) return;
  for (int j = 0; j < MN; j++) { int y = MAP_Y0 + 110 - 2 * j; if (y + 2 <= band_y0 || y >= band_y0 + TH) continue; for (int i = 0; i < MN; i++) { uint8_t v = MAPC[j][i]; rect(MAP_X0 + 2 * i, y, 2, 2, v == 255 ? C_VIEW : MAPC_COL[v & 7]); } }
  for (int k = 0; k < TOUR_N; k += 6) { int32_t a, b; tour_point(k, &a, &b); plot(map_x(a), map_y(b), C_PATH, MAP_X0, MAP_X0 + 111, MAP_Y0, MAP_Y0 + 111); }
  int cx = map_x(L2), cy = map_y(L3); for (int d = 2; d <= 5; d++) { plot(cx + d, cy, C_CUR, MAP_X0, MAP_X0 + 111, MAP_Y0, MAP_Y0 + 111); plot(cx - d, cy, C_CUR, MAP_X0, MAP_X0 + 111, MAP_Y0, MAP_Y0 + 111); plot(cx, cy + d, C_CUR, MAP_X0, MAP_X0 + 111, MAP_Y0, MAP_Y0 + 111); plot(cx, cy - d, C_CUR, MAP_X0, MAP_X0 + 111, MAP_Y0, MAP_Y0 + 111); } }
#define STRIP_Y 218
static void strip_band(void) {                                // the gap's sign at every heading of the walk, and where the poses are
  if (band_y0 + TH <= STRIP_Y || band_y0 >= STRIP_Y + 12) return;
  for (int k = 0; k < WALK_N; k++) rect(4 + k, STRIP_Y, 1, 8, STRIPS[k] > 0 ? C_POS : STRIPS[k] < 0 ? C_NEG : C_INK);
  for (int k = 0; k < np; k++) { int x = 4 + PS[k].lo; rect(x, STRIP_Y - 2, 1, 12, k == fol ? C_GOLD : PS[k].dip ? C_OK : C_INK); } }

// ---------------------------------------------------------------- the words
static void compose(void) {
  ntx = 0;
  say(2, 2, C_INK, "SUGATA  A 3-RPR ROBOT: EVERY POSE, BY EXACT SIGNS");
  say(MAP_X0, 128, C_DIM, "LEG 2 >  LEG 3 ^");
  say(MAP_X0, 140, C_INK, "POSES %d", np);
  if (loose_n) say(MAP_X0 + 54, 140, C_LOOSE, "%d LOOSE", loose_n);
  say(MAP_X0, 150, C_SOFT, "LEGS %d %d %d", L1, (int)L2, (int)L3);
  say(MAP_X0, 162, C_DIM, "SIGNS READ"); say(MAP_X0, 171, C_SOFT, "%s", C1(f_evals));
  say(MAP_X0, 183, C_DIM, "DIPS CROSSED %s", C1(dips_crossed));
  say(MAP_X0, 195, C_DIM, map_next < MN * MN ? "MAP %d%%" : "MAP DONE", map_next * 100 / (MN * MN));
  say(264, STRIP_Y, C_DIM, "GAP SIGN"); say(264, STRIP_Y + 9, C_DIM, "BY TURN");
  int by = VY0 + 4;
  if (phase == PH_TOUR1 || phase == PH_TOUR2) {
    say(4, by, C_INK, "ROUND THE CUSP, FOLLOWING POSE %d", start_fol + 1);
    say(4, by + 10, C_SOFT, "NEAREST OTHER POSE %s UNITS", fol_clear < (1 << 29) ? C1((uint64_t)fol_clear) : "-");
    if (sing_flash > 0) { say(4, VY0 + VH - 30, C_BAD, "\001SINGULARITY"); say(4, VY0 + VH - 12, C_BAD, "TWO POSES MET AND ENDED"); } }
  else if (phase == PH_HOLD1 || phase == PH_HOLD2) {
    say(4, by, C_INK, "SAME LEGS AS AT THE START: %d %d %d", L1, (int)L2, (int)L3);
    if (sing_at < 0) { say(4, by + 10, C_OK, "STARTED AS POSE %d, NOW POSE %d", start_fol + 1, end_as + 1);
      say(4, VY0 + VH - 30, C_OK, "\001ANOTHER POSE"); say(4, VY0 + VH - 12, C_OK, "NO SINGULARITY: NEAREST OTHER %s", C1((uint64_t)fol_clear_min)); }
    else { say(4, by + 10, C_BAD, "IT MET A SINGULARITY AT STEP %d", sing_at); say(4, VY0 + VH - 12, C_SOFT, "THE FIRST POSE COULD NOT DO THAT"); } }
  else { say(4, by, C_SOFT, "STICK: LEGS 2, 3   A: NEXT POSE"); say(4, by + 10, C_SOFT, "B: THE TOUR   C: HOLD"); }
  if (held) say(160, VY0 + 4, C_BAD, "HELD"); }

// ---------------------------------------------------------------- the frame
static uint16_t *RBUF[2]; static uint32_t wire_print, f_tiles, c_world, c_draw, slot_n;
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
static void band(void) { for (int k = 0; k < SW * TH; k++) OB[k] = C_GROUND; view_band(); map_band(); strip_band(); for (int i = 0; i < ntx; i++) draw_text(&TXS[i]); }
#ifndef MAP_PER_FRAME
#define MAP_PER_FRAME 2
#endif
void frame(void) {
  uint32_t c0 = cyc(); f_bytes = 0; f_tiles = 0;
#ifdef ON_BOARD
  hands();
#endif
  if (show) step_show(); if (sing_flash > 0) sing_flash--;
  map_cells(MAP_PER_FRAME);
  compose();
  uint32_t c1 = cyc(); wire_print = 0x811c9dc5u;
  for (int b = 0; b < NTY; b++) { band_y0 = b * TH; int s = (int)(slot_n++ & 1); OB = RBUF[s]; m_wait(s); band(); send_band(b, OB); m_fence(s); }
  uint32_t c2 = cyc(); c_world = c1 - c0; c_draw = c2 - c1; frame_n++; }
static uint32_t glass_print(void) { return wire_print; }
static void say_line(char *b, int n) { snprintf(b, n, "phase %d k %d legs %d %d %d poses %d fol %d step %ld clear %ld sing %d end_as %d loose %d map %d evals %lu dips %lu", phase, ph_k, L1, (int)L2, (int)L3, np, fol, (long)fol_step, (long)(fol_clear > (1 << 29) ? -1 : fol_clear), sing_at, end_as, loose_n, map_next, (unsigned long)f_evals, (unsigned long)dips_crossed); }
// boot: pose counts at settings with a known answer (tools/expected.py: a plain walk of 4,096 and of 8,192 headings in Python whole numbers, agreeing)
static const int16_t CHECK_AT[][3] = {{221, 155, 6}, {455, 415, 4}, {245, 367, 4}, {96, 460, 2}, {300, 300, 6}, {100, 100, 4}, {420, 120, 0}, {286, 300, 6}};
#define NCHECK ((int)(sizeof CHECK_AT / sizeof CHECK_AT[0]))
static char checks_line[260];
static void boot_checks(void) { int k = snprintf(checks_line, sizeof checks_line, "CHECKS"); int ok = 0;
  for (int c = 0; c < NCHECK; c++) { int32_t r[3] = {L1 * L1, CHECK_AT[c][0] * CHECK_AT[c][0], CHECK_AT[c][1] * CHECK_AT[c][1]}; Bracket b[MAXP]; int n = walk_all(&RB0, r, b); ok += n == CHECK_AT[c][2];
    k += snprintf(checks_line + k, sizeof checks_line - k, " (%d,%d):%d/%d", CHECK_AT[c][0], CHECK_AT[c][1], n, CHECK_AT[c][2]); }
  snprintf(checks_line + k, sizeof checks_line - k, " agree %d of %d", ok, NCHECK); }
#ifdef DESK
static uint32_t desk_expected_print(void) { uint32_t h = 0x811c9dc5u;
  for (int b = 0; b < NTY; b++) for (int k = 0; k < SW * TH; k++) { uint16_t v = SHOWN[b][k]; v = (uint16_t)((v >> 8) | (v << 8)); h = (h ^ (v & 255)) * 0x01000193u; h = (h ^ (v >> 8)) * 0x01000193u; } return h; }
static void desk_line(void) { char b[300]; say_line(b, sizeof b); printf("%s", b); }
static void desk_books(void) { printf("%s\n", checks_line); }
#endif
void setup(void) {
#if !defined(DESK) && FRAMES > 0
  Serial0.begin(921600);
#elif defined(ON_BOARD)
  Serial.begin(115200); Serial.setTxTimeoutMs(0); delay(300);   // a USB print never waits for a host that isn't reading (Hiccup's first cure)
#endif
  STAGE("SUGATA 1 boot\n");
  for (int i = 0; i < 2; i++) RBUF[i] = (uint16_t *)HEAP_DMA(SW * TH * 2);
  memset(MAPC, 255, sizeof MAPC);
  grow_colours(); grow_face(); boot_checks(); STAGE("%s\n", checks_line);
#ifdef ON_BOARD
  pinMode(PIN_A, INPUT_PULLUP); pinMode(PIN_B, INPUT_PULLUP); pinMode(PIN_C, INPUT_PULLUP); pinMode(PIN_JSW, INPUT_PULLUP);
#endif
  panel_begin(); start_tour(1); }
#ifndef DESK
static uint32_t rep_n, rep_sum, rep_max, last_us;
static void one_pass(void) {
#if FRAMES == 0 && !defined(MOUTH_FIFO)
  uint32_t now = micros(), us = last_us ? now - last_us : 0; last_us = now;
#endif
  frame();
#if FRAMES > 0
  { char b[300]; say_line(b, sizeof b); Serial0.printf("F %u glass %08x world %u draw %u bytes %u %s\n", (unsigned)frame_n, (unsigned)glass_print(), (unsigned)c_world, (unsigned)c_draw, (unsigned)f_bytes, b); }
  if (frame_n >= FRAMES) { m_wait_all(); Serial0.printf("%s\n", checks_line); Serial0.printf("STACK free %u words\n", (unsigned)uxTaskGetStackHighWaterMark(NULL)); Serial0.printf("HEAP free %u\n", (unsigned)ESP.getFreeHeap()); Serial0.printf("DONE\n"); while (1) delay(1000); }
#elif defined(ON_BOARD)
  if (us) { rep_sum += us; if (us > rep_max) rep_max = us; }
  if (++rep_n >= 50) { if (Serial.availableForWrite() >= 128) Serial.printf("SUGATA REAL frame avg %u us worst %u us | legs %d %d %d poses %d map %d%% signs %u\n", (unsigned)(rep_sum / rep_n), (unsigned)rep_max, L1, (int)L2, (int)L3, np, map_next * 100 / (MN * MN), (unsigned)f_evals); rep_n = 0; rep_sum = 0; rep_max = 0; }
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
