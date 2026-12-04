// KIKU (聞く, listen): where is the robot? The Uno's glass is the answer: every lit dot is a place it could be.
// Uno R3 + Jaycar XC3728 1.3" SH1106 OLED on SPI (SCK D13, MOSI D11, CS D10, DC D9, RST D8) + KY-023 stick (VRx A0, VRy A1, SW D2).
// Three beacons on the walls range the robot, one at a time, as an ultrasound or light-positioning system would. Every range comes
// with its bound: the true distance is within E of the reading. A ping keeps exactly the dots whose distance fits (squared distance,
// walked along each row as a reading (value, rate): no root). A move shifts the set by the move asked for and widens it by one dot,
// the most a wheel can slip. So the robot's true place is in the set at every latch, by construction; the chip checks it anyway.
// DOCKED lights only when every place the robot could be is inside the dock: a guarantee, not an estimate.
// When a ping fits no place at all, the set is empty: that proves something went past the bounds (here: the robot was picked up
// and moved). It starts again from anywhere.
// The show plays by itself. Hands: the stick drives the robot. Press: pick it up and put it somewhere else.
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
// ================================================================ the room, the beacons, the robot
// The room is the glass below the top line: x 0..127, y 8..63 (pages 1..7). Page 0 is the words.
#define RY0 8
#define E 7                                                    // every range is good to E quarter-dots (1 3/4 dots)
static const uint8_t BX[3] = {3, 124, 64}, BY[3] = {10, 10, 61};
static int16_t tx = 18, ty = 50;                               // where the robot really is (the chip knows; the belief does not use it)
static uint32_t rng = 0x2545F491u;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static uint16_t isqrt32(uint32_t v) { uint32_t r = 0, b = 1UL << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (uint16_t)r; }
// a ping: the beacon hears the robot at its true distance, read in quarter dots, floored, plus noise inside the bound
static int16_t ping_m;                                         // the last reading, quarter dots
static uint8_t ping_b;
static int16_t ping(uint8_t b) { int32_t dx = tx - BX[b], dy = ty - BY[b]; uint32_t d2 = (uint32_t)(16L * (dx * dx + dy * dy)); int16_t n = (int16_t)(rnd() % (2 * E - 1)) - (E - 1); return (int16_t)(isqrt32(d2) + n); }

// ================================================================ the belief (the glass itself)
static uint8_t KB;                                             // a planted fault can make the bound claimed tighter than the noise
#ifdef KIKU_PLANT
#define CLAIMED (E - 2)
#else
#define CLAIMED E
#endif
static uint16_t places;                                        // lit dots: places the robot could be
static void anywhere(void) { memset(G + 128, 0xFF, 1024 - 128); }
static uint16_t count_places(void) { uint16_t n = 0; for (uint16_t i = 128; i < 1024; i++) { uint8_t b = G[i]; while (b) { n += b & 1; b >>= 1; } } return n; }
// keep only the dots whose distance to beacon b fits the reading: (m - E)^2 <= 16 d^2 <= (m + E)^2
static int16_t bx0, bx1, by0, by1;                             // the set's bounding box
static void bounds(void);
static void cut(uint8_t b, int16_t m) {                         // walked only over the set's bounding box
  int32_t lo = m - CLAIMED; if (lo < 0) lo = 0; lo = lo * lo; int32_t hi = (int32_t)(m + CLAIMED) * (m + CLAIMED);
  bounds(); if (bx1 < bx0) return;
  for (int16_t y = by0; y <= by1; y++) {
    uint8_t p = (uint8_t)(y >> 3), mask = (uint8_t)(1 << (y & 7)); int16_t dy = (int16_t)(y - BY[b]), dx = (int16_t)(bx0 - BX[b]);
    int32_t d2 = (int32_t)dx * dx + (int32_t)dy * dy, rate = 2 * (int32_t)dx + 1;   // the squared distance at the box's left edge, and its rate along the row
    uint8_t *row = G + p * 128;
    for (int16_t x = bx0; x <= bx1; x++) {
      if (row[x] & mask) { int32_t q = d2 << 4; if (q < lo || q > hi) row[x] &= (uint8_t)~mask; }
      d2 += rate; rate += 2; } } }
