// MISERU (見せる, to show): the limit bench in pictures only, for the ESP32-C3 SuperMini + 2.0" ST7789 (320 x 240). No words on the glass.
// Seven machines take turns, each run live in whole numbers beside the way it fails without them:
//   1 FLOW     the heated box of trades (no Navier-Stokes). The ghost turns the heater up until the chip's 32-bit word is reached: it refuses.
//   2 BACK     a membrane run 300 steps out and 300 back: exact comes home to every cell; its float twin leaves noise (shown scaled up).
//   3 TURN     a picture turned 25 times (about once round) and back by three shears (every dot kept) and by rounding (dots lost every turn).
//   4 DIGITS   the square root of 2 by averaging, in big whole numbers: the sure digits double every step; a float's digits beneath, wrong after 8.
//   5 CARRY    1/10 a tick, 65,536 ticks a frame: the carry keeps its books; a float accumulator drifts, overshoots, then stops.
//   6 FLUX     48 patterns served by the useful pattern's clauses, dues rebased (the evolved method) and checked against a plain run.
//   7 DESIGN   an alphabet designed for a picture (version 4: passes, an index, merges in place), then played row by row.
// The strip along the bottom: seven squares say which machine is on; the lamps on the right are its checks (green held, coral open).
// The ghost runs the show, and on its second round it plants faults: warmth set instead of traded, letters squeezed untested.
// Hands: A next machine, B plant a fault (FLOW and DESIGN), C hold this machine, stick left/right: heater (FLOW), heading (TURN), press: restart.
// Wiring: SCK 4, MOSI 6, RST 10, DC 5, CS 7, BL 3V3. Stick VRx 0, VRy 1, press 2. Buttons A 3, B 20, C 21 (to ground).
// Arduino IDE: "ESP32C3 Dev Module", core 3.x, USB CDC On Boot: Enabled. Serial Monitor 115200: frame times and the checks.
// ---- fixes (uncomment):
//#define RGB_ORDER
//#define NO_INVERT
//#define ROT180
//#define SAFE_SPI
//#define JOY_FLIP_X
// Bench builds only (set by the tools): DESK, MOUTH_FIFO, NULL_WIRE, FRAMES=n.
#define NO_FB
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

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
#define PIN_VRX 0
#define PIN_VRY 1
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
#define BL 720
typedef struct { int n; uint32_t d[BL]; } Big;
#define XN 48
typedef struct { int32_t C, take, vn, vd, L, served, refused, reconfigs, vented, flash; int64_t due; int32_t c0, c1; } Pat;
typedef struct { Pat p[XN]; int n; int32_t field, G0, drained; int64_t front; int frontBack; uint32_t latches; } Flux;
typedef struct { int16_t q[4]; uint8_t dead, pad; } Ent;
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
static int32_t mouth(int32_t top, int32_t den) {          // nearest whole, half to even, mirror-true; den > 0
  int32_t q = top / den, r = top - q * den, a = r < 0 ? -r : r;
#ifdef MISERU_PLANT
  if (2 * a >= den) q += top < 0 ? -1 : 1;                  // the plant for the checks: halves rounded away from zero
#else
  if (2 * a > den || (2 * a == den && (q & 1))) q += top < 0 ? -1 : 1;
#endif
  return q; }
static int64_t mouth64(int64_t top, int64_t den) {
  int64_t q = top / den, r = top - q * den, a = r < 0 ? -r : r;
  if (2 * a > den || (2 * a == den && (q & 1))) q += top < 0 ? -1 : 1;
  return q; }
