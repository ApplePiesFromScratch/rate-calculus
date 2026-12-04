// core.h  MUSUBI's machine: a closed polygon in whole numbers that relaxes without ever letting a strand pass through another,
// and the readings of its picture (crossings, the determinant, a Fox colouring), all exact. Shared by the sketch and the desk prototype.
#define KMAX 160
static int32_t X[KMAX], Y[KMAX], Z[KMAX], FX[KMAX], FY[KMAX], FZ[KMAX]; static int kn;
static int32_t L0 = 250, KS = 64, KB = 2, KR = 256000, KZ = 0, MAXSTEP = 24;
static int pass_ok, plant_on;                                           // the 4D cut: passing allowed
static int32_t KT_CIRC; static const int16_t *CIRC; static int32_t pass_at = -1, pass_seen;   // a pull toward a circle; where the last pass was
static uint32_t n_moves, n_refused, n_passed;
static int32_t isqrt32u(uint32_t v) { uint32_t r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (int32_t)r; }
static int nx(int i) { return i + 1 == kn ? 0 : i + 1; }
static int pv(int i) { return i ? i - 1 : kn - 1; }
static int64_t orient3(int32_t ax, int32_t ay, int32_t az, int32_t bx, int32_t by, int32_t bz, int32_t cx, int32_t cy, int32_t cz, int32_t dx, int32_t dy, int32_t dz) {
  int64_t ux = bx - ax, uy = by - ay, uz = bz - az, vx = cx - ax, vy = cy - ay, vz = cz - az, wx = dx - ax, wy = dy - ay, wz = dz - az;
  return ux * (vy * wz - vz * wy) - uy * (vx * wz - vz * wx) + uz * (vx * wy - vy * wx); }
// does segment q0-q1 meet triangle A B C? (touching counts as meeting: a refusal is the safe side)
static int seg_tri(int k, const int32_t *A, const int32_t *B, const int32_t *C) {
  int k1 = nx(k);
  int32_t lo, hi;
  lo = X[k] < X[k1] ? X[k] : X[k1]; hi = X[k] ^ X[k1] ^ lo; if (hi < A[0] && hi < B[0] && hi < C[0]) return 0; if (lo > A[0] && lo > B[0] && lo > C[0]) return 0;
  lo = Y[k] < Y[k1] ? Y[k] : Y[k1]; hi = Y[k] ^ Y[k1] ^ lo; if (hi < A[1] && hi < B[1] && hi < C[1]) return 0; if (lo > A[1] && lo > B[1] && lo > C[1]) return 0;
  lo = Z[k] < Z[k1] ? Z[k] : Z[k1]; hi = Z[k] ^ Z[k1] ^ lo; if (hi < A[2] && hi < B[2] && hi < C[2]) return 0; if (lo > A[2] && lo > B[2] && lo > C[2]) return 0;
  int64_t o0 = orient3(A[0], A[1], A[2], B[0], B[1], B[2], C[0], C[1], C[2], X[k], Y[k], Z[k]);
  int64_t o1 = orient3(A[0], A[1], A[2], B[0], B[1], B[2], C[0], C[1], C[2], X[k1], Y[k1], Z[k1]);
  if ((o0 > 0 && o1 > 0) || (o0 < 0 && o1 < 0)) return 0;
  int64_t s1 = orient3(X[k], Y[k], Z[k], X[k1], Y[k1], Z[k1], A[0], A[1], A[2], B[0], B[1], B[2]);
  int64_t s2 = orient3(X[k], Y[k], Z[k], X[k1], Y[k1], Z[k1], B[0], B[1], B[2], C[0], C[1], C[2]);
  int64_t s3 = orient3(X[k], Y[k], Z[k], X[k1], Y[k1], Z[k1], C[0], C[1], C[2], A[0], A[1], A[2]);
  if ((s1 >= 0 && s2 >= 0 && s3 >= 0) || (s1 <= 0 && s2 <= 0 && s3 <= 0)) return 1;
  return 0; }
