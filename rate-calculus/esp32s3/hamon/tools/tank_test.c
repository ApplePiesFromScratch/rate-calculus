// tank_test.c  the desk run of tank.h. gcc -O2 -o tank_test tank_test.c -lm && ./tank_test [shots]
// Checks: (1) every built-in picture, scrambled 3000 steps, comes home in the whole tank with 0 cells off;
// (2) an early turn (at 1, 7, 1234 steps) comes home too; (3) at the far end the picture is gone (low likeness);
// (4) heights stay small (no wrap on screen); (5) the show machine runs a full cycle with no hands, and with a drawing;
// (6) touch calibration finds the axes on panels turned four ways. It also reports the float tank honestly, and the
// fingerprints the board should print. HAMON_PLANT and HAMON_CAL_PLANT must make it FAIL.
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "tank.h"

static Tank K; static Show S; static Words WD; static int fails;
static void check(int ok, const char *what) { printf("  %s  %s\n", ok ? "pass" : "FAIL", what); if (!ok) fails++; }
static double likeness(const Tank *k) {             // correlation of the whole tank with the picture
  double c = 0, a = 0, p = 0; for (int i = 0; i < TN; i++) { double w = k->w[k->wi][i], q = k->pic[i]; c += w * q; a += w * w; p += q * q; }
  return c / sqrt(a * p + 1e-9);
}
static void shot(const char *name) {                // the scene, exactly as the board makes it, to a .ppm file
  static uint16_t col[240]; static unsigned char img[240][320][3];
  scene_prepare(&K);
  for (int sx = 0; sx < 320; sx++) { scene_column(&WD, sx, col);
    for (int sy = 0; sy < 240; sy++) { uint16_t c = col[sy];
      img[sy][sx][0] = (unsigned char)(((c >> 11) & 31) * 255 / 31); img[sy][sx][1] = (unsigned char)(((c >> 5) & 63) * 255 / 63); img[sy][sx][2] = (unsigned char)((c & 31) * 255 / 31); } }
  FILE *f = fopen(name, "wb"); fprintf(f, "P6 320 240 255\n"); fwrite(img, 1, sizeof img, f); fclose(f);
}