static int32_t floordiv(int32_t n, int32_t d) { int32_t q = n / d; if ((n % d) && ((n < 0) != (d < 0))) q--; return q; }
static int32_t isqrt32(int32_t v) { if (v <= 0) return 0; int32_t r = 0, b = 1 << 30; while (b > v) b >>= 2;
  while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
static int32_t absi(int32_t v) { return v < 0 ? -v : v; }
static int32_t lg16(int64_t v) { if (v <= 0) return 0; int b = 63; while (!((v >> b) & 1)) b--; int32_t frac = b >= 4 ? (int32_t)((v >> (b - 4)) & 15) : (int32_t)((v << (4 - b)) & 15); return b * 16 + frac; }   // 16 log2, by bits
static uint32_t fnv_add(uint32_t h, int32_t v) { char b[16]; int n = snprintf(b, sizeof b, "%ld", (long)v); for (int i = 0; i < n; i++) h = (h ^ (uint8_t)b[i]) * 16777619u; return h; }
#ifdef DESK
#define HEAP_DMA(n) malloc(n)
#define FAST
#else
#define HEAP_DMA(n) heap_caps_malloc((n), MALLOC_CAP_DMA)
#define FAST IRAM_ATTR
#endif

// ---------------------------------------------------------------- colours
static uint16_t C_GROUND, C_DEEP, C_EX, C_FL, C_BAD, C_OK, C_LIME, C_DIM, C_WHITE, C_RULE;
static uint16_t RAMP_W[256], RAMP_EX[256], RAMP_FL[256], RAMP_D[10];
static void grow_colours(void) {
  C_GROUND = glass(10, 26, 22); C_DEEP = glass(0, 54, 46); C_EX = glass(91, 143, 240); C_FL = glass(232, 112, 60); C_BAD = glass(255, 111, 89);
  C_OK = glass(95, 211, 166); C_LIME = glass(230, 245, 200); C_DIM = glass(40, 64, 58); C_WHITE = glass(255, 255, 255); C_RULE = glass(26, 52, 46);
  for (int t = 0; t < 256; t++) {
    RAMP_W[t] = glass(10 + t * 220 / 255, 26 + t * 219 / 255, 22 + t * 178 / 255);           // warmth: ground to lime-white
    RAMP_EX[t] = glass(10 + t * 81 / 255, 26 + t * 117 / 255, 22 + t * 218 / 255);           // exact: ground to blue
    RAMP_FL[t] = glass(10 + t * 222 / 255, 26 + t * 86 / 255, 22 + t * 38 / 255); }          // float: ground to orange
  for (int d = 0; d < 10; d++) RAMP_D[d] = glass(24 + d * 20, 50 + d * 21, 90 + d * 17); }

// ---------------------------------------------------------------- the band painter: every scene paints into the 320 x 16 band it is handed
static uint16_t *OB; static int band_y0;
static void rect(int x0, int y0, int w, int h, uint16_t c) {
  int ya = y0 > band_y0 ? y0 : band_y0, yb = y0 + h < band_y0 + TH ? y0 + h : band_y0 + TH;
  int xa = x0 < 0 ? 0 : x0, xb = x0 + w > SW ? SW : x0 + w;
  for (int y = ya; y < yb; y++) { uint16_t *o = OB + (y - band_y0) * SW; for (int x = xa; x < xb; x++) o[x] = c; } }
static void frame_box(int x0, int y0, int w, int h, uint16_t c) { rect(x0, y0, w, 1, c); rect(x0, y0 + h - 1, w, 1, c); rect(x0, y0, 1, h, c); rect(x0 + w - 1, y0, 1, h, c); }
static void meter(int x0, int y0, int w, int h, int32_t num, int32_t den, uint16_t c) {        // a bar filled num/den of its width
  rect(x0, y0, w, h, C_RULE); if (den <= 0) return; int64_t f = (int64_t)w * (num < 0 ? 0 : num) / den; if (f > w) f = w; if (num > 0 && f < 1) f = 1; rect(x0, y0, (int)f, h, c); }

// ================================================================ the arena: one machine at a time owns it
#define ARENA_BYTES 184000
static uint8_t ARENA[ARENA_BYTES] __attribute__((aligned(8)));
static uint32_t arena_used, arena_peak, arena_refused;
static void *take(uint32_t n) { n = (n + 7) & ~7u; if (arena_used + n > ARENA_BYTES) { arena_refused++; return ARENA; } void *p = ARENA + arena_used; arena_used += n; if (arena_used > arena_peak) arena_peak = arena_used; memset(p, 0, n); return p; }

// ---------------------------------------------------------------- the show
enum { S_FLOW, S_BACK, S_TURN, S_DIGITS, S_CARRY, S_FLUX, S_DESIGN, NS };
static int scene, sc_t, sc_done, plant, held, ghost = 1, round_n;
static int lamp[4];                                         // -1 not lit, 0 open (coral), 1 held (green), 2 waiting (dim)
static uint32_t frame_n;

// ================================================================ 1 FLOW: the box of trades, as ratecalc/flow.py, 64 x 40, five dots a place
#define FW 64
#define FH 40
#define FN (FW * FH)
#define KP 6
#define KD 2
#define KE 1
#define KL 24
#define KM 1
#define VENTD 8
static int32_t *fs, *fmx, *fmy, *fw, *fds, *fdmx, *fdmy, *fdw; static uint16_t *fcol;
static int64_t f_fed, f_vented, f_wx, f_wy, f_gy; static int32_t f_s0, f_heat, f_heatk, f_refused, f_latches, f_plant, f_refused_at;
static void flow_new(void) {
  fs = (int32_t *)take(FN * 4); fmx = (int32_t *)take(FN * 4); fmy = (int32_t *)take(FN * 4); fw = (int32_t *)take(FN * 4);
  fds = (int32_t *)take(FN * 4); fdmx = (int32_t *)take(FN * 4); fdmy = (int32_t *)take(FN * 4); fdw = (int32_t *)take(FN * 4); fcol = (uint16_t *)take(FN * 2);
  for (int c = 0; c < FN; c++) fs[c] = 1000;
  f_s0 = FN * 1000; f_fed = f_vented = f_wx = f_wy = f_gy = 0; f_refused = 0; f_refused_at = 0; f_latches = 0; f_heatk = 0; f_heat = 3000; }
static int flow_room(void) {                               // will every product of the next latch fit the chip's 32-bit word? if not, refuse
  int32_t smax = 0, wmax = 0, mmax = 0;
  for (int c = 0; c < FN; c++) { if (fs[c] > smax) smax = fs[c]; if (absi(fw[c]) > wmax) wmax = absi(fw[c]); if (absi(fmx[c]) > mmax) mmax = absi(fmx[c]); if (absi(fmy[c]) > mmax) mmax = absi(fmy[c]); }
  int64_t lim = 2147483647LL, f = smax / 8 + 1;
  if ((int64_t)wmax * f >= lim || (int64_t)mmax * f >= lim || (int64_t)smax * 2 * KP >= lim || (int64_t)mmax * 4 * KD >= lim || (int64_t)wmax + f_heat >= lim) return 0;
  return 1; }
static void FAST flow_face(int a, int b, int axis) {
  int32_t t = mouth((fs[a] + fs[b]) * KP, 32);
  int32_t *along = axis ? fmy : fmx, *across = axis ? fmx : fmy, *da = axis ? fdmy : fdmx, *dc = axis ? fdmx : fdmy;
  da[a] -= t; da[b] += t;
  int32_t t1 = mouth((along[a] - along[b]) * KD, 16), t2 = mouth((across[a] - across[b]) * KD, 32);
  da[a] -= t1; da[b] += t1; dc[a] -= t2; dc[b] += t2;
  int32_t mf = along[a] + along[b];
  int32_t f = mouth((fs[a] - fs[b]) * KE, 16) + mouth(mf * KM, 8);
  if (f != 0) { int d = f > 0 ? a : b, r = f > 0 ? b : a; f = absi(f); int32_t cap = floordiv(fs[d], 8); if (f > cap) f = cap;
    if (f > 0) { int32_t cx = mouth(fmx[d] * f, fs[d]), cy = mouth(fmy[d] * f, fs[d]), cw = mouth(fw[d] * f, fs[d]);
      fds[d] -= f; fds[r] += f; fdmx[d] -= cx; fdmx[r] += cx; fdmy[d] -= cy; fdmy[r] += cy; fdw[d] -= cw; fdw[r] += cw; } } }
static void flow_latch(void) {
  if (f_refused) return;
  if (!flow_room()) { f_refused = 1; return; }
  memset(fds, 0, FN * 4); memset(fdmx, 0, FN * 4); memset(fdmy, 0, FN * 4); memset(fdw, 0, FN * 4);
  for (int y = 0; y < FH; y++) for (int x = 0; x < FW - 1; x++) flow_face(y * FW + x, y * FW + x + 1, 0);
  for (int y = 0; y < FH - 1; y++) for (int x = 0; x < FW; x++) flow_face(y * FW + x, (y + 1) * FW + x, 1);
  int64_t tot = 0; for (int c = 0; c < FN; c++) tot += fw[c];
  for (int c = 0; c < FN; c++) { int32_t l = (int32_t)mouth64(((int64_t)fw[c] * FN - tot) * KL, (int64_t)FN * 4096); fdmy[c] -= l; f_gy -= l; }
  for (int y = 0; y < FH; y++) for (int e = 0; e < 2; e++) { int x = e ? FW - 1 : 0, c = y * FW + x; int32_t p = mouth(fs[c] * KP, 16) * (x == 0 ? 1 : -1); fdmx[c] += p; f_wx += p;
    if ((x == 0 && fmx[c] < 0) || (x == FW - 1 && fmx[c] > 0)) { fdmx[c] -= 2 * fmx[c]; f_wx -= 2 * (int64_t)fmx[c]; } }
  for (int x = 0; x < FW; x++) for (int e = 0; e < 2; e++) { int y = e ? FH - 1 : 0, c = y * FW + x; int32_t p = mouth(fs[c] * KP, 16) * (y == 0 ? 1 : -1); fdmy[c] += p; f_wy += p;
    if ((y == 0 && fmy[c] < 0) || (y == FH - 1 && fmy[c] > 0)) { fdmy[c] -= 2 * fmy[c]; f_wy -= 2 * (int64_t)fmy[c]; } }
  { int c = (FH - 1) * FW + FW / 2; fdw[c] += f_heat; f_fed += f_heat; }
  for (int x = 0; x < FW; x++) { int32_t v = floordiv(fw[x], VENTD); fdw[x] -= v; f_vented += v; }
  for (int c = 0; c < FN; c++) { fs[c] += fds[c]; fmx[c] += fdmx[c]; fmy[c] += fdmy[c]; fw[c] += fdw[c]; }
  if (f_plant) { int c = (FH / 2) * FW + FW / 2; fw[c] = floordiv(fw[c], 2); }       // the plant: a set, not a trade
  f_latches++; }
static void flow_books(int *ok) {
  int64_t S = 0, Wm = 0, X = 0, Y = 0; int32_t lo = 1 << 30; for (int c = 0; c < FN; c++) { S += fs[c]; Wm += fw[c]; X += fmx[c]; Y += fmy[c]; if (fs[c] < lo) lo = fs[c]; }
  ok[0] = S == f_s0 && lo > 0; ok[1] = Wm == f_fed - f_vented; ok[2] = X == f_wx; ok[3] = Y == f_wy + f_gy; }
static uint32_t flow_print(void) { uint32_t h = 2166136261u; int first = 1; int32_t *A[4] = {fs, fmx, fmy, fw};
  for (int k = 0; k < 4; k++) for (int c = 0; c < FN; c++) { if (!first) h = (h ^ ',') * 16777619u; first = 0; h = fnv_add(h, A[k][c]); } return h; }
static void flow_begin(void) { flow_new(); f_plant = plant; }
static void flow_frame(void) {
  if (ghost && sc_t >= 150 && (sc_t - 150) % 16 == 0 && !f_refused) { f_heatk++; f_heat = 3000 << f_heatk; if (f_heatk > 18) f_heat = 3000 << 18; }
  for (int k = 0; k < 2; k++) flow_latch();
  int ok[4]; flow_books(ok); for (int i = 0; i < 4; i++) lamp[i] = ok[i];
  int64_t tot = 0; for (int c = 0; c < FN; c++) tot += fw[c];
  int64_t hi = 1; for (int c = 0; c < FN; c++) { int64_t e = (int64_t)fw[c] * FN - tot; if (e > hi) hi = e; }
  int32_t lhi = lg16(hi), llo = lhi - 16 * 12; if (llo < 0) llo = 0;          // twelve doublings of warmth above the box's own average, on a log scale
  for (int c = 0; c < FN; c++) { int64_t e = (int64_t)fw[c] * FN - tot; int32_t t = 0; if (e > 0) { t = (lg16(e) - llo) * 255 / (lhi - llo > 0 ? lhi - llo : 1); if (t < 0) t = 0; } fcol[c] = RAMP_W[t > 255 ? 255 : t]; }
  if (f_refused) { if (!f_refused_at) f_refused_at = sc_t; if (sc_t - f_refused_at >= 60) sc_done = 1; } else if (sc_t >= 900) sc_done = 1; }
static void flow_band(void) {
  for (int y = band_y0; y < band_y0 + TH; y++) { uint16_t *o = OB + (y - band_y0) * SW;
    if (y >= 10 && y < 210) { const uint16_t *row = fcol + ((y - 10) / 5) * FW; for (int x = 0; x < SW; x++) o[x] = row[x / 5]; } }
  if (f_refused) { frame_box(0, 9, SW, 202, C_BAD); frame_box(1, 10, SW - 2, 200, C_BAD); }
  int k = f_heatk > 18 ? 18 : f_heatk; meter(8, 216, 304, 6, k + 1, 19, f_refused ? C_BAD : C_LIME); }

// ================================================================ 2 BACK: run back, exact beside its float twin, 48 x 48, three dots a place
#define MG 48
#define MN (MG * MG)
#define MSTEPS 300
static int32_t *mb, *mn, *mp, *mn0; static float *gb, *gn, *gp; static int m_k, m_phase, m_home_ex, m_home_fl; static uint16_t *mcol;
static void back_begin(void) {
  mb = (int32_t *)take(MN * 4); mn = (int32_t *)take(MN * 4); mp = (int32_t *)take(MN * 4); mn0 = (int32_t *)take(MN * 4);
  gb = (float *)take(MN * 4); gn = (float *)take(MN * 4); gp = (float *)take(MN * 4); mcol = (uint16_t *)take(2 * MN * 2);
  for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) { int w = (3 - absi(dx)) * (3 - absi(dy));
    mn[(12 + dy) * MG + 12 + dx] += 4000 * w / 9; mn[(30 + dy) * MG + 29 + dx] -= 2500 * w / 9; }
  for (int i = 0; i < MN; i++) { mn0[i] = mn[i]; gn[i] = (float)mn[i]; }
  m_k = 0; m_phase = 0; m_home_ex = m_home_fl = -1; }