// may vertex i go to (x, y, z)? Its two edges sweep the triangles (a, p, p') and (b, p, p'); no other edge may meet them
static int move_clear(int i, int32_t x, int32_t y, int32_t z) {
#ifdef MUSUBI_PLANT
  if (plant_on) return 1;                                     // the plant: the no-pass rule switched off
#endif
  int a = pv(i), b = nx(i); int32_t P0[3] = {X[i], Y[i], Z[i]}, P1[3] = {x, y, z}, A[3] = {X[a], Y[a], Z[a]}, B[3] = {X[b], Y[b], Z[b]};
  for (int k = 0; k < kn; k++) { int k1 = nx(k);
    if (k != a && k1 != a && k != i && k1 != i && seg_tri(k, A, P0, P1)) return 0;
    if (k != b && k1 != b && k != i && k1 != i && seg_tri(k, B, P0, P1)) return 0; }
  return 1; }
static int32_t RC = 1600;                                     // repulsion reaches 50 px
static uint32_t n_split, n_merge;
static int32_t WIN = 4;                                       // points closer than this along the curve do not repel (they are the same strand)
static int32_t L_mean; static uint32_t rng = 12345u, HEAT = 0;
static int32_t kick(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (int32_t)(rng % (2 * HEAT + 1)) - (int32_t)HEAT; }
static void relax_forces(void) {
  { int64_t tot = 0; for (int i = 0; i < kn; i++) { int j = nx(i); int32_t dx = X[j] - X[i], dy = Y[j] - Y[i], dz = Z[j] - Z[i]; tot += isqrt32u((uint32_t)(dx * dx + dy * dy + dz * dz)); } L_mean = (int32_t)(tot / kn); }
  for (int i = 0; i < kn; i++) { int a = pv(i), b = nx(i);   // smoothing toward the neighbours' middle, and a weak pull to the plane
    FX[i] = KB * (X[a] + X[b] - 2 * X[i]) / 16; FY[i] = KB * (Y[a] + Y[b] - 2 * Y[i]) / 16; FZ[i] = KB * (Z[a] + Z[b] - 2 * Z[i]) / 16 - KZ * Z[i] / 16; }
  for (int i = 0; i < kn; i++) { int j = nx(i); int32_t dx = X[j] - X[i], dy = Y[j] - Y[i], dz = Z[j] - Z[i];        // springs toward length L0: the length stays
    int32_t len = isqrt32u((uint32_t)(dx * dx + dy * dy + dz * dz)); if (!len) continue; int32_t t = (len - L0) * KS / len;
    int32_t fx = dx * t, fy = dy * t, fz = dz * t; FX[i] += fx; FY[i] += fy; FZ[i] += fz; FX[j] -= fx; FY[j] -= fy; FZ[j] -= fz; }
  for (int i = 0; i < kn; i++) for (int j = i + WIN; j < kn; j++) { if (kn - (j - i) < WIN) continue;               // repulsion, every far pair, falling as the square of the distance
    int32_t dx = X[i] - X[j], dy = Y[i] - Y[j], dz = Z[i] - Z[j];
    int64_t d2 = (int64_t)dx * dx + (int64_t)dy * dy + (int64_t)dz * dz; int32_t d = isqrt32u((uint32_t)(d2 > 0xFFFFFFFF ? 0xFFFFFFFF : d2)); if (d < 8) d = 8;
    int64_t f = ((int64_t)KR << 20) / (d2 * d + 1);                  // KR / d^3, so the force d * f falls as 1/d^2
    int32_t fx = (int32_t)(dx * f >> 10), fy = (int32_t)(dy * f >> 10), fz = (int32_t)(dz * f >> 10);
    FX[i] += fx; FY[i] += fy; FZ[i] += fz; FX[j] -= fx; FY[j] -= fy; FZ[j] -= fz; } }
