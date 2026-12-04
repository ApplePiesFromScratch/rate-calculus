// st7789_desk.cpp  Desk twin for the ESP32-C3 + ST7789 sketches: the sketch's command stream is decoded the way the panel would
// (CASET, RASET, RAMWR, then 16-bit dots in wire order into the window, row by row), into a 320 x 240 picture kept here.
// It runs setup() once and frame() N times, prints "F n glass <print>" for every frame (the same print the emulator build says),
// writes chosen frames as PPM, and ends with the sketch's books. A sketch gives desk_line() and desk_books() under #ifdef DESK.
//   g++ -O2 -DDESK -DSKETCH='"os3.ino"' st7789_desk.cpp -o desk && ./desk frames out_dir every [vmtest]
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
static uint16_t PANEL[240][320];
static int cx0, cx1, cy0, cy1, px, py, mode; static uint8_t half; static int hi_set; static uint32_t wrong_window;
static void desk_cmd(uint8_t c, const uint8_t *p, int n) {
  mode = 0;
  if (c == 0x2A && n == 4) { cx0 = p[0] << 8 | p[1]; cx1 = p[2] << 8 | p[3]; }
  if (c == 0x2B && n == 4) { cy0 = p[0] << 8 | p[1]; cy1 = p[2] << 8 | p[3]; }
  if (c == 0x2C) { mode = 1; px = cx0; py = cy0; hi_set = 0; if (cx1 >= 320 || cy1 >= 240 || cx0 > cx1 || cy0 > cy1) wrong_window++; } }
static void desk_data(const uint8_t *p, int nb) {
  if (mode != 1) return;
  for (int k = 0; k < nb; k++) {
    if (!hi_set) { half = p[k]; hi_set = 1; continue; }
    hi_set = 0; if (py <= cy1 && px < 320 && py < 240) PANEL[py][px] = (uint16_t)(half << 8 | p[k]);
    if (++px > cx1) { px = cx0; py++; } } }
#include SKETCH
static void ppm(const char *path) {
  FILE *f = fopen(path, "wb"); fprintf(f, "P6\n320 240\n255\n");
  for (int y = 0; y < 240; y++) for (int x = 0; x < 320; x++) { uint16_t v = PANEL[y][x]; int r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
    unsigned char o[3] = {(unsigned char)(r * 255 / 31), (unsigned char)(g * 255 / 63), (unsigned char)(b * 255 / 31)}; fwrite(o, 1, 3, f); }
  fclose(f); }
static uint32_t panel_print(void) { uint32_t h = 0x811c9dc5u; for (int y = 0; y < 240; y++) for (int x = 0; x < 320; x++) { h = (h ^ (PANEL[y][x] & 255)) * 0x01000193u; h = (h ^ (PANEL[y][x] >> 8)) * 0x01000193u; } return h; }
#ifndef NO_FB
static uint32_t fb_as_panel_print(void) {                  // what the glass should show if every changed tile reached it: the palette applied to FB
  uint32_t h = 0x811c9dc5u; for (int k = 0; k < SW * SH; k++) { uint16_t w = PAL[FB[k]]; uint16_t v = (uint16_t)((w >> 8) | (w << 8)); h = (h ^ (v & 255)) * 0x01000193u; h = (h ^ (v >> 8)) * 0x01000193u; } return h; }
#else
static uint32_t fb_as_panel_print(void) { return desk_expected_print(); }   // a sketch with no whole picture says what its panel should show
#endif
int main(int argc, char **argv) {
  int frames = atoi(argv[1]); const char *dir = argv[2]; int every = argc > 3 ? atoi(argv[3]) : 0; int vmtest = argc > 4;
  setup();
  uint32_t mismatch = 0;
  for (int n = 1; n <= frames; n++) {
    frame();
    for (int y = 0; y < 240; y++) for (int x = 0; x < 320; x++) { uint16_t v = PANEL[y][x]; (void)v; }
    uint16_t wire[1]; (void)wire;
    // the panel must now show exactly the glass: the change sent was the whole change
    { uint32_t a = panel_print(), b = fb_as_panel_print(); if (a != b) mismatch++; }
    printf("F %d glass %08x tiles %u bytes %u ", n, (unsigned)glass_print(), (unsigned)f_tiles, (unsigned)f_bytes); desk_line(); printf("\n");
    if (every && n % every == 0) { char p[256]; snprintf(p, sizeof p, "%s/f%05d.ppm", dir, n); ppm(p); } }
  printf("GLASS panel != picture on %u frames; windows out of range %u\n", (unsigned)mismatch, (unsigned)wrong_window);
  desk_books();
  (void)vmtest; return 0; }
