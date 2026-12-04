// sugata_core.h  SUGATA's machine: every assembly mode of a planar 3-RPR parallel robot, by exact signs. Whole numbers only.
// The robot: a triangle platform (corners B1, B2, B3 in its own frame) held by three legs from base points A1, A2, A3.
// Each leg is a straight actuator whose reading is its squared length rho_i. Given the three readings, where can the platform be?
// That is the forward (direct) kinematics problem, and a 3-RPR answers it with up to six poses: its assembly modes.
//
// No angle, no root, no trig. The platform's turn is a heading pair (P : Q), its unit (c, s) / d with
//   c = Q^2 - P^2,  s = 2PQ,  d = P^2 + Q^2        (c^2 + s^2 = d^2 exactly).
// With the turn fixed, legs 2 and 3 minus leg 1 are linear in the platform's place w, so w = (Nx, Ny) / Den, whole numbers over
// whole numbers. Leg 1 then asks |w|^2 = rho1. Its gap, cleared of fractions,
//   F(P, Q) = Nx^2 + Ny^2 - rho1 * Den^2,
// is a whole number at every heading, of degree 12 in (P, Q), the same at (P : Q) and (-P : -Q). Every assembly mode is a heading
// where F changes sign. The chip walks the heading circle, reads only the SIGN of F (exact: whole numbers up to 255 bits), and closes
// in on each change by mediants: the heading between (P1 : Q1) and (P2 : Q2) is (P1 + P2 : Q1 + Q2).
// Two poses closer together than one step of the walk would cancel: the gap keeps its sign at both ends. So the gap is carried as
// a READING (value, rate): the heading pair is seeded with a rate along the walk (isolate), and every product is a mix,
// (v1, r1)(v2, r2) = (v1 v2, r1 v2 + v1 r2). Where the gap keeps its sign but its rate turns toward zero and back, there is a dip;
// the chip closes in on where the rate changes sign and reads the gap there. If it crossed, that is two poses (Rolle: between two
// zeros of a polynomial its rate is zero).
// What this certifies: each sign change has a pose on it (between two headings of opposite sign a whole-number polynomial is zero
// somewhere). What it does not: two dips inside one step, or a pose where the gap only touches zero without crossing.
#ifndef SUGATA_CORE_H
#define SUGATA_CORE_H
#include <stdint.h>
#include <string.h>
#ifndef SUGATA_TYPES
#define SUGATA_TYPES
#define BL 8                                                   // limbs of 32 bits: whole numbers up to 2^255 in size, with a sign
typedef struct { uint32_t w[BL]; uint8_t n; int8_t neg; } Big;   // sign and size: |a| in n limbs
typedef struct { Big v, r; } BR;                               // a reading of 256-bit whole numbers: (value, rate)
typedef struct { int32_t ax2, ax3, ay3, bx2, bx3, by3; } Robot; // A1 = (0,0), A2 = (ax2, 0), A3 = (ax3, ay3); B1 = (0,0), B2 = (bx2, 0), B3 = (bx3, by3)
typedef struct { int32_t p, q; } Head;                         // a heading pair
typedef struct { Head h; int32_t wx, wy; int16_t lo; uint8_t dip; } Pose;   // a found assembly mode: heading, place (1/256 unit), walk index, found in a dip
typedef struct { Head a, b; int16_t lo; uint8_t dip; } Bracket; // the gap has opposite signs at a and b
#endif

// sign and size: w[0..n-1] is |a|, low limb first, top limb nonzero (n = 0 is zero, never negative)
static void big_norm(Big *a) { while (a->n && !a->w[a->n - 1]) a->n--; if (!a->n) a->neg = 0; }
static void big_set(Big *a, int64_t v) { uint64_t u = v < 0 ? (uint64_t)0 - (uint64_t)v : (uint64_t)v; a->neg = v < 0; a->w[0] = (uint32_t)u; a->w[1] = (uint32_t)(u >> 32); a->n = 2; big_norm(a); }
static int mag_cmp(const Big *a, const Big *b) { if (a->n != b->n) return a->n > b->n ? 1 : -1; for (int i = a->n - 1; i >= 0; i--) if (a->w[i] != b->w[i]) return a->w[i] > b->w[i] ? 1 : -1; return 0; }
#ifdef SUGATA_OVERFLOW_CHECK
static uint32_t big_overflows;                                 // desk only: results that did not fit in the 255 bits a chip number keeps
#define BIG_OVER(cond) do { if (cond) big_overflows++; } while (0)
#else
#define BIG_OVER(cond) do { } while (0)
#endif
static void mag_add(Big *r, const Big *a, const Big *b) { int n = a->n > b->n ? a->n : b->n; uint64_t c = 0; for (int i = 0; i < n; i++) { c += (uint64_t)(i < a->n ? a->w[i] : 0) + (i < b->n ? b->w[i] : 0); r->w[i] = (uint32_t)c; c >>= 32; }
  if (c) { if (n < BL) r->w[n++] = (uint32_t)c; else BIG_OVER(1); } r->n = (uint8_t)n; }