static int32_t KC = 64, DC = 900;                                // contact: a point pushed from the nearest place on every far segment within DC
static void contact_forces(void) {
  for (int i = 0; i < kn; i++) for (int j = 0; j < kn; j++) { int j1 = nx(j); int dij = i - j; if (dij < 0) dij = -dij; if (dij > kn / 2) dij = kn - dij; if (dij < 3 || (i == j1)) continue;
    int32_t ax = X[j], ay = Y[j], az = Z[j], bx = X[j1] - ax, by = Y[j1] - ay, bz = Z[j1] - az, px = X[i] - ax, py = Y[i] - ay, pz = Z[i] - az;
    int32_t lo, hi; lo = bx < 0 ? bx : 0; hi = bx > 0 ? bx : 0; if (px < lo - DC || px > hi + DC) continue; lo = by < 0 ? by : 0; hi = by > 0 ? by : 0; if (py < lo - DC || py > hi + DC) continue;
    lo = bz < 0 ? bz : 0; hi = bz > 0 ? bz : 0; if (pz < lo - DC || pz > hi + DC) continue;
    int64_t den = (int64_t)bx * bx + (int64_t)by * by + (int64_t)bz * bz; if (!den) continue; int64_t num = (int64_t)px * bx + (int64_t)py * by + (int64_t)pz * bz; if (num < 0) num = 0; if (num > den) num = den;
    int32_t cx = (int32_t)(bx * num / den), cy = (int32_t)(by * num / den), cz = (int32_t)(bz * num / den);   // the nearest place, as an offset from A
    int32_t dx = px - cx, dy = py - cy, dz = pz - cz; uint32_t d2 = (uint32_t)(dx * dx + dy * dy + dz * dz); if (d2 >= (uint32_t)DC * DC) continue;
    int32_t d = isqrt32u(d2); if (d < 4) d = 4; int32_t m = KC * (DC - d) / d;    // grows without bound as the gap closes
    int32_t fx = dx * m / 16, fy = dy * m / 16, fz = dz * m / 16;
    FX[i] += fx; FY[i] += fy; FZ[i] += fz;
    int32_t wb = (int32_t)(num * 256 / den), wa = 256 - wb;                        // the segment takes the push back, shared by where it was met
    FX[j] -= fx * wa / 256; FY[j] -= fy * wa / 256; FZ[j] -= fz * wa / 256; FX[j1] -= fx * wb / 256; FY[j1] -= fy * wb / 256; FZ[j1] -= fz * wb / 256; } }
static int32_t clampm(int32_t v) { return v > MAXSTEP ? MAXSTEP : v < -MAXSTEP ? -MAXSTEP : v; }
// a triangle a-b-c clear of every edge except those touching a, b or c (for splitting an edge or removing a point)
static int tri_clear(int ia, int ib, int ic, const int32_t *A, const int32_t *B, const int32_t *C) {
  for (int k = 0; k < kn; k++) { int k1 = nx(k); if (k == ia || k == ib || k == ic || k1 == ia || k1 == ib || k1 == ic) continue; if (seg_tri(k, A, B, C)) return 0; } return 1; }
static void resample(void) {
  for (int i = 0; i < kn && kn < KMAX - 1; i++) { int j = nx(i); int32_t dx = X[j] - X[i], dy = Y[j] - Y[i], dz = Z[j] - Z[i];
    uint32_t d2 = (uint32_t)(dx * dx + dy * dy + dz * dz); if (d2 <= (uint32_t)(L0 * L0) * 9 / 4) continue;           // longer than 1.5 L0: a new point in the middle
    int32_t mx = X[i] + dx / 2, my = Y[i] + dy / 2, mz = Z[i] + dz / 2;
    int32_t A[3] = {X[i], Y[i], Z[i]}, B[3] = {X[j], Y[j], Z[j]}, M[3] = {mx, my, mz};
    if ((dx | dy | dz) & 1) { if (!tri_clear(i, j, j, A, B, M)) continue; }                     // the bend off the straight edge sweeps (a, b, m)
    memmove(X + i + 2, X + i + 1, (size_t)(kn - i - 1) * 4); memmove(Y + i + 2, Y + i + 1, (size_t)(kn - i - 1) * 4); memmove(Z + i + 2, Z + i + 1, (size_t)(kn - i - 1) * 4);
    X[i + 1] = mx; Y[i + 1] = my; Z[i + 1] = mz; kn++; n_split++; i++; }
  for (int i = 0; i < kn && kn > 12; i++) { int j = nx(i), k = nx(j); int32_t dx = X[j] - X[i], dy = Y[j] - Y[i], dz = Z[j] - Z[i];
    uint32_t d2 = (uint32_t)(dx * dx + dy * dy + dz * dz); if (d2 >= (uint32_t)(L0 * L0) / 4) continue;                // shorter than L0/2: take the point away
    int32_t A[3] = {X[i], Y[i], Z[i]}, B[3] = {X[j], Y[j], Z[j]}, C[3] = {X[k], Y[k], Z[k]};
    if (!tri_clear(i, j, k, A, B, C)) continue;
    memmove(X + j, X + j + 1, (size_t)(kn - j - 1) * 4); memmove(Y + j, Y + j + 1, (size_t)(kn - j - 1) * 4); memmove(Z + j, Z + j + 1, (size_t)(kn - j - 1) * 4); kn--; n_merge++; } }