static void FAST back_push_ex(const int32_t *a) { for (int y = 0; y < MG; y++) { int ym = ((y + MG - 1) % MG) * MG, yp = ((y + 1) % MG) * MG, yr = y * MG;
  for (int x = 0; x < MG; x++) mp[yr + x] = mouth(a[ym + x] + a[yp + x] + a[yr + (x + MG - 1) % MG] + a[yr + (x + 1) % MG] - 4 * a[yr + x], 8); } }
static void FAST back_push_fl(const float *a) { for (int y = 0; y < MG; y++) { int ym = ((y + MG - 1) % MG) * MG, yp = ((y + 1) % MG) * MG, yr = y * MG;
  for (int x = 0; x < MG; x++) { float l = a[ym + x] + a[yp + x] + a[yr + (x + MG - 1) % MG] + a[yr + (x + 1) % MG] - 4.0f * a[yr + x]; gp[yr + x] = l * 0.125f; } } }
static void back_step(int forward) {
  if (forward) { back_push_ex(mn); for (int i = 0; i < MN; i++) { int32_t nx = 2 * mn[i] - mb[i] + mp[i]; mb[i] = mn[i]; mn[i] = nx; }
    back_push_fl(gn); for (int i = 0; i < MN; i++) { float nx = 2.0f * gn[i] - gb[i] + gp[i]; gb[i] = gn[i]; gn[i] = nx; } }
  else { back_push_ex(mb); for (int i = 0; i < MN; i++) { int32_t pv = 2 * mb[i] - mn[i] + mp[i]; mn[i] = mb[i]; mb[i] = pv; }
    back_push_fl(gb); for (int i = 0; i < MN; i++) { float pv = 2.0f * gb[i] - gn[i] + gp[i]; gn[i] = gb[i]; gb[i] = pv; } } }
static void back_colour(void) {
  if (m_phase < 3) { int32_t hi = 1; for (int i = 0; i < MN; i++) if (absi(mn[i]) > hi) hi = absi(mn[i]);
    for (int i = 0; i < MN; i++) { int32_t v = mn[i], t = isqrt32((int32_t)((int64_t)absi(v) * 65025 / hi)); if (t > 255) t = 255; mcol[i] = v >= 0 ? RAMP_EX[t] : RAMP_FL[t]; }
    float fh = 1.0f; for (int i = 0; i < MN; i++) { float a = gn[i] < 0 ? -gn[i] : gn[i]; if (a > fh) fh = a; }
    for (int i = 0; i < MN; i++) { float a = gn[i] < 0 ? -gn[i] : gn[i]; int32_t t = isqrt32((int32_t)(a * 65025.0f / fh)); if (t > 255) t = 255; mcol[MN + i] = gn[i] >= 0 ? RAMP_EX[t] : RAMP_FL[t]; } }
  else {                                                     // home: what each run left behind, scaled to its own largest leftover
    for (int i = 0; i < MN; i++) mcol[i] = (mn[i] == mn0[i] && mb[i] == 0) ? C_GROUND : C_BAD;
    float fh = 0.0f; for (int i = 0; i < MN; i++) { float a = gn[i] - (float)mn0[i]; if (a < 0) a = -a; if (a > fh) fh = a; }
    for (int i = 0; i < MN; i++) { float a = gn[i] - (float)mn0[i]; if (a < 0) a = -a; int32_t t = fh > 0 ? isqrt32((int32_t)(a * 65025.0f / fh)) : 0; if (t > 255) t = 255;
      mcol[MN + i] = (gn[i] == (float)mn0[i] && gb[i] == 0.0f) ? C_GROUND : RAMP_FL[t < 60 ? 60 : t]; } } }
static void back_frame(void) {
  if (m_phase == 0) { for (int k = 0; k < 2 && m_k < MSTEPS; k++) { back_step(1); m_k++; } if (m_k == MSTEPS) { m_phase = 1; sc_t = 0; } }
  else if (m_phase == 1) { if (sc_t >= 20) { m_phase = 2; } }
  else if (m_phase == 2) { for (int k = 0; k < 2 && m_k > 0; k++) { back_step(0); m_k--; } if (m_k == 0) { m_phase = 3; sc_t = 0;
      m_home_ex = m_home_fl = 0; for (int i = 0; i < MN; i++) { if (mn[i] == mn0[i] && mb[i] == 0) m_home_ex++; if (gn[i] == (float)mn0[i] && gb[i] == 0.0f) m_home_fl++; } } }
  else if (sc_t >= 100) sc_done = 1;
  back_colour();
  lamp[0] = m_home_ex < 0 ? 2 : m_home_ex == MN; lamp[1] = m_home_fl < 0 ? 2 : m_home_fl == MN; lamp[2] = lamp[3] = -1; }
static void back_band(void) {
  for (int y = band_y0; y < band_y0 + TH; y++) { if (y < 22 || y >= 22 + MG * 3) continue; uint16_t *o = OB + (y - band_y0) * SW; int r = (y - 22) / 3;
    const uint16_t *a = mcol + r * MG, *b = mcol + MN + r * MG; for (int x = 0; x < MG * 3; x++) { o[10 + x] = a[x / 3]; o[166 + x] = b[x / 3]; } }
  frame_box(8, 20, MG * 3 + 4, MG * 3 + 4, m_phase == 3 ? (m_home_ex == MN ? C_OK : C_BAD) : C_EX);
  frame_box(164, 20, MG * 3 + 4, MG * 3 + 4, m_phase == 3 ? (m_home_fl == MN ? C_OK : C_BAD) : C_FL);
  meter(8, 176, 304, 6, m_k, MSTEPS, m_phase >= 2 ? C_LIME : C_EX);
  if (m_phase == 3) { meter(8, 190, 148, 10, m_home_ex, MN, C_EX); meter(164, 190, 148, 10, m_home_fl, MN, C_FL); } }

// ================================================================ 3 TURN: three shears against rounding, a 52 x 52 picture, two dots a point
#define TP 52
#define TNP (TP * TP)
#define TG 112
#define TTURNS 25
static int16_t *tx, *ty; static uint8_t *tcol, *tgrid, *tgrid2, *tsh; static int t_k, t_phase, t_round_n, t_P = 1, t_Q = 8, t_home;
static void turn_begin(void) {
  tx = (int16_t *)take(TNP * 2); ty = (int16_t *)take(TNP * 2); tcol = (uint8_t *)take(TNP); tgrid = (uint8_t *)take(TG * TG); tgrid2 = (uint8_t *)take(TG * TG); tsh = (uint8_t *)take(TG * TG);
  for (int j = 0; j < TP; j++) for (int i = 0; i < TP; i++) { int k = j * TP + i, x = i - TP / 2, y = j - TP / 2; tx[k] = (int16_t)x; ty[k] = (int16_t)y;
    int r2 = x * x + y * y; uint8_t c = (uint8_t)(1 + (r2 / 90) % 3); if (y > -4 && y < 3 && x > 0) c = 4; if (x > -3 && x < 3 && y < -6) c = 5; tcol[k] = c;
    tgrid[(y + TG / 2) * TG + x + TG / 2] = c; }
  t_k = 0; t_phase = 0; t_home = -1; t_round_n = TNP; }
static void shear3(int16_t *px, int16_t *py, int P, int Q, int back) {
  int32_t s = 2 * P * Q, d = P * P + Q * Q, x = *px, y = *py;
  if (!back) { x = x - mouth(y * P, Q); y = y + mouth(x * s, d); x = x - mouth(y * P, Q); }
  else { x = x + mouth(y * P, Q); y = y - mouth(x * s, d); x = x + mouth(y * P, Q); }
  *px = (int16_t)x; *py = (int16_t)y; }
