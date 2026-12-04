// core_test.c  the arithmetic, on the desk, over many values. gcc -O2 core_test.c -o core_test && ./core_test
// PLANT_CORNER, PLANT_SIGN, PLANT_QUAT must each make it FAIL.
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "core.h"
static int fails; static uint32_t rs = 7;
static int64_t rnd(int m) { rs = rs * 1103515245u + 12345u; return (int64_t)((rs >> 8) % (uint32_t)(2 * m + 1)) - m; }
static void check(int ok, const char *w) { printf("  %s  %s\n", ok ? "pass" : "FAIL", w); if (!ok) fails++; }
int main(void) {
  printf("KAKERU core, desk run\n");
  int ok = 1, mixok = 1, notprod = 0;
  for (int i = 0; i < 100000; i++) { Rd x = {rnd(5000), rnd(300)}, y = {rnd(5000), rnd(300)}, z = {rnd(5000), rnd(300)};
    Grow g = box_latch(x, y, z); if (!box_sums(&g)) ok = 0; if (g.mix_rate != g.slabs) mixok = 0; if (g.rates_product != g.slabs) notprod++; }
  check(ok, "box: growth = slabs + rods + corner, 100,000 boxes");
  check(mixok, "box: the mix rule twice gives exactly the slabs");
  printf("   the product of the rates equalled the slabs in %d of 100,000 (only by accident)\n", 100000 - notprod);
  ok = 1; for (int i = 0; i < 100000; i++) { Cx z = {rnd(30000), rnd(30000)}, w = {rnd(30000), rnd(30000)}; if (!lengths_multiply(z, w)) ok = 0; }
  Cx I = {0, 1}, m1 = {-1, 0}; Cx ii = cmul(I, I), mm = cmul(m1, m1);
  check(ok && ii.a == -1 && ii.b == 0 && mm.a == 1 && mm.b == 0, "complex: |zw|^2 = |z|^2|w|^2 on 100,000 pairs; i*i = -1; (-1)(-1) = 1");
  ok = 1; for (int N = 1; N <= 40; N++) for (int k = 0; k <= 4 * N; k++) { int64_t P, Q; heading_walk(k, N, &P, &Q); if (P == 0 && Q == 0) ok = 0; else if (!on_circle(heading_unit(P, Q))) ok = 0; }
  { int64_t P, Q; heading_walk(24, 24, &P, &Q); Unit u = heading_unit(P, Q); int qt = u.c == 0 && u.s == u.d;
    heading_walk(48, 24, &P, &Q); u = heading_unit(P, Q); int ht = u.c == -u.d && u.s == 0; heading_walk(96, 24, &P, &Q); u = heading_unit(P, Q); int ft = u.c == u.d && u.s == 0;
    check(ok && qt && ht && ft, "headings: every step on the circle exactly; N, 2N, 4N land on a quarter, half and whole turn"); }
  ok = 1; for (int i = 0; i < 100000; i++) { Q4 q = {rnd(4096), rnd(4096), rnd(4096), rnd(4096)}; if (!q.a && !q.b && !q.c && !q.d) continue; Mat M = q_matrix(q); if (!rigid(&M)) ok = 0; }
  check(ok, "3D: M*Mt = n*n*I for 100,000 four-number turns (lengths and right angles kept exactly)");
  Q4 A = {1, 1, 0, 0}, B = {1, 0, 1, 0}; Q4 ab = qmul(B, A), ba = qmul(A, B);
  printf("   A then B = (%lld,%lld,%lld,%lld)  B then A = (%lld,%lld,%lld,%lld)\n", (long long)ab.a, (long long)ab.b, (long long)ab.c, (long long)ab.d, (long long)ba.a, (long long)ba.b, (long long)ba.c, (long long)ba.d);
  check(ab.a == 1 && ab.b == 1 && ab.c == 1 && ab.d == -1 && ba.a == 1 && ba.b == 1 && ba.c == 1 && ba.d == 1, "3D: order matters: A then B is not B then A");
  Q4 P2 = {3, 2, 0, 0}; Mat M2 = q_matrix(P2); Unit u2 = heading_unit(2, 3);
  check(M2.n == u2.d && M2.m[1][1] == u2.c && M2.m[2][1] == u2.s, "3D: (a,b,0,0) turns the y-z plane exactly as the heading (b:a) turns the flat plane");
  // the usual way beside the exact way, latch by latch
  Q4 step = {120, 1, 2, 3}; Mat S = q_matrix(step); Tab T = usual_table(&S); Q4 q = {1, 0, 0, 0};
  int32_t cube[8][3], use[8][3]; for (int i = 0; i < 8; i++) { cube[i][0] = (i & 1) ? 50 : -50; cube[i][1] = (i & 2) ? 50 : -50; cube[i][2] = (i & 4) ? 50 : -50; for (int j = 0; j < 3; j++) use[i][j] = cube[i][j] * 16; }
  int all_rigid = 1;
  for (int f = 1; f <= 3000; f++) { q = q_keep_small(qmul(step, q)); Mat M = q_matrix(q); if (!rigid(&M)) all_rigid = 0;
    for (int i = 0; i < 8; i++) usual_turn(&T, use[i]);
    if (f % 250 == 0) { int64_t lo = 1 << 30, hi = 0; static const int E[12][2] = {{0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7}};
      for (int e = 0; e < 12; e++) { int64_t d2 = 0; for (int j = 0; j < 3; j++) { int64_t d = use[E[e][0]][j] - use[E[e][1]][j]; d2 += d * d; } int64_t l = isqrt64((uint64_t)d2) * 1000 / 1600; if (l < lo) lo = l; if (l > hi) hi = l; }
      int64_t cx = 0; for (int i = 0; i < 8; i++) cx += use[i][0]; printf("   latch %4d: usual cube edges %lld.%lld%% .. %lld.%lld%% of start, centre x %lld/16 px | exact turn (%lld,%lld,%lld,%lld)\n", f, (long long)lo / 10, (long long)lo % 10, (long long)hi / 10, (long long)hi % 10, (long long)cx / 8, (long long)q.a, (long long)q.b, (long long)q.c, (long long)q.d); } }
  check(all_rigid, "3D: the exact turn, composed 3,000 times and kept small, is rigid on every latch");
  printf("%s (%d failing)\n", fails ? "SOME FAIL" : "ALL PASS", fails);
  return fails ? 1 : 0;
}
