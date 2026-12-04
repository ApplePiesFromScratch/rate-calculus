// bus_test.cpp  the board's own code (hamon_1.ino, word for word) driving a pretend panel on the desk.
// The pretend panel watches the eight data pins, RS, CS and WR exactly as the real one does (it latches on WR's rising edge),
// keeps its own picture memory per controller type, and answers ID reads. Checks: (1) each type's ID is recognised;
// (2) a frame lands in the panel's memory pixel for pixel as the desk scene, for each type and for the four turns of the view;
// (3) colour views swap red/blue and invert. BUS_PLANT (bytes of a pixel in the wrong order) must make it FAIL.
// g++ -O2 -I mock -o bus_test bus_test.cpp && ./bus_test
#include <stdint.h>
static uint32_t out_reg;                       // the GPIO output register as the pins see it
static void panel_byte(int rs, uint8_t b);
void mock_reg_write(int r, uint32_t v) {
  uint32_t was = out_reg;
  if (r == 1) out_reg |= v; else if (r == 2) out_reg &= ~v;
  const uint32_t WR = 1u << 5, CS = 1u << 7, RS = 1u << 6;
  if (!(was & WR) && (out_reg & WR) && !(out_reg & CS)) panel_byte((out_reg & RS) != 0, (uint8_t)(out_reg >> 8));
  if (!(was & CS) && (out_reg & CS)) panel_byte(-1, 0);          // CS let go: end of whatever was going on
}
static int ptype;                               // which controller the pretend panel is (F_9341 ...), or 99 = cannot be read
static uint8_t last_cmd, rd_q[8]; static int rd_n, rd_i;
uint32_t mock_reg_read(int) { uint8_t b = rd_i < rd_n ? rd_q[rd_i] : 0xFF; rd_i++; return (uint32_t)b << 8; }
#include "../hamon_1/hamon_1.ino"

static uint16_t gram[320][240];                 // the panel's memory, native portrait: [row][column]
static int xs, xe, ys, ye, gx, gy, streaming, prm, cmd_hi, hi_pending; static uint8_t pbuf[8]; static uint16_t regs[256], word_hi;
static void load_reads(uint8_t reg) {           // what this panel answers when that register is read
  rd_n = 0; rd_i = 0;
  auto put2 = [](uint16_t v) { rd_q[rd_n++] = v >> 8; rd_q[rd_n++] = v & 0xFF; };
  if (ptype == 99) { for (int i = 0; i < 8; i++) rd_q[rd_n++] = 0xFF; return; }
  if (reg == 0x00) { if (ptype == F_9325) put2(0x9325); else if (ptype == F_9320) put2(0x5408); else if (ptype == F_8230) put2(0x8230);
                     else if (ptype == F_8347) put2(0x4747); else put2(0x0000); }
  if (reg == 0xD3) { if (ptype == F_9341) { put2(0x0000); put2(0x9341); } else { put2(0); put2(0); } }
  if (reg == 0x04) { if (ptype == F_7789) { put2(0x0085); put2(0x8552); } else { put2(0); put2(0); } }
}
static void pixel(uint16_t c) {
  if (gy >= 0 && gy < 320 && gx >= 0 && gx < 240) gram[gy][gx] = c;
  if (++gx > xe) { gx = xs; gy++; }
}
static void panel_byte(int rs, uint8_t b) {
  if (rs < 0) { streaming = 0; hi_pending = 0; return; }
  int mipi = ptype == F_9341 || ptype == F_7789, r932 = ptype == F_9325 || ptype == F_9320 || ptype == F_8230;
  if (rs == 0) {                                // a command byte
    streaming = 0; hi_pending = 0;
    if (r932) { if (!cmd_hi) { cmd_hi = 1; return; } cmd_hi = 0; }   // 16-bit index: the low byte is the register
    last_cmd = b; prm = 0; load_reads(b);
    if ((mipi && b == 0x2C) || (!mipi && b == 0x22)) {
      streaming = 1;
      if (r932) { xs = regs[0x50]; xe = regs[0x51]; ys = regs[0x52]; ye = regs[0x53]; gx = regs[0x20]; gy = regs[0x21]; }
      else if (!mipi) { xs = regs[2] << 8 | regs[3]; xe = regs[4] << 8 | regs[5]; ys = regs[6] << 8 | regs[7]; ye = regs[8] << 8 | regs[9]; gx = xs; gy = ys; }
      else { gx = xs; gy = ys; }
    }
    return;
  }
  if (streaming) { if (!hi_pending) { word_hi = b; hi_pending = 1; } else { hi_pending = 0; pixel((uint16_t)(word_hi << 8 | b)); } return; }
  if (mipi) { if (prm < 8) pbuf[prm] = b; prm++;
    if (last_cmd == 0x2A && prm == 4) { xs = pbuf[0] << 8 | pbuf[1]; xe = pbuf[2] << 8 | pbuf[3]; }
    if (last_cmd == 0x2B && prm == 4) { ys = pbuf[0] << 8 | pbuf[1]; ye = pbuf[2] << 8 | pbuf[3]; } return; }
  if (r932) { if (!hi_pending) { word_hi = b; hi_pending = 1; } else { hi_pending = 0; regs[last_cmd] = (uint16_t)(word_hi << 8 | b); } return; }
  regs[last_cmd] = b;                           // HX8347: one byte per register
}