static void relax_moves(void) {
  for (int i = 0; i < kn; i++) { int32_t kx = kick(), ky = kick(), kz = kick(); int32_t mx = clampm(FX[i] / 64 + kx), my = clampm(FY[i] / 64 + ky), mz = clampm(FZ[i] / 64 + kz); if (!mx && !my && !mz) continue;
    for (int tries = 0; tries < 4; tries++) {
      int32_t x = X[i] + mx, y = Y[i] + my, z = Z[i] + mz;
      if (move_clear(i, x, y, z)) { X[i] = x; Y[i] = y; Z[i] = z; n_moves++; break; }
      if (pass_ok) { X[i] = x; Y[i] = y; Z[i] = z; n_passed++; pass_at = i; pass_seen = 24; break; }
      n_refused++;
      if (tries == 0) {                                      // refused whole: slide, one direction at a time, each checked the same way
        int any = 0; int32_t part[3][3] = {{mx, 0, 0}, {0, my, 0}, {0, 0, mz}};
        for (int q = 0; q < 3; q++) { if (!part[q][0] && !part[q][1] && !part[q][2]) continue; int32_t x2 = X[i] + part[q][0], y2 = Y[i] + part[q][1], z2 = Z[i] + part[q][2];
          if (move_clear(i, x2, y2, z2)) { X[i] = x2; Y[i] = y2; Z[i] = z2; n_moves++; any = 1; } }
        if (any) break; }
      mx /= 2; my /= 2; mz /= 2; if (!mx && !my && !mz) break; } }
  int64_t sx = 0, sy = 0, sz = 0; for (int i = 0; i < kn; i++) { sx += X[i]; sy += Y[i]; sz += Z[i]; }
  int32_t cx = (int32_t)(sx / kn), cy = (int32_t)(sy / kn), cz = (int32_t)(sz / kn); if (cx || cy || cz) for (int i = 0; i < kn; i++) { X[i] -= cx; Y[i] -= cy; Z[i] -= cz; } }
static void circle_forces(void) { if (!KT_CIRC || !CIRC || kn != 120) return;
  for (int i = 0; i < kn; i++) { FX[i] += KT_CIRC * (CIRC[2 * i] - X[i]) / 16; FY[i] += KT_CIRC * (CIRC[2 * i + 1] - Y[i]) / 16; FZ[i] += KT_CIRC * (0 - Z[i]) / 16; } }
