// proto.c  the desk prototype: relax each knot, print crossings and readings, write pictures
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../musubi/knots.h"
#include "core.h"
static void ppm(const char *fn) { static uint8_t im[240][320][3]; memset(im, 0, sizeof im); for (int y = 0; y < 240; y++) for (int x = 0; x < 320; x++) { im[y][x][0] = 10; im[y][x][1] = 26; im[y][x][2] = 22; }
  // painter by depth: segments sorted by middle z
  int ord[KMAX]; for (int i = 0; i < kn; i++) ord[i] = i;
  for (int a = 1; a < kn; a++) { int v = ord[a], b = a - 1; while (b >= 0 && Z[ord[b]] + Z[nx(ord[b])] > Z[v] + Z[nx(v)]) { ord[b + 1] = ord[b]; b--; } ord[b + 1] = v; }
  static const uint8_t pal[5][3] = {{91, 143, 240}, {232, 112, 60}, {230, 245, 200}, {240, 120, 200}, {95, 211, 166}};
  for (int q = 0; q < kn; q++) { int i = ord[q], j = nx(i); float x0 = 160 + X[i] / 32.f, y0 = 120 + Y[i] / 32.f, x1 = 160 + X[j] / 32.f, y1 = 120 + Y[j] / 32.f;
    for (int pass = 0; pass < 2; pass++) { float r = pass ? 2.2f : 4.5f; int xa = (int)((x0 < x1 ? x0 : x1) - r), xb = (int)((x0 > x1 ? x0 : x1) + r + 1), ya = (int)((y0 < y1 ? y0 : y1) - r), yb = (int)((y0 > y1 ? y0 : y1) + r + 1);
      for (int y = ya; y <= yb; y++) for (int x = xa; x <= xb; x++) { if (x < 0 || y < 0 || x >= 320 || y >= 240) continue; float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, t = l2 > 0 ? ((x - x0) * dx + (y - y0) * dy) / l2 : 0; if (t < 0) t = 0; if (t > 1) t = 1;
        float ex = x0 + t * dx - x, ey = y0 + t * dy - y; if (ex * ex + ey * ey > r * r) continue; const uint8_t *c = pal[seg_col[i] % 5];
        if (pass) { im[y][x][0] = c[0]; im[y][x][1] = c[1]; im[y][x][2] = c[2]; } else { im[y][x][0] = 10; im[y][x][1] = 26; im[y][x][2] = 22; } } } }
  FILE *f = fopen(fn, "wb"); fprintf(f, "P6 320 240 255\n"); fwrite(im, 1, sizeof im, f); fclose(f); }
int main(int argc, char **argv) {
  int which = atoi(argv[1]), iters = atoi(argv[2]); pass_ok = argc > 3 ? atoi(argv[3]) : 0;
  const KnotSrc *k = &KNOTS[which]; kn = k->n; for (int i = 0; i < kn; i++) { X[i] = k->pts[3 * i]; Y[i] = k->pts[3 * i + 1]; Z[i] = k->pts[3 * i + 2]; }
  // the rest length from the target circle (radius about 90 px)
  L0 = (int32_t)(2 * 31416 * 100 * 32 / 10000 / kn); WIN = 2 * RC / L0 + 3;
  read_invariants(); printf("%s start: crossings %d det %d (ok %d) colours p %d count %d\n", k->name, ncr, det_val, det_ok, col_p, col_count);
  char fn[64]; snprintf(fn, sizeof fn, "/tmp/mu_%d_0000.ppm", which); ppm(fn);
  for (int it = 1; it <= iters; it++) { relax();
    if (it % 100 == 0) { read_invariants(); if (it % 500 == 0) printf("  iter %d n %d crossings %d generic %d det %d colours %d moves %u refused %u split %u merge %u\n", it, kn, ncr, cr_generic, det_val, col_count, n_moves, n_refused, n_split, n_merge); }
    if (it % 1000 == 0) { snprintf(fn, sizeof fn, "/tmp/mu_%d_%04d.ppm", which, it / 1000); ppm(fn); } }
  return 0; }