static void turn_rounded(int P, int Q, int back) {          // each occupied place goes to its rounded turn; two landing together keep one
  int32_t c = Q * Q - P * P, s = 2 * P * Q, d = P * P + Q * Q; if (back) s = -s; memset(tgrid2, 0, TG * TG); int n = 0;
  for (int j = 0; j < TG; j++) for (int i = 0; i < TG; i++) { uint8_t v = tgrid[j * TG + i]; if (!v) continue; int32_t x = i - TG / 2, y = j - TG / 2;
    int32_t u = mouth(x * c - y * s, d) + TG / 2, w = mouth(x * s + y * c, d) + TG / 2; if (u < 0 || w < 0 || u >= TG || w >= TG) continue; tgrid2[w * TG + u] = v; }
  memcpy(tgrid, tgrid2, TG * TG); for (int k = 0; k < TG * TG; k++) if (tgrid[k]) n++; t_round_n = n; }
static void turn_frame(void) {
  if (sc_t % 3 && t_phase != 1 && t_phase != 3) { /* one turn every third frame */ }
  else if (t_phase == 0) { for (int k = 0; k < TNP; k++) shear3(&tx[k], &ty[k], t_P, t_Q, 0); turn_rounded(t_P, t_Q, 0); if (++t_k == TTURNS) { t_phase = 1; sc_t = 0; } }
  else if (t_phase == 1) { if (sc_t >= 20) t_phase = 2; }
  else if (t_phase == 2) { for (int k = 0; k < TNP; k++) shear3(&tx[k], &ty[k], t_P, t_Q, 1); turn_rounded(t_P, t_Q, 1);
    if (--t_k == 0) { t_phase = 3; sc_t = 0; t_home = 0; for (int j = 0; j < TP; j++) for (int i = 0; i < TP; i++) { int k = j * TP + i; if (tx[k] == i - TP / 2 && ty[k] == j - TP / 2) t_home++; } } }
  else if (sc_t >= 90) sc_done = 1;
  memset(tsh, 0, TG * TG); int dup = 0;
  for (int k = 0; k < TNP; k++) { int u = tx[k] + TG / 2, w = ty[k] + TG / 2; if (u < 0 || w < 0 || u >= TG || w >= TG) continue; if (tsh[w * TG + u]) dup++; tsh[w * TG + u] = tcol[k]; }
  lamp[0] = dup == 0 && (t_home < 0 || t_home == TNP); lamp[1] = t_round_n == TNP; lamp[2] = lamp[3] = -1; }
static uint16_t turn_ink(uint8_t c) { switch (c) { case 1: return C_EX; case 2: return glass(60, 96, 170); case 3: return glass(150, 186, 250); case 4: return C_LIME; case 5: return C_FL; } return C_GROUND; }
static void turn_band(void) {
  uint16_t ink[6]; for (int i = 0; i < 6; i++) ink[i] = turn_ink((uint8_t)i);
  for (int y = band_y0; y < band_y0 + TH; y++) { if (y < 16 || y >= 16 + 2 * 80) continue; uint16_t *o = OB + (y - band_y0) * SW; int j = (y - 16) / 2 + TG / 2 - 40;
    for (int x = 0; x < 160; x++) { int i = x / 2 + TG / 2 - 40; o[x] = ink[tsh[j * TG + i]]; o[160 + x] = ink[tgrid[j * TG + i]]; } }
  rect(159, 16, 2, 160, C_RULE);
  meter(8, 184, 148, 10, TNP, TNP, C_EX); meter(164, 184, 148, 10, t_round_n, TNP, C_BAD);
  meter(8, 202, 304, 6, t_k, TTURNS, t_phase >= 2 ? C_LIME : C_EX); }

// ================================================================ 4 DIGITS: the square root of 2 by averaging, in big whole numbers
static Big *bp, *bq, *bt, *bu, *br; static uint8_t *dg; static int d_step, d_have, d_sure, d_check, d_hold, d_same, d_cap, d_prev;
static void big_set(Big *a, uint32_t v) { memset(a->d, 0, sizeof a->d); a->d[0] = v; a->n = v ? 1 : 0; }
static void big_trim(Big *a) { while (a->n > 0 && a->d[a->n - 1] == 0) a->n--; }
static void big_mul(Big *o, const Big *a, const Big *b) { memset(o->d, 0, sizeof o->d);
  for (int i = 0; i < a->n; i++) { uint64_t c = 0; for (int j = 0; j < b->n; j++) { uint64_t t = (uint64_t)a->d[i] * b->d[j] + o->d[i + j] + c; o->d[i + j] = (uint32_t)t; c = t >> 32; } o->d[i + b->n] = (uint32_t)c; }
  o->n = a->n + b->n; big_trim(o); }
static void big_add(Big *o, const Big *a, const Big *b) { int n = a->n > b->n ? a->n : b->n; uint64_t c = 0;
  for (int i = 0; i < n; i++) { uint64_t t = (uint64_t)(i < a->n ? a->d[i] : 0) + (i < b->n ? b->d[i] : 0) + c; o->d[i] = (uint32_t)t; c = t >> 32; } o->d[n] = (uint32_t)c; o->n = n + 1; big_trim(o); }
static void big_shl1(Big *a) { uint32_t c = 0; for (int i = 0; i < a->n; i++) { uint32_t v = a->d[i]; a->d[i] = (v << 1) | c; c = v >> 31; } if (c) a->d[a->n++] = c; }
static int big_cmp(const Big *a, const Big *b) { if (a->n != b->n) return a->n < b->n ? -1 : 1; for (int i = a->n - 1; i >= 0; i--) if (a->d[i] != b->d[i]) return a->d[i] < b->d[i] ? -1 : 1; return 0; }
static void big_sub(Big *a, const Big *b) { int64_t c = 0; for (int i = 0; i < a->n; i++) { int64_t t = (int64_t)a->d[i] - (i < b->n ? b->d[i] : 0) - c; c = t < 0; a->d[i] = (uint32_t)(t + (c << 32)); } big_trim(a); }
static void big_mul_small(Big *a, uint32_t m) { uint64_t c = 0; for (int i = 0; i < a->n; i++) { uint64_t t = (uint64_t)a->d[i] * m + c; a->d[i] = (uint32_t)t; c = t >> 32; } if (c) a->d[a->n++] = (uint32_t)c; }
static int big_bits(const Big *a) { if (!a->n) return 0; int b = 32 * (a->n - 1); uint32_t t = a->d[a->n - 1]; while (t) { b++; t >>= 1; } return b; }
#define DCOLS 80
#define DROWS 48
#define DMAX (DCOLS * DROWS)
static const uint32_t F32_SQRT2 = 0xB504F3;                // the float nearest the root: 11863283 / 2^23
static uint8_t fdig[24]; static int fdig_n;
static void digits_begin(void) {
  bp = (Big *)take(sizeof(Big)); bq = (Big *)take(sizeof(Big)); bt = (Big *)take(sizeof(Big)); bu = (Big *)take(sizeof(Big)); br = (Big *)take(sizeof(Big)); dg = (uint8_t *)take(DMAX);
  big_set(bp, 1); big_set(bq, 1); d_step = 0; d_have = 0; d_sure = 0; d_check = 2; d_hold = 0; d_same = 1; d_cap = 0; d_prev = 0;
  uint32_t r = F32_SQRT2 - (1u << 23); fdig[0] = 1; fdig_n = 1; while (r && fdig_n < 24) { r *= 10; fdig[fdig_n++] = (uint8_t)(r >> 23); r &= (1u << 23) - 1; } }
static void digits_next_step(void) {                       // x -> (x + 2/x)/2 on p/q: p' = p^2 + 2q^2, q' = 2pq; then check p^2 - 2q^2 = 1
  big_mul(bt, bp, bp); big_mul(bu, bq, bq); big_shl1(bu); Big *np = br; big_add(np, bt, bu);
  big_mul(bt, bp, bq); big_shl1(bt); memcpy(bq, bt, sizeof(Big)); memcpy(bp, np, sizeof(Big)); d_step++;
  big_mul(bt, bp, bp); big_mul(bu, bq, bq); big_shl1(bu); big_set(br, 1); big_add(br, bu, br); d_check = big_cmp(bt, br) == 0;
  int b = big_bits(bq); d_sure = (int)((int64_t)2 * (b - 1) * 30103 / 100000) - 1; if (d_sure < 1) d_sure = 1; if (d_sure > DMAX) { d_sure = DMAX; d_cap = 1; }
  memcpy(br, bp, sizeof(Big)); big_sub(br, bq);               // remainder after the whole part (the root is between 1 and 2)
  d_prev = d_have; d_have = 1; dg[0] = 1; }