int main(int argc, char **argv) {
  int shots = argc > 1 && argv[1][0] ? (argv[1][0] == 'g' ? 2 : 1) : 0;
  palette_make();
  printf("HAMON desk run: %dx%d cells per tank, neighbour pull 1/%d, cubic %d/256, %d steps out\n", TW, TH, 1 << LAPSHIFT, K3, FAR);
  printf("1) each picture out %d steps and back:\n", FAR);
  int all_home = 1, max_h = 0; double worst_like = 0; uint32_t fp0 = 0;
  for (int p = 0; p < NPIC; p++) {
    picture_draw(K.pic, p); tank_load(&K);
    for (int s = 0; s < FAR; s++) { tank_step(&K);
      for (int i = 0; i < TN; i++) { int v = abs(K.w[K.wi][i]); if (v > max_h) max_h = v; } }
    uint32_t fp = tank_fp(&K); if (p == 0) fp0 = fp; double like = likeness(&K); int32_t ap = apart(&K);
    if (fabs(like) > worst_like) worst_like = fabs(like);
    tank_turn(&K); while (K.t > 0) tank_step(&K);
    int32_t wo = whole_off(&K), fo = float_off(&K);
    printf("   picture %d: far fp %08X  likeness at far end %+.3f  apart %d  | home: whole %d cells off, float %d cells off\n", p, fp, like, ap, wo, fo);
    if (wo) all_home = 0;
  }
  check(all_home, "every picture comes home in the whole tank, 0 cells off");
  printf("2) early turns:\n");
  int early_ok = 1; int at[3] = {1, 7, 1234};
  for (int e = 0; e < 3; e++) { picture_draw(K.pic, 0); tank_load(&K); while (K.t < at[e]) tank_step(&K);
    tank_turn(&K); while (K.t > 0) tank_step(&K); int32_t wo = whole_off(&K);
    printf("   turn at %d: whole %d cells off\n", at[e], wo); if (wo) early_ok = 0; }
  check(early_ok, "a turn at any step comes home exactly");
  check(worst_like < 0.30, "at the far end the picture is gone (likeness under 0.30 for every picture)");
  printf("   tallest wave seen in those runs %d\n", max_h);
  printf("4) a long run, 20000 steps, picture 4 (the most ink): is the water calm?\n");
  { picture_draw(K.pic, 4); tank_load(&K); int worst_sat = 0, tall = 0;
    for (int s = 1; s <= 20000; s++) { tank_step(&K); if (s % 500) continue; int sat = 0;
      for (int i = 0; i < TN; i++) { int v = abs(K.w[K.wi][i]); sat += v > AMP; if (v > tall) tall = v; } if (sat > worst_sat) worst_sat = sat; }
    printf("   tallest %d, worst moment %d cells (%d%%) beyond the drawn height\n", tall, worst_sat, worst_sat * 100 / TN);
    check(worst_sat * 100 / TN < 5 && tall < 4 * AMP, "the water stays calm: under 5% of cells ever beyond the drawn height"); }

  printf("5) the show, no hands, one full cycle:\n");
  show_begin(&S, &K); int frames = 0, saw[5] = {0};
  while (frames < 2000) { show_frame(&S, &K, 0, 0, 0, 0, &WD); saw[S.phase] = 1; frames++;
    if (shots && frames == 30) shot("shot_show.ppm");
    if (shots && S.phase == PH_OUT && K.t >= 600 && K.t < 600 + SPF) shot("shot_out600.ppm");
    if (shots && S.phase == PH_FAR && S.hold == 10) shot("shot_far.ppm");
    if (shots && S.phase == PH_BACK && K.t <= 300 && K.t > 300 - SPF) shot("shot_back300.ppm");
    if (shots > 1 && frames % 5 == 0) { char nm[32]; sprintf(nm, "gif/f%04d.ppm", frames / 5); shot(nm); }
    if (S.phase == PH_HOME && S.hold == 10) { if (shots) shot("shot_home.ppm"); }
    if (S.phase == PH_HOME && S.hold == 60) break; }
  printf("   %d frames; %s\n", frames, S.said);
  check(S.far_fp == fp0, "the show's far-end fingerprint is the one the board will compare with");
  check(saw[PH_SHOW] && saw[PH_OUT] && saw[PH_FAR] && saw[PH_BACK] && saw[PH_HOME] && S.home_off == 0, "every phase visited and home is exact");
  printf("   with a finger: draw a line, wait, then tap during the scramble to turn early:\n");
  show_next(&S, &K, 1); int drawn = 0, tapped = 0;
  for (int f = 0; f < 3000 && S.phase != PH_HOME; f++) {
    int touch = 0, tx = 0, ty = 0;
    if (S.phase == PH_SHOW && f < 40) { touch = 1; tx = 30 + f * 6; ty = 60 + f; drawn++; }
    if (S.phase == PH_OUT && K.t >= 900 && !tapped) { touch = 1; tx = 100; ty = 100; tapped = 1; }
    show_frame(&S, &K, 0, touch, tx, ty, &WD);
    if (shots && S.phase == PH_SHOW && f == 45) shot("shot_drawn.ppm");
  }
  printf("   %s\n", S.said);
  check(drawn > 0 && tapped && S.phase == PH_HOME && S.home_off == 0, "a drawing, turned early by a tap, comes home exactly");

  printf("6) touch calibration on panels turned four ways:\n");
  int cal_ok = 1;
  for (int turn = 0; turn < 4; turn++) {           // a fake panel: plate readings from scene (x, y), swapped and/or reversed
    int32_t raw[3][2]; Cal c;
    for (int n = 0; n < 3; n++) { int x = CAL_T[n][0], y = CAL_T[n][1];
      int32_t a = 300 + x * 11, b = 400 + y * 14;                      // plate readings along x and along y
      if (turn & 1) { a = 4000 - a; } if (turn & 2) { int32_t t = a; a = b; b = t; }
      raw[n][0] = a; raw[n][1] = b; }
    int ok = cal_solve(&c, raw); int worst = 0;
    for (int y = 0; y < 240; y += 13) for (int x = 0; x < 320; x += 17) {
      int32_t a = 300 + x * 11, b = 400 + y * 14; if (turn & 1) a = 4000 - a; if (turn & 2) { int32_t t = a; a = b; b = t; }
      int mx, my; cal_map(&c, a, b, &mx, &my); int e = abs(mx - x) + abs(my - y); if (e > worst) worst = e; }
    printf("   panel %d: solved %d, worst miss %d px\n", turn, ok, worst); if (!ok || worst > 3) cal_ok = 0; }
  check(cal_ok, "the finger lands where it touched, on every panel");

  printf("%s (%d failing)\n", fails ? "SOME FAIL" : "ALL PASS", fails);
  return fails ? 1 : 0;
}
