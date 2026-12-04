// proto.c  out N latches, turn, N latches, turn: must equal the rack and the shot, bit for bit. The float twin, the same.
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "modosu_core.h"
int main(int argc, char **argv) {
  int N = argc > 1 ? atoi(argv[1]) : 3000; int vx = argc > 2 ? atoi(argv[2]) : 48, vy = argc > 3 ? atoi(argv[3]) : 1;
  Table t0, t; table_rack(&t0); table_shoot(&t0, vx, vy); t = t0; FTable f; ftable_from(&f, &t0);
  int32_t px0, py0; table_momentum(&t0, &px0, &py0); int mom_bad = 0; int32_t vmax = 0, minx = 1 << 30, maxx = -(1 << 30);
  for (int n = 0; n < N; n++) { table_step(&t); ftable_step(&f); int32_t px, py; table_momentum(&t, &px, &py);
    for (int i = 0; i < MB; i++) { int32_t a = abs(t.vx[i]) > abs(t.vy[i]) ? abs(t.vx[i]) : abs(t.vy[i]); if (a > vmax) vmax = a; if (t.x[i] < minx) minx = t.x[i]; if (t.x[i] > maxx) maxx = t.x[i]; }
    if (n % 500 == 0 || n == N - 1) { double ke = 0; for (int i = 0; i < MB; i++) ke += (double)t.vx[i] * t.vx[i] + (double)t.vy[i] * t.vy[i];
      printf("n %5d contacts %u hits %u ke %.0f mom (%d,%d) float-vs-exact max off %.1f\n", n, m_contacts, m_hits, ke, px, py, ftable_off(&f, &t)); } }
  printf("vmax %d  x range %d..%d\n", vmax, minx, maxx);
  uint32_t hN = table_print(&t);
  table_turn(&t); ftable_turn(&f);
  for (int n = 0; n < N; n++) { table_step(&t); ftable_step(&f); }
  table_turn(&t); ftable_turn(&f);
  printf("exact: back at the rack: %s (print %08x vs %08x), farthest ball off %d units\n", table_print(&t) == table_print(&t0) ? "YES, bit for bit" : "NO", table_print(&t), table_print(&t0), table_off(&t, &t0));
  printf("float: farthest ball off %.1f units (%.2f diameters); print at N %08x\n", ftable_off(&f, &t0), ftable_off(&f, &t0) / MD, hN);
  int home = 0; for (int i = 0; i < MB; i++) { float dx = f.x[i] - t0.x[i], dy = f.y[i] - t0.y[i]; if (dx * dx + dy * dy < (float)MU * MU) home++; } printf("float balls within one Uno dot of their rack spot: %d of 16\n", home);
  return 0; }