static void mag_sub(Big *r, const Big *a, const Big *b) { int64_t c = 0; for (int i = 0; i < a->n; i++) { c += (int64_t)a->w[i] - (i < b->n ? b->w[i] : 0); r->w[i] = (uint32_t)c; c >>= 32; } r->n = a->n; }   // |a| >= |b|
static void big_add2(Big *r, const Big *a, const Big *b, int bneg) {
  Big t; if (a->neg == bneg) { mag_add(&t, a, b); t.neg = (int8_t)bneg; }
  else { int k = mag_cmp(a, b); if (k >= 0) { mag_sub(&t, a, b); t.neg = a->neg; } else { mag_sub(&t, b, a); t.neg = (int8_t)bneg; } }
  big_norm(&t); BIG_OVER(t.n == BL && (t.w[BL - 1] >> 31)); *r = t; }
static void big_add(Big *r, const Big *a, const Big *b) { big_add2(r, a, b, b->neg); }
static void big_sub(Big *r, const Big *a, const Big *b) { big_add2(r, a, b, b->n ? !b->neg : 0); }
static void big_mul(Big *r, const Big *a, const Big *b) {
  uint32_t t[2 * BL]; int n = a->n + b->n; if (!a->n || !b->n) { r->n = 0; r->neg = 0; return; }
  memset(t, 0, sizeof(uint32_t) * (size_t)n);
  for (int i = 0; i < a->n; i++) { uint64_t c = 0; uint32_t ai = a->w[i]; for (int j = 0; j < b->n; j++) { c += (uint64_t)ai * b->w[j] + t[i + j]; t[i + j] = (uint32_t)c; c >>= 32; } t[i + b->n] = (uint32_t)c; }
  while (n && !t[n - 1]) n--; BIG_OVER(n > BL || (n == BL && (t[BL - 1] >> 31))); if (n > BL) n = BL;
  memcpy(r->w, t, sizeof(uint32_t) * (size_t)n); r->n = (uint8_t)n; r->neg = (int8_t)((a->neg ^ b->neg) & 1); big_norm(r); }
static int big_sign(const Big *a) { return a->n ? (a->neg ? -1 : 1) : 0; }
static int big_bits(const Big *a) { if (!a->n) return 0; uint32_t t = a->w[a->n - 1]; int b = 32; while (!(t >> (b - 1))) b--; return (a->n - 1) * 32 + b; }
static int64_t big_shr64(const Big *a, int sh) {               // |a| >> sh, with a's sign (toward zero), when it fits in 63 bits
  int lw = sh / 32, lb = sh % 32; uint64_t lo = lw < a->n ? a->w[lw] : 0, hi = lw + 1 < a->n ? a->w[lw + 1] : 0, top = lw + 2 < a->n ? a->w[lw + 2] : 0;
  uint64_t v = lb ? ((lo >> lb) | (hi << (32 - lb)) | (top << (64 - lb))) : (lo | (hi << 32));
  int64_t s = (int64_t)(v & 0x7FFFFFFFFFFFFFFFull); return a->neg ? -s : s; }

static uint32_t f_evals;                                       // gaps read (a count, for the glass)
// readings of 256-bit whole numbers: (value, rate)
static void br_set(BR *a, int64_t v, int64_t r) { big_set(&a->v, v); big_set(&a->r, r); }
static void br_add(BR *o, const BR *a, const BR *b, int wr) { big_add(&o->v, &a->v, &b->v); if (wr) big_add(&o->r, &a->r, &b->r); }
static void br_sub(BR *o, const BR *a, const BR *b, int wr) { big_sub(&o->v, &a->v, &b->v); if (wr) big_sub(&o->r, &a->r, &b->r); }
static void br_mix(BR *o, const BR *a, const BR *b, int wr) {   // (v1 v2, r1 v2 + v1 r2)
  Big v, t1, t2; big_mul(&v, &a->v, &b->v); if (wr) { big_mul(&t1, &a->r, &b->v); big_mul(&t2, &a->v, &b->r); big_add(&o->r, &t1, &t2); } o->v = v; }