// a move asked for: shift the set (dx, dy each -1, 0 or 1), then widen it by one dot every way (the most a wheel slips)
static void shift_x(int8_t dx) { if (!dx) return; for (uint8_t p = 1; p < 8; p++) { uint8_t *r = G + p * 128; if (dx > 0) { memmove(r + 1, r, 127); r[0] = 0; } else { memmove(r, r + 1, 127); r[127] = 0; } } }
static void shift_y(int8_t dy) { if (!dy) return;
  for (uint8_t x = 0; x < 128; x++) { if (dy > 0) { uint8_t carry = 0; for (uint8_t p = 1; p < 8; p++) { uint8_t b = G[p * 128 + x]; G[p * 128 + x] = (uint8_t)((b << 1) | carry); carry = b >> 7; } }
    else { uint8_t carry = 0; for (uint8_t p = 7; p >= 1; p--) { uint8_t b = G[p * 128 + x]; G[p * 128 + x] = (uint8_t)((b >> 1) | (carry << 7)); carry = b & 1; } } } }
static void widen(void) {
  for (uint8_t p = 1; p < 8; p++) { uint8_t *r = G + p * 128, prev = 0; for (uint8_t x = 0; x < 128; x++) { uint8_t b = r[x], next = x < 127 ? r[x + 1] : 0; r[x] = (uint8_t)(prev | b | next); prev = b; } }
  for (uint8_t x = 0; x < 128; x++) { uint8_t up = 0; for (uint8_t p = 1; p < 8; p++) { uint8_t b = G[p * 128 + x], dn = p < 7 ? G[(p + 1) * 128 + x] : 0;
      G[p * 128 + x] = (uint8_t)(b | (b << 1) | (b >> 1) | (up >> 7) | (uint8_t)(dn << 7)); up = b; } } }
static uint8_t lit(int16_t x, int16_t y) { return (uint16_t)x < 128 && y >= RY0 && y < 64 && (G[x + ((y >> 3) << 7)] >> (y & 7) & 1); }
static void bounds(void) { bx0 = 127; bx1 = 0; by0 = 63; by1 = RY0;
  for (uint8_t p = 1; p < 8; p++) for (uint8_t x = 0; x < 128; x++) { uint8_t b = G[p * 128 + x]; if (!b) continue; if (x < bx0) bx0 = x; if (x > bx1) bx1 = x;
    for (uint8_t k = 0; k < 8; k++) if (b >> k & 1) { int16_t y = (int16_t)(p * 8 + k); if (y < by0) by0 = y; if (y > by1) by1 = y; } } }
static uint8_t touches_x(int8_t dx) { return dx < 0 ? bx0 <= 0 : dx > 0 ? bx1 >= 127 : 0; }
static uint8_t touches_y(int8_t dy) { return dy < 0 ? by0 <= RY0 : dy > 0 ? by1 >= 63 : 0; }

// ================================================================ the dock, the show
#define DX0 104
#define DX1 119
#define DY0 30
#define DY1 43
static uint8_t in_dock(void) { return places && bx0 >= DX0 && bx1 <= DX1 && by0 >= DY0 && by1 <= DY1; }
enum { PH_FIND, PH_DRIVE, PH_DOCKED, PH_LIFTED, PH_LOST };
static uint8_t phase, show = 1, pings_since, by_hand; static uint16_t ph_frames, idle; static uint32_t latch_n, frame_n, broken, empties;   // by_hand: moved outside the bounds since the last fresh start (no guarantee claimed)
static uint8_t drop_n;                                         // the show's next drop: where the robot is put down
static const int16_t DROP[3][2] = {{18, 50}, {50, 28}, {30, 18}};
static const uint8_t BSEQ[3] = {2, 0, 1};                     // the beacons take turns: bottom, left, right (a find starts again at the bottom)
static uint8_t ping_k;
static void start_find(void) { anywhere(); places = count_places(); phase = PH_FIND; ph_frames = 0; pings_since = 0; ping_k = 0; by_hand = 0; }
static int8_t sgn(int16_t v) { return (int8_t)((v > 0) - (v < 0)); }
// one latch: a move (asked for, refused where the set touches a wall), then a ping from the next beacon
static void latch(int8_t ax, int8_t ay) {
  bounds(); if (touches_x(ax)) ax = 0; if (touches_y(ay)) ay = 0;
  int8_t sx = 0, sy = 0; uint32_t r = rnd(); if ((r & 7) == 0) { if (r & 8) sx = (r & 16) ? 1 : -1; else sy = (r & 16) ? 1 : -1; }   // the wheels slip, now and then, a dot at most
  tx += ax + sx; ty += ay + sy; if (tx < 0) tx = 0; if (tx > 127) tx = 127; if (ty < RY0) ty = RY0; if (ty > 63) ty = 63;
  shift_x(ax); shift_y(ay); widen();
  ping_b = BSEQ[ping_k % 3]; ping_k++; ping_m = ping(ping_b); cut(ping_b, ping_m); latch_n++; pings_since++;
  places = count_places();
  if (places && !by_hand && !lit(tx, ty)) broken++;            // the guarantee, checked: the true place is in the set (inside the bounds)
  if (!places) empties++; }
