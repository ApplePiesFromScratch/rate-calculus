// bus_test.cpp  YADO's board code (yado/yado.ino and y_screen.h, word for word) driving a pretend panel on the desk.
// The pretend panel is HAMON's: it watches the eight data pins, RS, CS and WR as the real one does (latching on WR's rising
// edge), keeps its own picture memory per controller type and answers ID reads.
// Checks: (1) each type's ID is recognised; (2) setup() runs to the end on a fresh flash and leaves /etc/screen;
// (3) a full draw lands in the panel pixel for pixel as scene_px(), for each type and view;
// (4) after every step of a session (typing, scrolling, the keyboard, key presses, the editor) the panel still equals the
//     scene: the changed-cell windows miss nothing.
// Plants: -DBUS_PLANT (a pixel's bytes swapped) must fail (3); -DYADO_DIRTY_PLANT (the cursor's old cell not redrawn) must fail (4).
// g++ -O2 -w -I mock -I ../yado -o bus_test bus_test.cpp && ./bus_test
#include <stdint.h>
#include <string>
static uint32_t out_reg;
static void panel_byte(int rs, uint8_t b);
void mock_reg_write(int r, uint32_t v) {
  uint32_t was = out_reg;
  if (r == 1) out_reg |= v; else if (r == 2) out_reg &= ~v;
  const uint32_t WR = 1u << 5, CS = 1u << 7, RS = 1u << 6;
  if (!(was & WR) && (out_reg & WR) && !(out_reg & CS)) panel_byte((out_reg & RS) != 0, (uint8_t)(out_reg >> 8));
  if (!(was & CS) && (out_reg & CS)) panel_byte(-1, 0);
}
static int ptype; static uint8_t last_cmd, rd_q[8]; static int rd_n, rd_i;
uint32_t mock_reg_read(int) { uint8_t b = rd_i < rd_n ? rd_q[rd_i] : 0xFF; rd_i++; return (uint32_t)b << 8; }
static long boot_reads, boot_low_from = -1;           // BOOT reads LOW for two reads starting at boot_low_from
int mock_digital_read(int pin) { if (pin != 0) return 1; long n = boot_reads++; return (boot_low_from >= 0 && n >= boot_low_from && n < boot_low_from + 2) ? 0 : 1; }
#define YADO_NO_RADIO
#include "../yado/yado.ino"