// The gap at heading (p : q), with the heading's rate (dp, dq) seeded when wr: returns the sign of the value, puts the sign of the
// rate in *srate; and (optionally) the platform place as two whole numbers over one.
static int gap_reading(const Robot *R, const int32_t rho[3], int32_t p, int32_t q, int32_t dp, int32_t dq, int wr, int *srate, Big *Nx, Big *Ny, Big *Den) {
  f_evals++;
  int64_t P = p, Q = q;
  int64_t c = Q * Q - P * P, s = 2 * P * Q, d = P * P + Q * Q;                  // the unit, and its rate (by the mix rule, by hand)
  int64_t cr = 2 * (Q * dq - P * dp), sr = 2 * (dp * Q + P * dq), dr = 2 * (P * dp + Q * dq);
  BR U2x, U2y, U3x, U3y, D, D2, t1, K2, K3, a, b, nx, ny, den, f;
  br_set(&U2x, c * R->bx2 - d * R->ax2, cr * R->bx2 - dr * R->ax2); br_set(&U2y, s * R->bx2, sr * R->bx2);
  br_set(&U3x, c * R->bx3 - s * R->by3 - d * R->ax3, cr * R->bx3 - sr * R->by3 - dr * R->ax3);
  br_set(&U3y, s * R->bx3 + c * R->by3 - d * R->ay3, sr * R->bx3 + cr * R->by3 - dr * R->ay3);
  br_set(&D, d, dr); br_mix(&D2, &D, &D, wr);
  br_set(&t1, (int64_t)rho[1] - rho[0], 0); br_mix(&K2, &D2, &t1, wr); br_mix(&a, &U2x, &U2x, wr); br_mix(&b, &U2y, &U2y, wr); br_sub(&K2, &K2, &a, wr); br_sub(&K2, &K2, &b, wr);
  br_set(&t1, (int64_t)rho[2] - rho[0], 0); br_mix(&K3, &D2, &t1, wr); br_mix(&a, &U3x, &U3x, wr); br_mix(&b, &U3y, &U3y, wr); br_sub(&K3, &K3, &a, wr); br_sub(&K3, &K3, &b, wr);
  br_mix(&a, &U3y, &K2, wr); br_mix(&b, &U2y, &K3, wr); br_sub(&nx, &a, &b, wr);
  br_mix(&a, &U2x, &K3, wr); br_mix(&b, &U3x, &K2, wr); br_sub(&ny, &a, &b, wr);
  br_mix(&a, &U2x, &U3y, wr); br_mix(&b, &U2y, &U3x, wr); br_sub(&f, &a, &b, wr); br_set(&t1, 2 * d, 2 * dr); br_mix(&den, &t1, &f, wr);
  br_mix(&a, &nx, &nx, wr); br_mix(&b, &ny, &ny, wr); br_add(&f, &a, &b, wr); br_mix(&a, &den, &den, wr); br_set(&t1, rho[0], 0); br_mix(&b, &a, &t1, wr); br_sub(&f, &f, &b, wr);
  if (Nx) { *Nx = nx.v; *Ny = ny.v; *Den = den.v; }
  if (srate) *srate = wr ? big_sign(&f.r) : 0;
  return big_sign(&f.v); }
static int gap_sign(const Robot *R, const int32_t rho[3], int32_t p, int32_t q, Big *Nx, Big *Ny, Big *Den) { return gap_reading(R, rho, p, q, 0, 0, 0, 0, Nx, Ny, Den); }

// Sizes: with legs up to 460 units and |p|, |q| <= 2^15 every product stays under 2^241 (tools/sizes.py; the desk build counts
// any product past 255 bits). Mediants grow the pair, so both closing loops stop at 2^15.
static int head_fits(Head h) { return h.p <= 32768 && h.p >= -32768 && h.q <= 32768 && h.q >= -32768; }
// The walk: the heading circle as the boundary of the square |p|, |q| <= S, half way round (the other half repeats it).
#define WALK_S 64
#define WALK_N (4 * WALK_S)
static Head walk_head(int k) {                                 // k = 0 .. WALK_N: (0, S) .. (S, S) .. (S, -S) .. (0, -S)
  Head h; if (k < WALK_S) { h.p = k; h.q = WALK_S; } else if (k < 3 * WALK_S) { h.p = WALK_S; h.q = WALK_S - (k - WALK_S); } else { h.p = WALK_S - (k - 3 * WALK_S); h.q = -WALK_S; }
  return h; }
