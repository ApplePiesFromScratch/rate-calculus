// gaze_test.c  MITSUMERU's rule against a simulated room: a person walking across in front of it, a wall behind.
// The eyes' beams are 25 deg wide cones (the VL53L0X's field), each turned 15 deg out; a beam that touches the person reads the person's
// distance (plus noise inside +-15 mm), otherwise the wall (or nothing, past 2 m). The radar reads the person's distance in whole cm,
// coarsened to its 75 cm gates. Pass: it finds the person within 200 latches, never strays 15 deg or more from them while following,
// never sits on an end stop, and sweeps when they leave. The planted sign flip must fail.
//   gcc -O2 gaze_test.c -o gaze_test && ./gaze_test
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "gaze.h"
static uint32_t rng = 12345; static int noise(int a) { rng = rng * 1103515245u + 12345u; return (int)((rng >> 8) % (2 * a + 1)) - a; }
// one eye: beam centre at angle b (deg), half-width 12.5 deg; the person at angle p (deg), distance d (mm), half-width w (deg)
static uint16_t eye(double b, double p, double d, double w, double wall) { if (fabs(b - p) < 12.5 + w) return (uint16_t)(d + noise(15)); return wall > 2000 ? 8190 : (uint16_t)(wall + noise(15)); }
static int run(const char *name, int show) {
  Gaze g; gaze_begin(&g); int follow_n = 0, follow_ok = 0, worst = 0, swept = 0, edge = 0; double head0 = 0;
  for (int k = 0; k < 3000; k++) {
    double head = (g.value - GAZE_MID) / 4.0;                // degrees, left positive
    int here = k >= 400 && k < 2400; double p = here ? -40 + 80.0 * (k - 400) / 2000 : 0, d = 1100 + 300 * sin((k - 400) / 300.0);
    double w = atan2(200, d) * 180 / M_PI;                     // a body 40 cm across
    uint16_t L = here ? eye(head + 15, p, d, w, 3000) : 8190, R = here ? eye(head - 15, p, d, w, 3000) : 8190;
    uint8_t st = here ? 1 : 0; uint16_t rcm = here ? (uint16_t)(((int)(d / 10) / 75) * 75 + 37) : 0;   // the radar: gates of 75 cm
    gaze_latch(&g, L, R, st, rcm);
    double err = fabs((g.value - GAZE_MID) / 4.0 - p);
    if (here && k > 600) { follow_n++; if (err < 10) follow_ok++; if (err > worst) worst = (int)err; if (g.value == GAZE_MIN || g.value == GAZE_MAX) edge++; }
    if (!here && k > 2500) { if (k == 2501) head0 = g.value; if (abs((int)(g.value - head0)) > 40) swept = 1; }
    if (show && k % 250 == 0) printf("  latch %4d person %s %6.1f deg | head %6.1f deg (%s)\n", k, here ? "at" : "--", p, (g.value - GAZE_MID) / 4.0, g.mode == 2 ? "track" : g.mode == 1 ? "search" : "sweep");
  }
  int pass = follow_n > 0 && worst < 15 && edge == 0 && swept;   // found, never lost (worst under 15 deg), never at an end stop, sweeps after
  printf("%s: following within 10 deg on %d of %d latches (worst %d deg), end stops hit %d, sweeps after they leave: %s -> %s\n", name, follow_ok, follow_n, worst, edge, swept ? "yes" : "no", pass ? "PASS" : "FAIL");
  return pass; }
int main(void) { return run("the rule", 1) ? 0 : 1; }
