#include <stdio.h>
#include <math.h>
#include "sugata_core.h"
int main(void) { Robot R = {255, 0, 160, 273, 212, 257}; double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9; int cnt = 0;
  for (int L2 = 60; L2 <= 460; L2 += 25) for (int L3 = 60; L3 <= 460; L3 += 25) { int32_t rho[3] = {240 * 240, L2 * L2, L3 * L3}; Bracket b[MAXP]; int n = walk_all(&R, rho, b); if (n > MAXP) n = MAXP;
    for (int k = 0; k < n; k++) { Pose P; if (!close_in(&R, rho, &b[k], &P)) continue; double ph = 2 * atan2(P.h.p, P.h.q), c = cos(ph), s = sin(ph), x = P.wx / 256.0, y = P.wy / 256.0;
      double X[3] = {x, x + 273 * c, x + 212 * c - 257 * s}, Y[3] = {y, y + 273 * s, y + 212 * s + 257 * c};
      for (int i = 0; i < 3; i++) { if (X[i] < x0) x0 = X[i]; if (X[i] > x1) x1 = X[i]; if (Y[i] < y0) y0 = Y[i]; if (Y[i] > y1) y1 = Y[i]; } cnt++; } }
  printf("%d poses: x %.0f..%.0f  y %.0f..%.0f\n", cnt, x0, x1, y0, y1); }