static void digits_frame(void) {
  if (d_step == 0 || (d_have >= d_sure && d_hold >= 8 && !d_cap)) { if (d_step < 13) { digits_next_step(); d_hold = 0; } }
  else if (d_have < d_sure) { for (int k = 0; k < DCOLS && d_have < d_sure; k++) { big_mul_small(br, 10); uint8_t v = 0; while (big_cmp(br, bq) >= 0) { big_sub(br, bq); v++; }
      if (d_have < d_prev && dg[d_have] != v) d_same = 0; dg[d_have++] = v; } }
  else d_hold++;
  if (d_cap && d_have >= d_sure && d_hold >= 120) sc_done = 1;
  lamp[0] = d_check; lamp[1] = d_same; lamp[2] = lamp[3] = -1; }
static void digits_band(void) {
  for (int y = band_y0; y < band_y0 + TH; y++) { uint16_t *o = OB + (y - band_y0) * SW;
    if (y >= 8 && y < 8 + DROWS * 4) { int r = (y - 8) / 4, sub = (y - 8) & 3;
      int shown = d_have > d_prev ? d_have : d_prev;
      for (int c = 0; c < DCOLS; c++) { int k = r * DCOLS + c; uint16_t v = k < shown ? RAMP_D[dg[k]] : (k == d_have && d_have < d_sure ? C_LIME : C_GROUND);
        if (sub == 3) v = C_GROUND; o[4 * c] = v; o[4 * c + 1] = v; o[4 * c + 2] = v; o[4 * c + 3] = C_GROUND; } }
    if (y >= 206 && y < 216) { int sub = y - 206;
      int shown = d_have > d_prev ? d_have : d_prev;
      for (int c = 0; c < DCOLS; c++) { uint16_t v = C_GROUND; if (c < fdig_n) v = c >= shown ? C_DIM : (dg[c] == fdig[c] ? C_FL : C_BAD);
        if (sub >= 8) v = C_GROUND; o[4 * c] = v; o[4 * c + 1] = v; o[4 * c + 2] = v; o[4 * c + 3] = C_GROUND; } } }
  meter(8, 220, 304, 4, d_step, 13, C_LIME); }

// ================================================================ 5 CARRY: 1/10 a tick, the carry against a float accumulator
#define CTICKS 65536
#define CCOLS 152
static int32_t c_acc, c_count, c_ticks_lo; static int64_t c_ticks; static float c_facc; static int32_t c_fsent; static int64_t c_miss; static int c_held, c_col;
static uint16_t *c_ex, *c_fl;
static void carry_begin(void) { c_ex = (uint16_t *)take(CCOLS * 2); c_fl = (uint16_t *)take(CCOLS * 2); c_acc = 0; c_count = 0; c_ticks = 0; c_facc = 0.0f; c_fsent = 0; c_miss = 0; c_held = 1; c_col = 0; }
static void carry_frame(void) {
  int32_t pe = 0, pf = 0;
  for (int t = 0; t < CTICKS; t++) {
    int e = 0; c_acc += 1; while (c_acc >= 10) { c_acc -= 10; c_count++; e++; }
    c_facc += 0.1f; int32_t f = (int32_t)c_facc - c_fsent; c_fsent += f;
    if (f != e) c_miss++; pe += e; pf += f; }
  c_ticks += CTICKS; c_held = c_held && ((int64_t)10 * c_count + c_acc == c_ticks) && c_acc >= 0 && c_acc < 10;
  if (c_col < CCOLS) { c_ex[c_col] = (uint16_t)pe; c_fl[c_col] = (uint16_t)(pf > 65535 ? 65535 : pf); c_col++; } else { memmove(c_ex, c_ex + 1, (CCOLS - 1) * 2); memmove(c_fl, c_fl + 1, (CCOLS - 1) * 2); c_ex[CCOLS - 1] = (uint16_t)pe; c_fl[CCOLS - 1] = (uint16_t)pf; }
  if (sc_t >= 360) sc_done = 1;
  lamp[0] = c_held; lamp[1] = c_miss == 0; lamp[2] = lamp[3] = -1; }
static void carry_band(void) {
  // the pulses each frame: 6,554 is the exact count, drawn at two thirds of the height; a float frame above or below shows where it drifts
  for (int y = band_y0; y < band_y0 + TH; y++) { if (y < 12 || y >= 172) continue; uint16_t *o = OB + (y - band_y0) * SW; int h = 172 - y;
    for (int c = 0; c < c_col; c++) { int he = c_ex[c] * 100 / 6554, hf = c_fl[c] * 100 / 6554; uint16_t v = C_GROUND;
      if (h <= hf) v = (c_fl[c] == c_ex[c]) ? C_DIM : C_FL; if (h == he || h == he - 1) v = C_EX; o[8 + 2 * c] = v; o[9 + 2 * c] = v; } }
  rect(8, 172, 304, 1, C_RULE);
  int64_t m = c_miss; int bits = 0; while (m) { bits++; m >>= 1; }
  meter(8, 184, 304, 10, 0, 1, C_EX); meter(8, 200, 304, 10, bits, 26, C_BAD); }

// ================================================================ 6 FLUX: the useful pattern's clauses, 48 patterns, dues rebased
#define XTHETA 60
#define XKAPPA 4
#define XSCALE 840
static Flux *xa, *xb; static int x_books, x_same;
static void flux_add(Flux *f, int32_t C, int32_t c0, int32_t c1, int32_t tk, int32_t vn, int32_t vd) { Pat *q = &f->p[f->n++]; memset(q, 0, sizeof *q); q->C = C; q->c0 = c0; q->c1 = c1; q->take = tk; q->vn = vn; q->vd = vd; }
static int32_t flux_drag(Flux *f, Pat *P) { int32_t D = 0; for (int i = 0; i < f->n; i++) { Pat *Q = &f->p[i]; if (Q == P) continue; int sh = 0;
    if (P->c0 == Q->c0 || P->c0 == Q->c1) sh++; if (P->c1 != P->c0 && (P->c1 == Q->c0 || P->c1 == Q->c1)) sh++; D += sh * Q->L; } return D; }
static void flux_latch(Flux *f, int rebase) {
  Pat *P = &f->p[0]; for (int i = 1; i < f->n; i++) { Pat *q = &f->p[i]; if (q->due < P->due || (q->due == P->due && q->L < P->L)) P = q; }
  int64_t front = P->due; if (front < f->front) f->frontBack = 1; f->front = front;
  int32_t D = flux_drag(f, P);
  if (f->field >= P->take) { f->field -= P->take; P->L += P->take; P->served++; } else { P->refused++; P->flash = 2; }
  P->due += (int64_t)(P->C + P->L + D) * (XSCALE / P->C);
  int32_t v = P->L * P->vn / P->vd; P->L -= v; f->field += v; P->vented += v;
  if (P->L > XTHETA) { int32_t kept = P->L * XKAPPA / 16; f->field += P->L - kept; P->L = kept; P->reconfigs++; P->due = front; P->flash = 1; }
  f->latches++;
  if (rebase) { int64_t lo = f->p[0].due; for (int i = 1; i < f->n; i++) if (f->p[i].due < lo) lo = f->p[i].due; for (int i = 0; i < f->n; i++) f->p[i].due -= lo; f->front = 0; } }
static int flux_books(Flux *f) { int64_t s = f->field; for (int i = 0; i < f->n; i++) s += f->p[i].L; return s == (int64_t)f->G0 - f->drained; }
static void flux_drain(Flux *f, int32_t a) { if (a > f->field) a = f->field; if (a < 0) a = 0; f->field -= a; f->drained += a; }
static void flux_fill(Flux *f) { f->n = 0; f->field = f->G0 = 100 * XN; f->drained = 0; f->front = 0; f->frontBack = 0; f->latches = 0;
  for (int i = 0; i < XN; i++) flux_add(f, i % 4 == 3 ? 1 : 2, i, i + 1, 2 + i % 3, i % 4, 8); }
static void flux_begin(void) { xa = (Flux *)take(sizeof(Flux)); xb = (Flux *)take(sizeof(Flux)); flux_fill(xa); flux_fill(xb); x_books = 1; x_same = 1; }
static void flux_frame(void) {
  for (int i = 0; i < XN; i++) if (xa->p[i].flash) xa->p[i].flash--;
  for (int k = 0; k < 64; k++) { if (sc_t == 150 && k == 0) { flux_drain(xa, xa->field - 4); flux_drain(xb, xb->field - 4); }
    flux_latch(xa, 1); flux_latch(xb, 0); }
  x_books = x_books && flux_books(xa) && flux_books(xb);
  for (int i = 0; i < XN; i++) if (xa->p[i].served != xb->p[i].served || xa->p[i].L != xb->p[i].L || xa->p[i].refused != xb->p[i].refused) x_same = 0;
  if (sc_t >= 300) sc_done = 1;
  lamp[0] = x_books; lamp[1] = !xa->frontBack && !xb->frontBack; lamp[2] = x_same; lamp[3] = -1; }