static uint16_t gram[320][240];
static int xs, xe, ys, ye, gx, gy, streaming, prm, cmd_hi, hi_pending; static uint8_t pbuf[8]; static uint16_t regs[256], word_hi;
static long pixels_sent;
static void load_reads(uint8_t reg) {
  rd_n = 0; rd_i = 0;
  auto put2 = [](uint16_t v) { rd_q[rd_n++] = v >> 8; rd_q[rd_n++] = v & 0xFF; };
  if (ptype == 99) { for (int i = 0; i < 8; i++) rd_q[rd_n++] = 0xFF; return; }
  if (reg == 0x00) { if (ptype == F_9325) put2(0x9325); else if (ptype == F_9320) put2(0x5408); else if (ptype == F_8230) put2(0x8230);
                     else if (ptype == F_8347) put2(0x4747); else put2(0x0000); }
  if (reg == 0xD3) { if (ptype == F_9341) { put2(0x0000); put2(0x9341); } else { put2(0); put2(0); } }
  if (reg == 0x04) { if (ptype == F_7789) { put2(0x0085); put2(0x8552); } else { put2(0); put2(0); } }
}
static void pixel(uint16_t c) { pixels_sent++; if (gy >= 0 && gy < 320 && gx >= 0 && gx < 240) gram[gy][gx] = c; if (++gx > xe) { gx = xs; gy++; } }
static void panel_byte(int rs, uint8_t b) {
  if (rs < 0) { streaming = 0; hi_pending = 0; return; }
  int mipi = ptype == F_9341 || ptype == F_7789, r932 = ptype == F_9325 || ptype == F_9320 || ptype == F_8230;
  if (rs == 0) {
    streaming = 0; hi_pending = 0;
    if (r932) { if (!cmd_hi) { cmd_hi = 1; return; } cmd_hi = 0; }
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
  regs[last_cmd] = b;
}
static long glass_wrong(void) {                         // the panel's memory against scene_px, through the view
  long bad = 0;
  for (int ny = 0; ny < 320; ny++) for (int nx = 0; nx < 240; nx++) {
    int sx = (view & 1) ? 319 - ny : ny, sy = (view & 2) ? 239 - nx : nx; bad += gram[ny][nx] != view_colour(scene_px(sx, sy)); }
  return bad;
}
static void settle(void) { for (int i = 0; i < 4000 && !(ed_active && !app_edit_busy()); i++) yado_latch(); for (int i = 0; i < 40; i++) yado_latch(); }
static int fails;
static void check(int ok, const char *what) { printf("  %s  %s\n", ok ? "pass" : "FAIL", what); if (!ok) fails++; }
int main() {
  printf("YADO bus desk run: the sketch's own driver and cell drawing, a pretend panel\n");
  printf("1) reading the ID:\n");
  int id_ok = 1;
  for (int t = F_9341; t <= 99; t = (t == F_8347 ? 99 : t + 1)) {
    ptype = t; uint16_t seen[3] = {0, 0, 0}; pins_out(); uint8_t f = id_family(seen);
    int want = t == 99 ? F_NONE : t; printf("   panel %-20s reads %04X %04X %04X -> %s\n", t == 99 ? "write-only" : FAM_NAME[t], seen[0], seen[1], seen[2], FAM_NAME[f]);
    if (f != want) id_ok = 0; if (t == 99) break; }
  check(id_ok, "every controller type is recognised, and a write-only bus says 'unknown'");

  printf("2) setup() on a fresh flash (BOOT tapped once, at the view card):\n");
  ptype = F_9341; memset(gram, 0, sizeof gram); boot_reads = 0; boot_low_from = 120;
  setup();
  int fi = fs_find("/etc/screen"); char sb[200] = {0}; if (fi >= 0) fs_read("/etc/screen", 0, (uint8_t *)sb, FS_F[fi].size < 199 ? FS_F[fi].size : 199);
  printf("   /etc/screen holds: %s", sb[0] ? strchr(sb, '\n') + 1 : "(nothing)\n");
  check(fi >= 0 && fam == F_9341 && strstr(sb, "family 1") && strstr(sb, "view 0") && !card_on, "setup ends with the terminal up and the screen's settings kept as a plain file");
  check(fs_find("/bin/ls") >= 0 && fs_find("/tmp") >= 0, "the factory files are installed on the board's partition");

  printf("3) a full draw into the panel's memory:\n");
  int all = 1;
  for (int t = F_9341; t <= F_8347; t++) for (int v = 0; v < 16; v += (v < 3 ? 1 : 4)) {
    ptype = t; memset(gram, 0, sizeof gram); memset(regs, 0, sizeof regs); cmd_hi = 0; pins_out(); fam = (uint8_t)t; lcd_init((uint8_t)t); view = (uint8_t)v;
    all_dirty = 1; screen_update(); long bad = glass_wrong();
    if (bad || v == 0) printf("   %-20s view %2d: %ld of 76800 pixels wrong\n", FAM_NAME[t], v, bad); if (bad) all = 0; }
  check(all, "every controller type shows scene_px exactly, in every view tried");

  printf("4) a session, the panel compared with the scene after every step:\n");
  int types[2] = {F_9341, F_9325}, views[2] = {0, 3}; int steps_ok = 1; long steps = 0, cells_before;
  for (int k = 0; k < 2; k++) {
    ptype = types[k]; memset(gram, 0, sizeof gram); memset(regs, 0, sizeof regs); cmd_hi = 0; pins_out(); fam = (uint8_t)ptype; lcd_init(fam); view = (uint8_t)views[k];
    all_dirty = 1; screen_update(); long worst = 0, full0 = full_draws; cells_before = cells_drawn; pixels_sent = 0;
    const char *lines[] = {"echo one", "x = 3/4", "x * (2/3) + 1", "ls /bin", "seq 1 30", "cd /home/examples", "./rates.k", "cat count.k | grep i", "books", "echo done"};
    auto step = [&](const char *what) { screen_update(); long bad = glass_wrong(); steps++; if (bad) { steps_ok = 0; if (worst == 0) printf("   %s view %d: after '%s': %ld pixels wrong\n", FAM_NAME[fam], view, what, bad); } if (bad > worst) worst = bad; };
    for (const char *l : lines) { tty_type_line(l); settle(); step(l); }
    kb_toggle(); step("keyboard up");
    for (const char *l : lines) { tty_type_line(l); settle(); step(l); }
    const int taps[][2] = {{48, 141}, {80, 141}, {16, 207}, {176, 185}, {304, 185}, {304, 163}, {48, 229}, {112, 141}, {48, 229}, {200, 229}, {240, 229}, {304, 163}};
    for (auto &t : taps) { kb_press(t[0], t[1]); settle(); step("key down"); kb_release(); step("key up"); }
    tty_type_line("edit /home/examples/notes.k"); for (int i = 0; i < 200; i++) yado_latch(); step("editor open");
    const int keys[] = {K_DOWN, K_DOWN, K_RIGHT, K_RIGHT, 'z', K_END, K_UP, K_HOME, K_BS, K_PGDN, K_PGUP};
    for (int kk : keys) { tty_key(kk); for (int i = 0; i < 20; i++) yado_latch(); step("editor key"); }
    tty_key(17); tty_key(17); for (int i = 0; i < 200; i++) yado_latch(); step("editor closed");
    kb_toggle(); step("keyboard down"); settle(); step("settled");
    printf("   %-20s view %d: %ld steps, worst %ld pixels wrong; %lu cells redrawn alone, %lu full draws, %ld pixels sent (%ld full screens' worth)\n",
           FAM_NAME[fam], view, steps, worst, (unsigned long)(cells_drawn - cells_before), (unsigned long)(full_draws - full0), pixels_sent, pixels_sent / 76800);
  }
  check(steps_ok, "after every step the panel equals the scene: changed cells, cursor, keyboard and editor all land");
  printf("5) the serial port: a long run of output with a terminal reading 64 bytes a turn:\n");
  ser_head = ser_tail = 0; ser_dropped = 0; Serial.out.clear(); serial_drain();
  settle(); printf("   (reader idle: %d)\n", ed_active && !app_edit_busy());
  tty_type_line("for i in 400 { echo \"line $i of a long run of output to the serial terminal\" }");
  long turns = 0; while (turns < 200000 && (turns < 10 || any_running() || ser_head != ser_tail)) { loop(); turns++; }
  printf("   %ld turns of loop(); %zu bytes reached the terminal; %lu dropped; writers waited\n", turns, Serial.out.size(), (unsigned long)ser_dropped);
  if (Serial.out.find("line 399 of") == std::string::npos) printf("   terminal saw: [%s]\n", Serial.out.substr(0, 300).c_str()); for (int y = 0; y < TROWS; y++) printf("   |%.*s|\n", TCOLS, TERM.ch[y]);
  check(ser_dropped == 0 && Serial.out.find("line 399 of") != std::string::npos, "nothing is dropped while a terminal reads: the writers wait for it");
  printf("%s (%d failing)\n", fails ? "SOME FAIL" : "ALL PASS", fails);
  return fails ? 1 : 0;
}
