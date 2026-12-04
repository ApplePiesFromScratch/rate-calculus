// track2.c  follow one assembly mode around a loop in (L2, L3), L1 fixed, by whole-pose distance (place, and turn times 200 units)
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "sugata_core.h"
static Robot R = {255, 0, 160, 273, 212, 257};
static double ang(Head h) { return atan2(h.p, h.q) * 2; }
static double pd(const Pose *a, const Pose *b) { return hypot((a->wx - b->wx) / 256.0, (a->wy - b->wy) / 256.0) + 200 * fabs(remainder(ang(a->h) - ang(b->h), 2 * M_PI)); }
int main(int argc, char **argv) {
  double cx = atof(argv[1]), cy = atof(argv[2]), r = atof(argv[3]); int steps = atoi(argv[4]); double t0 = atof(argv[5]) * M_PI / 180; int L1 = 240;
  int32_t rho[3]; Bracket b[MAXP]; Pose P[MAXP], Q[MAXP]; rho[0] = L1 * L1;
  int L2 = (int)lround(cx + r * cos(t0)), L3 = (int)lround(cy + r * sin(t0)); rho[1] = L2 * L2; rho[2] = L3 * L3;
  int n = walk_all(&R, rho, b); if (n > MAXP) n = MAXP; for (int k = 0; k < n; k++) close_in(&R, rho, &b[k], &P[k]);
  printf("start (%d,%d): %d modes:", L2, L3, n); for (int k = 0; k < n; k++) printf(" [%.1f deg (%.0f,%.0f)]", ang(P[k].h) * 180 / M_PI, P[k].wx / 256.0, P[k].wy / 256.0); printf("\n");
  for (int st = 0; st < n; st++) { Pose cur = P[st]; double worst = 0, clear = 1e9; int minm = 9, maxm = 0;
    for (int s = 1; s <= steps; s++) { double t = t0 + 2 * M_PI * s / steps; L2 = (int)lround(cx + r * cos(t)); L3 = (int)lround(cy + r * sin(t)); rho[1] = L2 * L2; rho[2] = L3 * L3;
      int m = walk_all(&R, rho, b); if (m > MAXP) m = MAXP; if (m < minm) minm = m; if (m > maxm) maxm = m; int bi = -1; double best = 1e9;
      for (int k = 0; k < m; k++) { close_in(&R, rho, &b[k], &Q[k]); double d = pd(&Q[k], &cur); if (d < best) { best = d; bi = k; } }
      for (int k = 0; k < m; k++) if (k != bi) { double e = pd(&Q[k], &Q[bi]); if (e < clear) clear = e; }
      if (best > worst) worst = best; cur = Q[bi]; }
    int same = -1; for (int k = 0; k < n; k++) if (pd(&P[k], &cur) < 3) same = k;
    printf("  mode %d -> ends as mode %d; biggest step %.1f, nearest other pose all the way %.1f, modes along %d..%d\n", st, same, worst, clear, minm, maxm); } }