static void flux_band(void) {
  int32_t hi = 1; for (int i = 0; i < XN; i++) if (xa->p[i].served > hi) hi = xa->p[i].served;
  meter(8, 6, 304, 4, xa->field, xa->G0, C_LIME);
  for (int i = 0; i < XN; i++) { Pat *q = &xa->p[i]; int x = 16 + i * 6, h = (int)((int64_t)q->served * 168 / hi); rect(x, 186 - h, 5, h, C_EX);
    uint16_t c = q->flash == 1 ? C_WHITE : q->flash == 2 ? C_BAD : RAMP_W[q->L * 255 / XTHETA > 255 ? 255 : q->L * 255 / XTHETA]; rect(x, 192, 5, 14, c); } }

// ================================================================ 7 DESIGN: an alphabet for a picture, version 4 (passes, an index, merges in place)
#define DW 80
#define DH 40
#define DCELLS (DW * DH)
#define DLET 1024
#define HS 8192
#define DEMAX DCELLS
#define DPOOL (DEMAX * 4)
static int16_t *dL; static uint8_t *dT, *dcolour, *dbad, *dhasM; static uint32_t *hk; static int16_t *hv; static uint32_t *fk; static int16_t *fv;
static Ent *dE; static int16_t *pool_e, *pool_n, *head, *tail; static int16_t *drep; static int d_ne, d_np, d_nlet, d_phase, d_passes, d_refined, d_letters_now, d_b, d_match, d_row, d_over, d_plant;
static int16_t *dplay; static int32_t d_tests, d_entries;
static uint32_t dkey(int l, int m, int r) { return ((uint32_t)(l + 2) << 21) | ((uint32_t)m << 11) | (uint32_t)(r + 2); }
// open addressing; 0 empty, 1 removed
static int hslot(uint32_t *K, uint32_t k, int want_insert) { uint32_t i = (k * 2654435761u) >> 19, first = 0xFFFFFFFF;
  for (;;) { uint32_t v = K[i]; if (v == 0) return want_insert && first != 0xFFFFFFFF ? (int)first : (int)i; if (v == 1) { if (first == 0xFFFFFFFF) first = i; } else if (v == k) return (int)i; i = (i + 1) & (HS - 1); } }
static int hget(uint32_t *K, int16_t *V, uint32_t k, int16_t *out) { int s = hslot(K, k, 0); if (K[s] == k) { *out = V[s]; return 1; } return 0; }
static void hset(uint32_t *K, int16_t *V, uint32_t k, int16_t v) { int s = hslot(K, k, 0); if (K[s] == k) { V[s] = v; return; } s = hslot(K, k, 1); K[s] = k; V[s] = v; }
static int h_removed;
static void hdel(uint32_t *K, uint32_t k) { int s = hslot(K, k, 0); if (K[s] == k) { K[s] = 1; h_removed++; } }
static int16_t dlook(int16_t v) { while (v >= 0 && drep[v] >= 0) v = drep[v]; return v; }
static void design_target(void) { int cx = DW / 2, cy = DH / 2, k = 12 * DW * DW / (24 * 24); if (k < 1) k = 1;
  for (int r = 0; r < DH; r++) for (int x = 0; x < DW; x++) dT[r * DW + x] = (uint8_t)((((x - cx) * (x - cx) + (r - cy) * (r - cy)) / k) % 2); }
static void design_begin(void) {
  dL = (int16_t *)take(DCELLS * 2); dT = (uint8_t *)take(DCELLS); dcolour = (uint8_t *)take(DLET); dbad = (uint8_t *)take(DLET); dhasM = (uint8_t *)take(DLET);
  hk = (uint32_t *)take(HS * 4); hv = (int16_t *)take(HS * 2); fk = (uint32_t *)take(2048 * 4); fv = (int16_t *)take(2048 * 2);
  dE = (Ent *)take(DEMAX * sizeof(Ent)); pool_e = (int16_t *)take(DPOOL * 2); pool_n = (int16_t *)take(DPOOL * 2); head = (int16_t *)take(DLET * 2); tail = (int16_t *)take(DLET * 2);
  drep = (int16_t *)take(DLET * 2); dplay = (int16_t *)take(DCELLS * 2);
  design_target(); for (int i = 0; i < DCELLS; i++) dL[i] = dT[i]; dcolour[0] = 0; dcolour[1] = 1; d_nlet = 2; d_phase = 0; d_passes = 0; d_over = 0; d_plant = plant;
  for (int i = 0; i < DLET; i++) drep[i] = -1; d_tests = 0; d_match = -1; d_row = 0; }
static int design_pass(void) {                              // one refinement pass: every middle letter whose key meets two children is split by child
  memset(hk, 0, HS * 4); memset(dbad, 0, DLET); int any = 0;
  for (int r = 1; r < DH; r++) for (int x = 0; x < DW; x++) { const int16_t *up = dL + (r - 1) * DW; uint32_t k = dkey(x ? up[x - 1] : -1, up[x], x < DW - 1 ? up[x + 1] : -1); int16_t e;
    if (!hget(hk, hv, k, &e)) hset(hk, hv, k, dL[r * DW + x]); else if (e != dL[r * DW + x]) { dbad[up[x]] = 1; any = 1; } }
  if (!any) return 0;
  memset(fk, 0, 2048 * 4); memset(dhasM, 0, DLET);
  for (int rr = 0; rr < DH - 1; rr++) for (int xx = 0; xx < DW; xx++) { int16_t m = dL[rr * DW + xx]; if (!dbad[m]) continue;
    uint32_t k = ((uint32_t)m << 11 | (uint32_t)dL[(rr + 1) * DW + xx]) + 2; int16_t v; int s = (int)((k * 2654435761u) >> 21);
    while (fk[s] && fk[s] != k) s = (s + 1) & 2047;
    if (fk[s] == k) v = fv[s]; else { if (dhasM[m]) { if (d_nlet >= DLET) { d_over = 1; return 0; } v = (int16_t)d_nlet; dcolour[d_nlet] = dcolour[m]; d_nlet++; } else v = m; dhasM[m] = 1; fk[s] = k; fv[s] = v; }
    dL[rr * DW + xx] = v; }
  d_passes++; return 1; }
static void list_push(int16_t letter, int16_t e) { if (d_np >= DPOOL) { d_over = 1; return; } pool_e[d_np] = e; pool_n[d_np] = -1; if (head[letter] < 0) head[letter] = (int16_t)d_np; else pool_n[tail[letter]] = (int16_t)d_np; tail[letter] = (int16_t)d_np; d_np++; }
static void design_index(void) {                           // the distinct entries, the table, and each letter's list of entries that hold it
  memset(hk, 0, HS * 4); h_removed = 0; d_ne = 0; d_np = 0; for (int i = 0; i < DLET; i++) head[i] = tail[i] = -1;
  for (int r = 1; r < DH; r++) for (int x = 0; x < DW; x++) { const int16_t *up = dL + (r - 1) * DW; int16_t q[4] = {(int16_t)(x ? up[x - 1] : -1), up[x], (int16_t)(x < DW - 1 ? up[x + 1] : -1), dL[r * DW + x]};
    uint32_t k = dkey(q[0], q[1], q[2]); int16_t e; if (hget(hk, hv, k, &e)) continue; hset(hk, hv, k, q[3]);
    Ent *E = &dE[d_ne]; memcpy(E->q, q, sizeof q); E->dead = 0;
    for (int i = 0; i < 4; i++) { int16_t v = q[i]; if (v < 0) continue; int dupl = 0; for (int j = 0; j < i; j++) if (q[j] == v) dupl = 1; if (!dupl) list_push(v, (int16_t)d_ne); }
    d_ne++; }
  d_entries = d_ne; }
static int design_test(int16_t b, int16_t a) {             // can b become a? only entries holding b can collide
  memset(fk, 0, 2048 * 4);
  for (int p = head[b]; p >= 0; p = pool_n[p]) { Ent *E = &dE[pool_e[p]]; if (E->dead) continue; int16_t f[4]; for (int i = 0; i < 4; i++) f[i] = E->q[i] == b ? a : E->q[i];
    uint32_t k = dkey(f[0], f[1], f[2]); int s = (int)((k * 2654435761u) >> 21); while (fk[s] && fk[s] != k) s = (s + 1) & 2047;
    if (fk[s] == k) { if (fv[s] != f[3]) return 0; continue; } fk[s] = k; fv[s] = f[3];
    int16_t old; if (hget(hk, hv, k, &old)) { int16_t fo = old == b ? a : old; if (fo != f[3]) return 0; } }
  return 1; }