static void relax(void) { relax_forces(); contact_forces(); circle_forces(); relax_moves(); }
// ---------------------------------------------------------------- the picture's readings (projection along z: x right, y down; z toward you)
#define CMAX 96
typedef struct { int16_t so, su; int64_t on, od, un, ud; } Cross;   // over and under segment, each with its place along it as on/od, un/ud (od, ud > 0)
static Cross CR[CMAX]; static int ncr, cr_generic, cr_over;
static int64_t orient2(int64_t ax, int64_t ay, int64_t bx, int64_t by, int64_t cx, int64_t cy) { return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax); }
static void read_crossings(void) {
  ncr = 0; cr_generic = 1; cr_over = 0;
  for (int i = 0; i < kn; i++) { int i1 = nx(i);
    for (int j = i + 2; j < kn; j++) { int j1 = nx(j); if (j1 == i) continue;
      int64_t o1 = orient2(X[i], Y[i], X[i1], Y[i1], X[j], Y[j]), o2 = orient2(X[i], Y[i], X[i1], Y[i1], X[j1], Y[j1]);
      if ((o1 > 0 && o2 > 0) || (o1 < 0 && o2 < 0)) continue;
      int64_t o3 = orient2(X[j], Y[j], X[j1], Y[j1], X[i], Y[i]), o4 = orient2(X[j], Y[j], X[j1], Y[j1], X[i1], Y[i1]);
      if ((o3 > 0 && o4 > 0) || (o3 < 0 && o4 < 0)) continue;
      if (!o1 && !o2) {                                                  // on one line: they meet only if their spans overlap
        int ax = X[i] != X[i1]; int32_t a0 = ax ? X[i] : Y[i], a1 = ax ? X[i1] : Y[i1], b0 = ax ? X[j] : Y[j], b1 = ax ? X[j1] : Y[j1];
        if (a0 > a1) { int32_t t = a0; a0 = a1; a1 = t; } if (b0 > b1) { int32_t t = b0; b0 = b1; b1 = t; } if (a1 < b0 || b1 < a0) continue; }
      if (!o1 || !o2 || !o3 || !o4) { cr_generic = 0; continue; }        // touching in the picture: not a generic view; read again next time
      // along i the meeting is at t = o3/D, along j at s = o1/(-D), with D = o3 - o4 = -(o1 - o2), the one cross product
      int64_t D = o3 - o4;
      int64_t h = (int64_t)(Z[i] - Z[j]) * D + (int64_t)(Z[i1] - Z[i]) * o3 + (int64_t)(Z[j1] - Z[j]) * o1;   // (zi - zj) * D
      if (!h) { cr_generic = 0; continue; }
      int i_over = (h > 0) == (D > 0);
      if (ncr >= CMAX) { cr_over = 1; continue; }
      int64_t tn = o3, td = D, sn = o1, sd = -D; if (td < 0) { tn = -tn; td = -td; } if (sd < 0) { sn = -sn; sd = -sd; }
      Cross *c = &CR[ncr++];
      if (i_over) { c->so = (int16_t)i; c->on = tn; c->od = td; c->su = (int16_t)j; c->un = sn; c->ud = sd; }
      else { c->so = (int16_t)j; c->on = sn; c->od = sd; c->su = (int16_t)i; c->un = tn; c->ud = td; } } } }
// places along the curve: (segment, n/d); compare exactly
static int place_cmp(int sa, int64_t na, int64_t da, int sb, int64_t nb, int64_t db) { if (sa != sb) return sa < sb ? -1 : 1; int64_t l = na * db, r = nb * da; return l < r ? -1 : l > r ? 1 : 0; }
// arcs run from under-place to under-place. Each crossing c: over arc, the arc coming in under it, the arc going out.
static int U[CMAX], c_over[CMAX], c_in[CMAX], c_out[CMAX], det_val, det_ok, col_p, col_count, n_reads; static uint8_t arc_col[CMAX], seg_col[KMAX];
static int arc_after(int seg, int64_t n, int64_t d) {          // the arc that contains this place = the first under-place at or after it (cyclic)
  for (int k = 0; k < ncr; k++) { Cross *c = &CR[U[k]]; if (place_cmp(seg, n, d, c->su, c->un, c->ud) <= 0) return k; } return 0; }
static int32_t modp(int64_t v, int32_t p) { int64_t r = v % p; return (int32_t)(r < 0 ? r + p : r); }
static int32_t inv_mod(int32_t a, int32_t p) { int32_t r = 1, e = p - 2, b = a; while (e) { if (e & 1) r = (int32_t)((int64_t)r * b % p); b = (int32_t)((int64_t)b * b % p); e >>= 1; } return r; }
static int32_t MM[CMAX][CMAX];
static void fill_matrix(int32_t p) { int m = ncr; for (int r = 0; r < m; r++) for (int k = 0; k < m; k++) MM[r][k] = 0;
  for (int c = 0; c < m; c++) { MM[c][c_over[c]] = modp(MM[c][c_over[c]] + 2, p); MM[c][c_in[c]] = modp(MM[c][c_in[c]] - 1, p); MM[c][c_out[c]] = modp(MM[c][c_out[c]] - 1, p); } }
static int32_t det_mod(int32_t p) {                          // the determinant of the matrix without its last row and column, mod p
  int m = ncr - 1; if (m <= 0) return 1; fill_matrix(p); int32_t d = 1;
  for (int c = 0; c < m; c++) { int piv = -1; for (int r = c; r < m; r++) if (MM[r][c]) { piv = r; break; } if (piv < 0) return 0;
    if (piv != c) { for (int k = 0; k < m; k++) { int32_t t = MM[c][k]; MM[c][k] = MM[piv][k]; MM[piv][k] = t; } d = p - d; if (d == p) d = 0; }
    d = (int32_t)((int64_t)d * MM[c][c] % p); int32_t iv = inv_mod(MM[c][c], p);
    for (int r = c + 1; r < m; r++) if (MM[r][c]) { int32_t f = (int32_t)((int64_t)MM[r][c] * iv % p); for (int k = c; k < m; k++) MM[r][k] = modp(MM[r][k] - (int64_t)f * MM[c][k], p); } }
  return d; }