static void step_show(void) {
  ph_frames++;
  if (phase == PH_FIND) { if (ph_frames % 14 == 0) latch(0, 0); if (!places) { phase = PH_LOST; ph_frames = 0; } else if (pings_since >= 9) { phase = PH_DRIVE; ph_frames = 0; } return; }
  if (phase == PH_DRIVE) { bounds(); int16_t cx = (bx0 + bx1) / 2, cy = (by0 + by1) / 2; latch(sgn((DX0 + DX1) / 2 - cx), sgn((DY0 + DY1) / 2 - cy));
    if (!places) { phase = PH_LOST; ph_frames = 0; return; } bounds(); if (in_dock()) { phase = PH_DOCKED; ph_frames = 0; } return; }
  if (phase == PH_DOCKED) { if (ph_frames % 6 == 0) { latch(0, 0); if (!places) { phase = PH_LOST; ph_frames = 0; return; } }
    if (show && ph_frames >= 90) { drop_n = (uint8_t)((drop_n + 1) % 3); tx = DROP[drop_n][0]; ty = DROP[drop_n][1]; by_hand = 1; phase = PH_LIFTED; ph_frames = 0; } return; }
  if (phase == PH_LIFTED) { if (ph_frames % 10 == 0) latch(0, 0); if (!places) { phase = PH_LOST; ph_frames = 0; } return; }
  if (phase == PH_LOST) { if (ph_frames >= 50) start_find(); return; } }

// ---------------------------------------------------------------- hands
#ifdef __AVR__
static int8_t stick(uint8_t pin) { int16_t v = (int16_t)analogRead(pin) - 511; return v > 200 ? 1 : v < -200 ? -1 : 0; }
static uint8_t was_down = 1;
static void hands(void) {
  int8_t sx = stick(A0), sy = stick(A1); uint8_t down = !digitalRead(2), click = down && !was_down; was_down = down;
#ifdef FLIP_X
  sx = (int8_t)-sx;
#endif
#ifdef FLIP_Y
  sy = (int8_t)-sy;
#endif
  if (sx || sy || down) { idle = 0; show = 0; } else if (!show && ++idle > 450) show = 1;
  if (show) return;
  if (click) { tx = (int16_t)(rnd() % 120 + 4); ty = (int16_t)(rnd() % 50 + 10); by_hand = 1; phase = PH_LIFTED; ph_frames = 0; return; }
  if (phase == PH_FIND || phase == PH_LOST) return;
  if ((sx || sy) && (frame_n & 1)) { latch(sx, sy); if (!places) { phase = PH_LOST; ph_frames = 0; } else { bounds(); phase = in_dock() ? PH_DOCKED : PH_DRIVE; } }
  else if (frame_n % 8 == 0) { latch(0, 0); if (!places) { phase = PH_LOST; ph_frames = 0; } } }
#else
static void hands(void) { }
#endif