static void design_merge(int16_t b, int16_t a) {
  for (int p = head[b]; p >= 0; p = pool_n[p]) { Ent *E = &dE[pool_e[p]]; if (!E->dead) hdel(hk, dkey(E->q[0], E->q[1], E->q[2])); }
  int p = head[b]; head[b] = tail[b] = -1;                  // b's nodes move onto a's list (relinked, never copied), so the pool never grows
  while (p >= 0) { int nx = pool_n[p]; int16_t ei = pool_e[p]; Ent *E = &dE[ei];
    if (!E->dead) { int had = 0; for (int i = 0; i < 4; i++) if (E->q[i] == a) had = 1; for (int i = 0; i < 4; i++) if (E->q[i] == b) E->q[i] = a;
      uint32_t k = dkey(E->q[0], E->q[1], E->q[2]); int16_t x;
      if (hget(hk, hv, k, &x)) E->dead = 1;
      else { hset(hk, hv, k, E->q[3]); if (!had) { pool_n[p] = -1; if (head[a] < 0) head[a] = (int16_t)p; else pool_n[tail[a]] = (int16_t)p; tail[a] = (int16_t)p; } } }
    p = nx; }
  if (h_removed > HS / 4) { memset(hk, 0, HS * 4); h_removed = 0;            // too many removed slots: the table again, from the live entries (each holds its key)
    for (int e = 0; e < d_ne; e++) if (!dE[e].dead) hset(hk, hv, dkey(dE[e].q[0], dE[e].q[1], dE[e].q[2]), dE[e].q[3]); } }
static int design_count(void) { static uint8_t seen[DLET]; memset(seen, 0, sizeof seen); int n = 0; for (int i = 0; i < DCELLS; i++) { int16_t v = dlook(dL[i]); if (!seen[v]) { seen[v] = 1; n++; } } return n; }
static void design_frame(void) {
  if (d_phase == 0) { if (sc_t % 3 == 0) { if (!design_pass()) { d_refined = design_count();
#ifdef DESK_DEBUG
      { uint32_t h = 2166136261u; for (int i = 0; i < DCELLS; i++) h = (h ^ (uint16_t)dL[i]) * 16777619u; fprintf(stderr, "refL %u\n", h); }
#endif
 d_letters_now = d_refined; design_index(); d_phase = 1; d_b = d_nlet - 1; } } }
  else if (d_phase == 1) {                                   // squeeze: b from the top letter down, a from the bottom up, first that passes
    int budget = 40; static uint8_t present[DLET];
    if (d_b == d_nlet - 1) { memset(present, 0, sizeof present); for (int i = 0; i < DCELLS; i++) present[dL[i]] = 1; }
    while (budget-- > 0 && d_b >= 0) { int16_t b = (int16_t)d_b--; if (!present[b] || drep[b] >= 0) continue;
      for (int16_t a = 0; a < b; a++) { if (!present[a] || drep[a] >= 0 || dcolour[a] != dcolour[b]) continue; d_tests++;
        if (d_plant || design_test(b, a)) {
#ifdef DESK_DEBUG
          fprintf(stderr, "%d>%d ", b, a);
#endif
          drep[b] = a; design_merge(b, a); break; } } }
    d_letters_now = design_count();
    if (d_b < 0) { for (int i = 0; i < DCELLS; i++) dL[i] = dlook(dL[i]);
      d_entries = 0; for (int k = 0; k < HS; k++) if (hk[k] > 1) d_entries++;
      for (int x = 0; x < DW; x++) dplay[x] = dL[x]; d_row = 1; d_match = 0; for (int x = 0; x < DW; x++) if (dcolour[dplay[x]] == dT[x]) d_match++; d_phase = 2; } }
  else if (d_phase == 2) { for (int k = 0; k < 2 && d_row < DH; k++, d_row++) { const int16_t *up = dplay + (d_row - 1) * DW;
      for (int x = 0; x < DW; x++) { int16_t v; if (!hget(hk, hv, dkey(x ? up[x - 1] : -1, up[x], x < DW - 1 ? up[x + 1] : -1), &v)) v = 0; dplay[d_row * DW + x] = v; if (dcolour[v] == dT[d_row * DW + x]) d_match++; } }
    if (d_row >= DH) { d_phase = 3; sc_t = 0; } }
  else if (sc_t >= 100) sc_done = 1;
  lamp[0] = !d_over; lamp[1] = d_phase < 3 ? 2 : d_match == DCELLS; lamp[2] = lamp[3] = -1; }
static uint16_t letter_ink(int16_t v) { uint32_t h = ((uint32_t)v * 137u) % 360u; int c = dcolour[v] ? 230 : 70, s = dcolour[v] ? 120 : 50;
  int seg = h / 60, f = (h % 60) * 255 / 60, lo = c - s, up = c, mid1 = lo + (up - lo) * f / 255, mid2 = up - (up - lo) * f / 255;
  switch (seg) { case 0: return glass(up, mid1, lo); case 1: return glass(mid2, up, lo); case 2: return glass(lo, up, mid1); case 3: return glass(lo, mid2, up); case 4: return glass(mid1, lo, up); default: return glass(up, lo, mid2); } }
static void design_band(void) {
  for (int y = band_y0; y < band_y0 + TH; y++) { uint16_t *o = OB + (y - band_y0) * SW;
    if (y >= 6 && y < 86) { int r = (y - 6) / 2; for (int x = 0; x < 160; x++) { int c = x / 2; o[x] = dT[r * DW + c] ? C_EX : C_DEEP;
        uint16_t v = C_GROUND; if (d_phase >= 2 && r < d_row) { int16_t L = dplay[r * DW + c]; v = dcolour[L] != dT[r * DW + c] ? C_BAD : (dcolour[L] ? C_EX : C_DEEP); } o[160 + x] = v; } }
    if (y >= 100 && y < 220) { int r = (y - 100) / 3; for (int x = 40; x < 280; x++) { int c = (x - 40) / 3; o[x] = letter_ink(dlook(dL[r * DW + c])); } } }
  rect(159, 6, 2, 80, C_RULE);
  meter(8, 90, 304, 5, d_letters_now ? d_letters_now : d_nlet, d_refined ? d_refined : (d_nlet > 2 ? d_nlet : 2), C_LIME); }

// ================================================================ the strip, the show, the frame
static void strip_band(void) {
  rect(0, 228, SW, 12, C_DEEP);
  for (int i = 0; i < NS; i++) rect(8 + i * 14, 231, 10, 6, i == scene ? C_LIME : C_DIM);
  if (plant) rect(110, 231, 6, 6, C_BAD);
  for (int i = 0; i < 4; i++) { if (lamp[i] < 0) continue; uint16_t c = lamp[i] == 1 ? C_OK : lamp[i] == 0 ? C_BAD : C_DIM; rect(SW - 16 - (3 - i) * 16, 230, 12, 8, c); }
  if (held) rect(130, 231, 6, 6, C_WHITE); }
static void scene_begin(int s) {
  scene = s; sc_t = 0; sc_done = 0; arena_used = 0; for (int i = 0; i < 4; i++) lamp[i] = -1;
  switch (s) { case S_FLOW: flow_begin(); break; case S_BACK: back_begin(); break; case S_TURN: turn_begin(); break; case S_DIGITS: digits_begin(); break;
    case S_CARRY: carry_begin(); break; case S_FLUX: flux_begin(); break; default: design_begin(); break; } }
static void scene_frame(void) {
  switch (scene) { case S_FLOW: flow_frame(); break;
    case S_BACK: back_frame(); break; case S_TURN: turn_frame(); break; case S_DIGITS: digits_frame(); break; case S_CARRY: carry_frame(); break; case S_FLUX: flux_frame(); break; default: design_frame(); break; }
  sc_t++; }
static void scene_band(void) {
  for (int k = 0; k < SW * TH; k++) OB[k] = C_GROUND;
  switch (scene) { case S_FLOW: flow_band(); break; case S_BACK: back_band(); break; case S_TURN: turn_band(); break; case S_DIGITS: digits_band(); break;
    case S_CARRY: carry_band(); break; case S_FLUX: flux_band(); break; default: design_band(); break; }
  if (band_y0 + TH > 228) strip_band(); }
// the ghost's order: every machine, then the two plants
static const int8_t ORDER[] = {S_FLOW, S_BACK, S_TURN, S_DIGITS, S_CARRY, S_FLUX, S_DESIGN, S_FLOW, S_DESIGN};
static const int8_t ORDER_PLANT[] = {0, 0, 0, 0, 0, 0, 0, 1, 1};
static int order_i;
static void show_next(void) { order_i = (order_i + 1) % (int)sizeof ORDER; if (order_i == 0) round_n++; plant = ORDER_PLANT[order_i]; scene_begin(ORDER[order_i]); }