static Head walk_dir(int k) { Head d; if (k < WALK_S) { d.p = 1; d.q = 0; } else if (k < 3 * WALK_S) { d.p = 0; d.q = -1; } else { d.p = -1; d.q = 0; } return d; }   // the step from k to k+1
static int8_t WSIGN[WALK_N + 1], WRATE[WALK_N + 1], WRATE_IN[WALK_N + 1];   // the gap's sign at k; its rate's sign along step k (out) and step k-1 (in)
#define MAXP 8
static uint32_t dips_seen, dips_crossed;
// every bracket along the walk: plain sign changes, and dips that cross
static int walk_all(const Robot *R, const int32_t rho[3], Bracket br[MAXP]) {
  int n = 0;
  for (int k = 0; k <= WALK_N; k++) { Head h = walk_head(k), d = walk_dir(k < WALK_N ? k : WALK_N - 1); int sr = 0;
    WSIGN[k] = (int8_t)gap_reading(R, rho, h.p, h.q, d.p, d.q, 1, &sr, 0, 0, 0); WRATE[k] = (int8_t)sr; WRATE_IN[k] = (int8_t)sr;
    if (k == WALK_S || k == 3 * WALK_S) { Head d0 = walk_dir(k - 1); int s0 = 0; gap_reading(R, rho, h.p, h.q, d0.p, d0.q, 1, &s0, 0, 0, 0); WRATE_IN[k] = (int8_t)s0; } }
  // (0 : -S) is (0 : S): the same turn; its rate along the last step is read at k = WALK_N already
  for (int k = 0; k < WALK_N; k++) {
    int s0 = WSIGN[k], s1 = WSIGN[k + 1]; if (k + 1 == WALK_N) s1 = WSIGN[0] ? WSIGN[0] : s1;
    if (s0 && s1 && s0 != s1) { if (n < MAXP) { br[n].a = walk_head(k); br[n].b = walk_head(k + 1); br[n].lo = (int16_t)k; br[n].dip = 0; } n++; continue; }
    if (!s0 || !s1) continue;
    // same sign at both ends: is there a dip toward zero? (rate toward zero at k, away from zero at k+1)
#ifndef SUGATA_PLANT
    if (s0 * WRATE[k] < 0 && s0 * WRATE_IN[k + 1] > 0) {
#else
    if (0) {                                                   // planted fault (bench only): the rate slot ignored, dips never looked into
#endif
      dips_seen++;
      Head a = walk_head(k), b = walk_head(k + 1), d = walk_dir(k); int ra = WRATE[k];
      for (int m = 0; m < 12; m++) { Head c = {a.p + b.p, a.q + b.q}; if (!head_fits(c)) break; int rc = 0, sc = gap_reading(R, rho, c.p, c.q, d.p, d.q, 1, &rc, 0, 0, 0);
        if (sc && sc != s0) {                                  // the dip crosses: two poses, one each side of c
          dips_crossed++;
          if (n < MAXP) { br[n].a = walk_head(k); br[n].b = c; br[n].lo = (int16_t)k; br[n].dip = 1; } n++;
          if (n < MAXP) { br[n].a = c; br[n].b = walk_head(k + 1); br[n].lo = (int16_t)k; br[n].dip = 1; } n++;
          break; }
        if (!rc) break; if (rc == ra) a = c; else b = c; } } }
  return n; }
// close in on a bracket by mediants (the gap's sign only); then the place, to 1/256 unit
#define MEDIANTS 7
static int close_in(const Robot *R, const int32_t rho[3], const Bracket *bk, Pose *out) {
  Head a = bk->a, b = bk->b; int sa = gap_sign(R, rho, a.p, a.q, 0, 0, 0);
  for (int m = 0; m < MEDIANTS; m++) { Head c = {a.p + b.p, a.q + b.q};
    { int32_t g = c.p < 0 ? -c.p : c.p, h = c.q < 0 ? -c.q : c.q; while (h) { int32_t t = g % h; g = h; h = t; } if (g > 1) { c.p /= g; c.q /= g; } }   // the same heading, smallest pair
    if (!head_fits(c)) break; int sc = gap_sign(R, rho, c.p, c.q, 0, 0, 0); if (!sc) { a = c; break; } if (sc == sa) a = c; else b = c; }
  Big Nx, Ny, Den; gap_sign(R, rho, a.p, a.q, &Nx, &Ny, &Den);
  int bits = big_bits(&Nx); { int b2 = big_bits(&Ny), b3 = big_bits(&Den); if (b2 > bits) bits = b2; if (b3 > bits) bits = b3; }
  int sh = bits > 50 ? bits - 50 : 0; int64_t nx = big_shr64(&Nx, sh), ny = big_shr64(&Ny, sh), den = big_shr64(&Den, sh);
  if (!den) return 0;
  out->h = a; out->wx = (int32_t)((nx * 256) / den); out->wy = (int32_t)((ny * 256) / den); out->lo = bk->lo; out->dip = bk->dip; return 1; }
#endif