static int fails;
static void check(int ok, const char *what) { printf("  %s  %s\n", ok ? "pass" : "FAIL", what); if (!ok) fails++; }
int main() {
  printf("HAMON bus desk run: the sketch's own driver, a pretend panel\n");
  printf("1) reading the ID:\n");
  int id_ok = 1;
  for (int t = F_9341; t <= 99; t = (t == F_8347 ? 99 : t + 1)) {
    ptype = t; uint16_t seen[3] = {0, 0, 0}; pins_out(); uint8_t f = id_family(seen);
    int want = t == 99 ? F_NONE : t; printf("   panel %-20s reads %04X %04X %04X -> %s\n", t == 99 ? "write-only" : FAM_NAME[t], seen[0], seen[1], seen[2], FAM_NAME[f]);
    if (f != want) id_ok = 0; if (t == 99) break; }
  check(id_ok, "every controller type is recognised, and a write-only bus says 'unknown'");
  printf("2) a frame into the panel's memory:\n");
  show_begin(&S, &K); for (int i = 0; i < 80; i++) show_frame(&S, &K, 0, 0, 0, 0, &WD);   // some way out: real water on screen
  scene_prepare(&K);
  static uint16_t sc[320][240]; for (int sx = 0; sx < 320; sx++) scene_column(&WD, sx, sc[sx]);
  int all = 1;
  for (int t = F_9341; t <= F_8347; t++) for (int v = 0; v < 16; v += (v < 3 ? 1 : 4)) {
    ptype = t; memset(gram, 0, sizeof gram); memset(regs, 0, sizeof regs); cmd_hi = 0; pins_out(); lcd_init((uint8_t)t); view = (uint8_t)v;
    push_frame(scene_fn);
    long bad = 0;
    for (int ny = 0; ny < 320; ny++) for (int nx = 0; nx < 240; nx++) {
      int sx = (v & 1) ? 319 - ny : ny, sy = (v & 2) ? 239 - nx : nx; uint16_t c = sc[sx][sy];
      if (v & 4) c = (uint16_t)((c >> 11) | (c & 0x07E0) | (c << 11)); if (v & 8) c = (uint16_t)~c;
      bad += gram[ny][nx] != c; }
    printf("   %-20s view %2d: %ld of 76800 pixels wrong\n", FAM_NAME[t], v, bad); if (bad) all = 0; }
  check(all, "every controller type shows the desk's scene exactly, in every view tried");
  printf("%s (%d failing)\n", fails ? "SOME FAIL" : "ALL PASS", fails);
  return fails ? 1 : 0;
}
