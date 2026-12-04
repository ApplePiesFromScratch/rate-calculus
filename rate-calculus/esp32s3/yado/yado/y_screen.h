// y_screen.h  the board's glass: HAMON's own 8-bit parallel driver (ID detection, six controllers, sixteen views), drawing
// only the cells that changed, through windows in the panel's own order; HAMON's touch, found by test; the setup cards.
// Board only: the desk draws the same scene_px() into a picture instead.
#ifndef Y_SCREEN_H
#define Y_SCREEN_H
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

typedef struct { uint8_t swap; int32_t x0, x1, y0, y1; } Cal;   // touch: raw readings at the targets, along scene x and y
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
#ifdef YADO_CAL_PLANT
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

// ---- drawing: a scene rectangle to the panel, through a window in the panel's own order. The 16 views turn and recolour it.
static uint8_t view;
static void set_window(int nx0, int nx1, int ny0, int ny1) {   // native portrait coordinates, inclusive
  LO(M(PIN_CS));
  if (fam == F_9341 || fam == F_7789) { cmd8(0x2A); bus8(nx0 >> 8); bus8(nx0); bus8(nx1 >> 8); bus8(nx1); cmd8(0x2B); bus8(ny0 >> 8); bus8(ny0); bus8(ny1 >> 8); bus8(ny1); cmd8(0x2C); }
  else if (fam == F_8347) { uint8_t w[8] = {(uint8_t)(nx0 >> 8), (uint8_t)nx0, (uint8_t)(nx1 >> 8), (uint8_t)nx1, (uint8_t)(ny0 >> 8), (uint8_t)ny0, (uint8_t)(ny1 >> 8), (uint8_t)ny1}; for (int i = 0; i < 8; i++) { cmd8(0x02 + i); bus8(w[i]); } cmd8(0x22); }
  else { HI(M(PIN_CS)); reg16(0x50, nx0); reg16(0x51, nx1); reg16(0x52, ny0); reg16(0x53, ny1); reg16(0x20, nx0); reg16(0x21, ny0); LO(M(PIN_CS)); cmd16(0x22); }
}
static inline uint16_t view_colour(uint16_t c) { if (view & 4) c = (uint16_t)((c >> 11) | (c & 0x07E0) | (c << 11)); if (view & 8) c = (uint16_t)~c; return c; }
static void draw_rect(int sx0, int sy0, int sx1, int sy1) {   // scene pixels sx0..sx1, sy0..sy1, inclusive
  int nx0 = (view & 2) ? 239 - sy1 : sy0, nx1 = (view & 2) ? 239 - sy0 : sy1, ny0 = (view & 1) ? 319 - sx1 : sx0, ny1 = (view & 1) ? 319 - sx0 : sx1;
  set_window(nx0, nx1, ny0, ny1);
  for (int ny = ny0; ny <= ny1; ny++) { int sx = (view & 1) ? 319 - ny : ny;
    for (int nx = nx0; nx <= nx1; nx++) { int sy = (view & 2) ? 239 - nx : nx; dat16(view_colour(scene_px(sx, sy))); } }
  HI(M(PIN_CS));
}
static int last_cx = -1, last_cy = -1, last_kb = -1; static Grid *last_shown;
static uint32_t cells_drawn, full_draws;
static void screen_update(void) {
  view_follow();
  if (SHOWN != last_shown || kb_shown != last_kb) { all_dirty = 1; last_shown = SHOWN; last_kb = kb_shown; }
  int v = vis_rows();
  if (all_dirty) { draw_rect(0, 0, SW - 1, (kb_shown ? KB_Y0 : SH) - 1); if (kb_shown) draw_rect(0, KB_Y0, SW - 1, SH - 1); memset(DIRTY, 0, sizeof DIRTY); all_dirty = 0; kb_dirty = 0; full_draws++; last_cx = SHOWN->cx; last_cy = SHOWN->cy; return; }
#ifdef YADO_DIRTY_PLANT
  if (0) {                                                  // planted fault: the cell the cursor left is never redrawn
#else
  if (SHOWN->cx != last_cx || SHOWN->cy != last_cy) {
#endif
    if (last_cy >= 0 && last_cy < TROWS && last_cx >= 0 && last_cx < TCOLS) DIRTY[last_cy][last_cx] = 1; if (SHOWN->cy < TROWS && SHOWN->cx < TCOLS) DIRTY[SHOWN->cy][SHOWN->cx] = 1; last_cx = SHOWN->cx; last_cy = SHOWN->cy; }
  for (int r = 0; r < v; r++) { int gr = grid_row_at(r); if (gr >= TROWS) continue;
    for (int c = 0; c < TCOLS; c++) if (DIRTY[gr][c]) { int c2 = c; while (c2 + 1 < TCOLS && DIRTY[gr][c2 + 1]) c2++;   // a run of changed cells: one window
      draw_rect(c * CW, r * CH, c2 * CW + CW - 1, r * CH + CH - 1); cells_drawn += (uint32_t)(c2 - c + 1); c = c2; } }
  memset(DIRTY, 0, sizeof DIRTY);
  if (kb_dirty && kb_shown) { draw_rect(0, KB_Y0, SW - 1, SH - 1); kb_dirty = 0; }
}
static void card_show(const char *a, const char *b, const char *c, const char *d, const char *e, const char *f) {
  const char *L[6] = {a, b, c, d, e, f}; for (int i = 0; i < 6; i++) { strncpy(card_line[i], L[i], TCOLS); card_line[i][TCOLS] = 0; }
  card_on = 1; draw_rect(0, 0, SW - 1, SH - 1);
}
// ---- the settings file, /etc/screen: plain text, so it can be read and edited like any other
static int screen_fam_saved = 0, screen_view_saved = -1, screen_cal_saved = 0;
static void screen_load(void) {
  int i = fs_find("/etc/screen"); if (i < 0) return; char b[256]; uint32_t n = fs_read("/etc/screen", 0, (uint8_t *)b, FS_F[i].size < 255 ? FS_F[i].size : 255); b[n] = 0;
  for (char *l = b; l && *l;) { char *nl = strchr(l, '\n'); if (nl) *nl = 0; long a[6] = {0};
    if (sscanf(l, "family %ld", &a[0]) == 1) screen_fam_saved = (int)a[0];
    else if (sscanf(l, "view %ld", &a[0]) == 1) screen_view_saved = (int)a[0];
    else if (sscanf(l, "touch %ld %ld %ld %ld %ld", &a[0], &a[1], &a[2], &a[3], &a[4]) == 5) { cal.swap = (uint8_t)a[0]; cal.x0 = a[1]; cal.x1 = a[2]; cal.y0 = a[3]; cal.y1 = a[4]; screen_cal_saved = 1; }
    l = nl ? nl + 1 : 0; }
}
static void screen_save(void) {
  char b[256]; int n = snprintf(b, sizeof b, "# /etc/screen: written by YADO's screen setup. Delete this file to set the screen up again.\nfamily %d\nview %d\n", fam, view);
  if (touch_on) n += snprintf(b + n, sizeof b - n, "touch %d %ld %ld %ld %ld\n", cal.swap, (long)cal.x0, (long)cal.x1, (long)cal.y0, (long)cal.y1);
  fs_put("/etc/screen", (const uint8_t *)b, (uint32_t)n);
}
#endif