// ---------------------------------------------------------------- the picture: overlays are XORed on, sent, and XORed off again, so the belief is never touched
static void flip(int16_t x, int16_t y) { if ((uint16_t)x < 128 && y >= RY0 && y < 64) G[x + ((y >> 3) << 7)] ^= (uint8_t)(1 << (y & 7)); }
static void ring(int16_t cx, int16_t cy, int16_t r) {          // the reading's ring (midpoint rule: whole numbers), every other dot
  int16_t x = r, y = 0, err = 1 - r; uint8_t k = 0;
  while (x >= y) { if (!(k++ & 1)) { flip(cx + x, cy + y); flip(cx - x, cy + y); flip(cx + x, cy - y); flip(cx - x, cy - y); if (x != y) { flip(cx + y, cy + x); flip(cx - y, cy + x); flip(cx + y, cy - x); flip(cx - y, cy - x); } }
    y++; if (err < 0) err += 2 * y + 1; else { x--; err += 2 * (y - x) + 1; } } }
static void overlays(void) {
  for (uint8_t b = 0; b < 3; b++) { flip(BX[b], BY[b]); flip(BX[b] - 1, BY[b]); flip(BX[b] + 1, BY[b]); flip(BX[b], BY[b] - 1); flip(BX[b], BY[b] + 1); flip(BX[b] - 2, BY[b]); flip(BX[b] + 2, BY[b]); flip(BX[b], BY[b] - 2); flip(BX[b], BY[b] + 2); }
  for (int16_t x = DX0 - 1; x <= DX1 + 1; x += 2) { flip(x, DY0 - 1); flip(x, DY1 + 1); } for (int16_t y = DY0 + 1; y <= DY1; y += 2) { flip(DX0 - 1, y); flip(DX1 + 1, y); }
  if (latch_n && (phase == PH_FIND || phase == PH_LIFTED)) ring(BX[ping_b], BY[ping_b], (int16_t)((ping_m + 2) >> 2));
  if ((frame_n >> 3) & 1) { flip(tx, ty - 2); flip(tx, ty + 2); flip(tx - 2, ty); flip(tx + 2, ty); } }   // the true place, shown blinking (the chip's knowledge, not the belief's)
static void top_line(void) {
  memset(G, 0, 128); char a[24], b[12];
  if (broken) { words(0, 0, "GUARANTEE BROKEN!", 1); return; }
  commas(b, places);
  if (phase == PH_FIND) { if (latch_n == 0 || pings_since == 0) words(0, 0, "WHERE AM I? ANYWHERE", 1); else if (pings_since == 1) words(0, 0, "1 PING: A RING", 1); else if (pings_since == 2) { strcpy(a, "2 PINGS: "); strcat(a, b); strcat(a, " FIT"); words(0, 0, a, 1); } else { strcpy(a, b); strcat(a, " PLACES LEFT"); words(0, 0, a, 1); } }
  else if (phase == PH_DRIVE) { strcpy(a, "TO THE DOCK: "); strcat(a, b); words(0, 0, a, 1); }
  else if (phase == PH_DOCKED) { strcpy(a, "DOCKED: ALL "); strcat(a, b); strcat(a, " IN"); words(0, 0, a, 1); }
  else if (phase == PH_LIFTED) { strcpy(a, "MOVED? "); strcat(a, b); strcat(a, " FIT"); words(0, 0, a, 1); }
  else words(0, 0, "NO PLACE FITS: LOST", 1); }

void setup(void) {
#ifdef __AVR__
  pinMode(2, INPUT_PULLUP);
#endif
  (void)KB; glass_begin(); start_find(); places = count_places(); }
void loop(void) {
#ifdef __AVR__
#ifndef NO_PACE
  static uint32_t last; while ((uint32_t)(millis() - last) < 40) { } last = millis();
#endif
#endif
  hands(); if (show) step_show(); top_line(); overlays(); glass_show(); overlays(); frame_n++;
#ifndef __AVR__
  fprintf(stderr, "F %lu phase %d latch %lu places %u true %d,%d broken %lu empties %lu by_hand %d\n", (unsigned long)frame_n, phase, (unsigned long)latch_n, places, tx, ty, (unsigned long)broken, (unsigned long)empties, by_hand);
#endif
}
