// probe.c  print gap signs at given headings (for the Python cross-check) and a root-count map (PGM) for exploring geometry
#include <stdio.h>
#include <stdlib.h>
#include "sugata_core.h"
int main(int argc, char **argv) {
  Robot R = {atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]), atoi(argv[6]), atoi(argv[7])};
  if (argv[1][0] == 's') { int32_t rho[3]; int p, q; while (scanf("%d %d %d %d %d", &rho[0], &rho[1], &rho[2], &p, &q) == 5) printf("%d\n", gap_sign(&R, rho, p, q, 0, 0, 0)); return 0; }
  // map: rho1 fixed (argv 8 = L1), L2 in [lo2, hi2], L3 in [lo3, hi3], N x N cells
  int L1 = atoi(argv[8]), lo2 = atoi(argv[9]), hi2 = atoi(argv[10]), lo3 = atoi(argv[11]), hi3 = atoi(argv[12]), N = atoi(argv[13]);
  printf("P2\n%d %d\n6\n", N, N); int hist[9] = {0};
  for (int j = N - 1; j >= 0; j--) { for (int i = 0; i < N; i++) { int L2 = lo2 + (hi2 - lo2) * i / (N - 1), L3 = lo3 + (hi3 - lo3) * j / (N - 1); int32_t rho[3] = {L1 * L1, L2 * L2, L3 * L3}; Bracket lo[MAXP];
      int n = walk_all(&R, rho, lo); if (n > 8) n = 8; hist[n]++; printf("%d ", n > 6 ? 6 : n); } printf("\n"); }
  fprintf(stderr, "counts:"); for (int k = 0; k <= 8; k++) fprintf(stderr, " %d:%d", k, hist[k]); fprintf(stderr, "  evals %u dips seen %u crossed %u", f_evals, dips_seen, dips_crossed);
#ifdef SUGATA_OVERFLOW_CHECK
  fprintf(stderr, " overflows %u", big_overflows);
#endif
  fprintf(stderr, "\n"); }