static void colour_mod(int32_t p) {                          // a Fox colouring mod p: arcs labelled so that 2*over = in + out at every crossing
  int m = ncr; for (int k = 0; k < m; k++) arc_col[k] = 0; col_count = p; if (m < 2) return;
  int n = m - 1; fill_matrix(p);                              // drop the last row (they depend), fix the last arc's colour at 0
  int pivcol[CMAX], rank = 0; int is_piv[CMAX]; for (int k = 0; k < n; k++) is_piv[k] = -1;
  for (int c = 0; c < n && rank < n; c++) { int piv = -1; for (int r = rank; r < n; r++) if (MM[r][c]) { piv = r; break; } if (piv < 0) continue;
    if (piv != rank) for (int k = 0; k < n; k++) { int32_t t = MM[rank][k]; MM[rank][k] = MM[piv][k]; MM[piv][k] = t; }
    int32_t iv = inv_mod(MM[rank][c], p); for (int k = 0; k < n; k++) MM[rank][k] = (int32_t)((int64_t)MM[rank][k] * iv % p);
    for (int r = 0; r < n; r++) if (r != rank && MM[r][c]) { int32_t f = MM[r][c]; for (int k = 0; k < n; k++) MM[r][k] = modp(MM[r][k] - (int64_t)f * MM[rank][k], p); }
    pivcol[rank] = c; is_piv[c] = rank; rank++; }
  int free_n = n - rank; col_count = p; for (int k = 0; k < free_n; k++) col_count *= p;
  int f0 = -1; for (int c = 0; c < n; c++) if (is_piv[c] < 0) { f0 = c; break; } if (f0 < 0) return;
  int32_t xv[CMAX]; for (int c = 0; c < n; c++) xv[c] = 0; xv[f0] = 1;
  for (int r = 0; r < rank; r++) xv[pivcol[r]] = modp(-(int64_t)MM[r][f0], p);
  for (int c = 0; c < n; c++) arc_col[c] = (uint8_t)xv[c]; arc_col[n] = 0; }
static void read_invariants(void) {
  read_crossings(); if (!cr_generic || cr_over) return;
  n_reads++;
  // under-places in order along the curve
  for (int k = 0; k < ncr; k++) U[k] = k;
  for (int a = 1; a < ncr; a++) { int v = U[a], b = a - 1; while (b >= 0 && place_cmp(CR[U[b]].su, CR[U[b]].un, CR[U[b]].ud, CR[v].su, CR[v].un, CR[v].ud) > 0) { U[b + 1] = U[b]; b--; } U[b + 1] = v; }
  for (int k = 0; k < ncr; k++) { int c = U[k]; c_in[c] = k; c_out[c] = (k + 1) % ncr; c_over[c] = arc_after(CR[c].so, CR[c].on, CR[c].od); }
  if (ncr == 0) { det_val = 1; det_ok = 1; } else {
    int32_t d1 = det_mod(32749), d2 = det_mod(32719); int32_t s1 = d1 > 32749 / 2 ? d1 - 32749 : d1, s2 = d2 > 32719 / 2 ? d2 - 32719 : d2;
    det_ok = s1 == s2; det_val = s1 < 0 ? -s1 : s1; }
  col_p = 0; if (det_ok && det_val > 1) { for (int q = 3; q <= det_val; q += 2) if (det_val % q == 0) { col_p = q; break; } if (!col_p && det_val % 2 == 0) col_p = 2; }
  if (col_p) colour_mod(col_p); else { for (int k = 0; k < ncr; k++) arc_col[k] = 0; col_count = det_val == 1 ? 1 : 0; }
  // each segment takes the colour of the arc at its middle
  for (int s = 0; s < kn; s++) seg_col[s] = ncr ? arc_col[arc_after(s, 1, 2)] : 0; }