// ---------------------------------------------------------------- hands (board only)
#ifdef ON_BOARD
static int pa, pb, pc, pp, ma, mb_, mc, mp_;
static void hands(void) {
  int a = !digitalRead(PIN_A), b = !digitalRead(PIN_B), c = !digitalRead(PIN_C), p = !digitalRead(PIN_JSW); int sx = analogRead(PIN_VRX) - 2048;
#ifdef JOY_FLIP_X
  sx = -sx;
#endif
  if (a && !pa) { ghost = 0; held = 0; order_i = (int)(sizeof ORDER) - 1; for (int i = 0; i < (int)sizeof ORDER; i++) if (ORDER[i] == scene && !ORDER_PLANT[i]) order_i = i; plant = 0;
    int nx = (scene + 1) % NS; for (int i = 0; i < (int)sizeof ORDER; i++) if (ORDER[i] == nx && !ORDER_PLANT[i]) order_i = i; scene_begin(nx); }
  if (b && !pb && (scene == S_FLOW || scene == S_DESIGN)) { ghost = 0; plant = !plant; scene_begin(scene); }
  if (c && !pc) { held = !held; ghost = 0; }
  if (p && !pp) scene_begin(scene);
  static int stick_cd; if (stick_cd) stick_cd--;
  if (!stick_cd && (sx > 1200 || sx < -1200)) { stick_cd = 12; ghost = 0; int d = sx > 0 ? 1 : -1;
    if (scene == S_FLOW && !f_refused) { f_heatk += d; if (f_heatk < 0) f_heatk = 0; if (f_heatk > 18) f_heatk = 18; f_heat = 3000 << f_heatk; }
    if (scene == S_TURN && t_k == 0) { t_Q += d; if (t_Q < 3) t_Q = 3; if (t_Q > 16) t_Q = 16; } }
  pa = a; pb = b; pc = c; pp = p; (void)ma; (void)mb_; (void)mc; (void)mp_; }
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
void frame(void) {
  uint32_t c0 = cyc(); f_bytes = 0; f_tiles = 0;
#ifdef ON_BOARD
  hands();
#endif
  if (!held || scene == S_FLOW) scene_frame();
  if (sc_done && !held) { if (ghost) show_next(); else scene_begin(scene == S_FLOW && f_refused ? S_FLOW : scene); }
  uint32_t c1 = cyc(); wire_print = 0x811c9dc5u;
  for (int b = 0; b < NTY; b++) { band_y0 = b * TH; int s = (int)(slot_n++ & 1); OB = RB[s]; m_wait(s); scene_band(); send_band(b, OB); m_fence(s); }
  uint32_t c2 = cyc(); c_world = c1 - c0; c_draw = c2 - c1; frame_n++; }
static uint32_t glass_print(void) { return wire_print; }
static void say_line(char *b, int n) { snprintf(b, n, "scene %d plant %d t %d lamps %d %d %d %d", scene, plant, sc_t, lamp[0], lamp[1], lamp[2], lamp[3]); }
// the checks the chip runs on itself at boot, against figures computed by the Python library and the JavaScript bench
static uint32_t chk_flow; static int32_t chk_flux[4][5], chk_flux_field; static int chk_design[4], chk_plant_match, chk_digits_ok; static char chk_digits[64];
static void self_checks(void) {
  arena_used = 0; flow_new(); for (int k = 0; k < 300; k++) flow_latch(); chk_flow = flow_print();
  arena_used = 0; { Flux *f = (Flux *)take(sizeof(Flux)); f->n = 0; f->field = f->G0 = 400; f->drained = 0; f->front = 0; f->frontBack = 0;
    flux_add(f, 2, 0, 1, 2, 1, 2); flux_add(f, 2, 1, 2, 3, 1, 4); flux_add(f, 2, 2, 3, 3, 0, 1); flux_add(f, 1, 9, 9, 2, 1, 8);
    for (int k = 0; k < 2000; k++) { if (k == 1000) flux_drain(f, f->field - 4); flux_latch(f, 0); }
    for (int i = 0; i < 4; i++) { chk_flux[i][0] = f->p[i].served; chk_flux[i][1] = f->p[i].refused; chk_flux[i][2] = f->p[i].reconfigs; chk_flux[i][3] = f->p[i].L; } chk_flux_field = f->field; }
  for (int pl = 0; pl < 2; pl++) { arena_used = 0; plant = pl; design_begin(); int guard = 0; while (d_phase < 3 && guard++ < 100000) { sc_t = 0; design_frame(); }
    if (!pl) { chk_design[0] = d_refined + 10000 * d_over; chk_design[1] = design_count(); chk_design[2] = d_entries; chk_design[3] = d_match; } else chk_plant_match = d_match; }
  plant = 0;
  arena_used = 0; digits_begin(); for (int s = 0; s < 6; s++) digits_next_step(); chk_digits_ok = d_check;
  { int n = 0; memcpy(br, bp, sizeof(Big)); big_sub(br, bq); for (int k = 0; k < 40; k++) { big_mul_small(br, 10); uint8_t v = 0; while (big_cmp(br, bq) >= 0) { big_sub(br, bq); v++; } chk_digits[n++] = (char)('0' + v); } chk_digits[n] = 0; } }
static void say_checks(char *b, int n) {
  snprintf(b, n, "CHECKS arena %u/%u refused %u flow64 %u flux %ld,%ld,%ld,%ld %ld,%ld,%ld,%ld %ld,%ld,%ld,%ld %ld,%ld,%ld,%ld field %ld design %d %d %d %d plant %d sqrt2step6 %d 1.%s",
    (unsigned)arena_peak, (unsigned)ARENA_BYTES, (unsigned)arena_refused, (unsigned)chk_flow, (long)chk_flux[0][0], (long)chk_flux[0][1], (long)chk_flux[0][2], (long)chk_flux[0][3], (long)chk_flux[1][0], (long)chk_flux[1][1], (long)chk_flux[1][2], (long)chk_flux[1][3],
    (long)chk_flux[2][0], (long)chk_flux[2][1], (long)chk_flux[2][2], (long)chk_flux[2][3], (long)chk_flux[3][0], (long)chk_flux[3][1], (long)chk_flux[3][2], (long)chk_flux[3][3], (long)chk_flux_field,
    chk_design[0], chk_design[1], chk_design[2], chk_design[3], chk_plant_match, chk_digits_ok, chk_digits); }

#ifdef DESK
static uint32_t desk_expected_print(void) { uint32_t h = 0x811c9dc5u;
  for (int b = 0; b < NTY; b++) for (int k = 0; k < SW * TH; k++) { uint16_t v = SHOWN[b][k]; v = (uint16_t)((v >> 8) | (v << 8)); h = (h ^ (v & 255)) * 0x01000193u; h = (h ^ (v >> 8)) * 0x01000193u; } return h; }
static void desk_line(void) { char b[160]; say_line(b, sizeof b); printf("%s", b); }
static void desk_books(void) { char b[400]; say_checks(b, sizeof b); printf("%s\n", b); }
#endif
void setup(void) {
#if !defined(DESK) && FRAMES > 0
  Serial0.begin(921600);
#elif defined(ON_BOARD)
  Serial.begin(115200); delay(300);
#endif
  STAGE("MISERU 1 boot\n");
  for (int i = 0; i < 2; i++) RB[i] = (uint16_t *)HEAP_DMA(SW * TH * 2);
  grow_colours();
  self_checks();
  { char b[400]; say_checks(b, sizeof b); STAGE("%s\n", b); }
#ifdef ON_BOARD
  pinMode(PIN_A, INPUT_PULLUP); pinMode(PIN_B, INPUT_PULLUP); pinMode(PIN_C, INPUT_PULLUP); pinMode(PIN_JSW, INPUT_PULLUP);
#endif
  panel_begin();
  order_i = 0; plant = 0; scene_begin(S_FLOW); }
#ifndef DESK
static uint32_t rep_n, rep_sum, rep_max, last_us;
void loop(void) {
#if FRAMES == 0 && !defined(MOUTH_FIFO)
  uint32_t now = micros(), us = last_us ? now - last_us : 0; last_us = now;
#endif
  frame();
#if FRAMES > 0
  { char b[160]; say_line(b, sizeof b); Serial0.printf("F %u glass %08x world %u draw %u bytes %u %s\n", (unsigned)frame_n, (unsigned)glass_print(), (unsigned)c_world, (unsigned)c_draw, (unsigned)f_bytes, b); }
  if (frame_n >= FRAMES) { m_wait_all(); Serial0.printf("STACK free %u words\n", (unsigned)uxTaskGetStackHighWaterMark(NULL)); Serial0.printf("HEAP free %u\n", (unsigned)ESP.getFreeHeap()); Serial0.printf("DONE\n"); while (1) delay(1000); }
#elif defined(ON_BOARD)
  if (us) { rep_sum += us; if (us > rep_max) rep_max = us; }
  if (++rep_n >= 200) { Serial.printf("MISERU REAL frame avg %u us worst %u us | scene %d lamps %d %d %d %d\n", (unsigned)(rep_sum / rep_n), (unsigned)rep_max, scene, lamp[0], lamp[1], lamp[2], lamp[3]); rep_n = 0; rep_sum = 0; rep_max = 0; }
#endif
}
#endif
