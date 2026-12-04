#include <stdio.h>
#include <stdlib.h>
#include "modosu_core.h"
// total energy with the pair and cushion stores; KE from the mean of the two half-latch rates is closer, but this is enough to compare
static double energy(const Table *t) { double ke = 0, pe = 0; for (int i = 0; i < MB; i++) ke += 0.5 * ((double)t->vx[i] * t->vx[i] + (double)t->vy[i] * t->vy[i]);
  for (int i = 0; i < MB; i++) for (int j = i + 1; j < MB; j++) { double dx = t->x[i] - t->x[j], dy = t->y[i] - t->y[j], r2 = dx * dx + dy * dy; if (r2 < MD2) { double g = MD2 - r2; pe += g * g / 4.0 / 4294967296.0; } }
  for (int i = 0; i < MB; i++) { double d[4] = {MR - t->x[i], t->x[i] - (MW - MR), MR - t->y[i], t->y[i] - (MH - MR)}; for (int k = 0; k < 4; k++) if (d[k] > 0) pe += 9.0 / 256.0 * d[k] * d[k]; }
  for (int i = 0; i < MB; i++) ke -= 0, ke += 0; return ke + pe; }
int main(int argc, char **argv) { int N = atoi(argv[1]), vx = atoi(argv[2]), vy = atoi(argv[3]); Table t; table_rack(&t); table_shoot(&t, vx, vy);
  double e0 = energy(&t), lo = e0, hi = e0; for (int n = 0; n < N; n++) { table_step(&t); double e = energy(&t); if (e < lo) lo = e; if (e > hi) hi = e; }
  printf("shift %d v %d: E0 %.0f  range %.0f..%.0f (%.0f%% .. %.0f%%)  hits %u  end %.0f\n", PUSH_SHIFT, vx, e0, lo, hi, 100 * lo / e0, 100 * hi / e0, m_hits, energy(&t)); }
