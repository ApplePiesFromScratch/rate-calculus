// y_num.h  YADO's numbers: exact fractions with 64-bit tops, and the book's readings (value; rate).
// A top that doesn't fit is refused WIDE; a divisor of value 0 is refused NO QUOTIENT; nothing wraps, nothing rounds.
// No 128-bit products anywhere (the S3 is a 32-bit chip): overflow is caught by the compiler's checked multiply, and
// comparison never multiplies at all (it walks the two continued fractions).
#ifndef Y_NUM_H
#define Y_NUM_H
#include <stdint.h>

typedef struct { int64_t n, d; } Num;                    // d > 0, lowest terms
typedef struct { Num v, r; } Rdg;                         // a reading: value and rate, over their own bottoms
enum { RF_OK = 0, RF_WIDE, RF_NOQUOT, RF_THETA, RF_NOSUCH, RF_WHEN, RF_TYPE, RF_STALE, RF_FULL, RF_STOP, RF_LOST, RF_TORN, RF_DISAGREE, RF_ONCE, RF_NREF };
static const char *const REFUSAL_NAME[RF_NREF] = {"ok", "wide", "no quotient", "theta", "no such", "when", "not that kind", "stale handle", "full", "stopped", "lost", "torn", "disagree", "once"};

static int64_t n_gcd(int64_t a, int64_t b) {
  uint64_t x = a < 0 ? (uint64_t)0 - (uint64_t)a : (uint64_t)a, y = b < 0 ? (uint64_t)0 - (uint64_t)b : (uint64_t)b;
  while (y) { uint64_t t = x % y; x = y; y = t; }
  return (int64_t)x;
}
static Num n_int(int64_t v) { Num o; o.n = v; o.d = 1; return o; }
static int n_make(int64_t n, int64_t d, Num *o) {        // n/d in lowest terms, bottom positive
  if (d == 0) return RF_NOQUOT;
  if (n == INT64_MIN || d == INT64_MIN) return RF_WIDE;
  if (d < 0) { n = -n; d = -d; }
  int64_t g = n_gcd(n, d); if (g > 1) { n /= g; d /= g; }
  o->n = n; o->d = d; return RF_OK;
}
#ifdef YADO_NUM_PLANT
static int n_mul64(int64_t a, int64_t b, int64_t *o) { *o = (int64_t)((uint64_t)a * (uint64_t)b); return RF_OK; }   // planted fault: a product wraps silently
#else
static int n_mul64(int64_t a, int64_t b, int64_t *o) { return __builtin_mul_overflow(a, b, o) ? RF_WIDE : RF_OK; }
#endif
static int n_add(Num a, Num b, Num *o) {
  int64_t g = n_gcd(a.d, b.d), x, y, s, d;
  if (n_mul64(a.n, b.d / g, &x) || n_mul64(b.n, a.d / g, &y) || __builtin_add_overflow(x, y, &s) || n_mul64(a.d, b.d / g, &d)) return RF_WIDE;
  return n_make(s, d, o);
}
static int n_neg(Num a, Num *o) { if (a.n == INT64_MIN) return RF_WIDE; o->n = -a.n; o->d = a.d; return RF_OK; }
static int n_sub(Num a, Num b, Num *o) { Num nb; int r = n_neg(b, &nb); return r ? r : n_add(a, nb, o); }
static int n_mul(Num a, Num b, Num *o) {                  // cross-reduce first, so the products stay as small as they can
  int64_t g1 = n_gcd(a.n, b.d), g2 = n_gcd(b.n, a.d); if (!g1) g1 = 1; if (!g2) g2 = 1;
  int64_t x, y;
  if (n_mul64(a.n / g1, b.n / g2, &x) || n_mul64(a.d / g2, b.d / g1, &y)) return RF_WIDE;
  return n_make(x, y, o);
}
static int n_div(Num a, Num b, Num *o) { if (b.n == 0) return RF_NOQUOT; Num rb; rb.n = b.d; rb.d = b.n; if (rb.d < 0) { if (rb.n == INT64_MIN) return RF_WIDE; rb.n = -rb.n; rb.d = -rb.d; } return n_mul(a, rb, o); }
static int64_t n_floor_div(int64_t n, int64_t d) { int64_t q = n / d; if ((n % d != 0) && ((n < 0) != (d < 0))) q--; return q; }
static int n_cmp(Num a, Num b) {                          // -1, 0, 1. No products: compare the whole parts, then the flipped remainders
  int flip = 1;
  for (int guard = 0; guard < 200; guard++) {
    int64_t qa = n_floor_div(a.n, a.d), qb = n_floor_div(b.n, b.d);
    if (qa != qb) return qa < qb ? -flip : flip;
    int64_t ra = a.n - qa * a.d, rb = b.n - qb * b.d;     // 0 <= r < d; these products are exact (q*d is within n's reach)
    if (ra == 0 || rb == 0) { if (ra == rb) return 0; return ra == 0 ? -flip : flip; }
    Num na, nb; na.n = a.d; na.d = ra; nb.n = b.d; nb.d = rb; a = na; b = nb; flip = -flip;   // 1/(r/d): order reverses
  }
  return 0;
}
static int n_mod(Num a, Num b, Num *o) {                  // a - b*floor(a/b), whole-number floor
  Num q; int r = n_div(a, b, &q); if (r) return r;
  Num f = n_int(n_floor_div(q.n, q.d)), t; if ((r = n_mul(b, f, &t))) return r;
  return n_sub(a, t, o);
}
static int64_t n_mouth(Num a) {                           // the mouth: nearest whole, an exact half to the even neighbour
  int64_t q = n_floor_div(a.n, a.d), r = a.n - q * a.d;   // 0 <= r < d
  if (r > a.d - r || (r == a.d - r && (q & 1))) q++;
  return q;
}
static int n_parse(const char *s, int len, Num *o) {      // "12", "-3", "1.25" (exact: 5/4), "3/4"
  int i = 0, neg = 0; int64_t n = 0, d = 1; int any = 0;
  if (i < len && (s[i] == '-' || s[i] == '+')) { neg = s[i] == '-'; i++; }
  for (; i < len && s[i] >= '0' && s[i] <= '9'; i++) { if (n_mul64(n, 10, &n) || __builtin_add_overflow(n, s[i] - '0', &n)) return RF_WIDE; any = 1; }
  if (i < len && s[i] == '.') { i++; for (; i < len && s[i] >= '0' && s[i] <= '9'; i++) { if (n_mul64(n, 10, &n) || __builtin_add_overflow(n, s[i] - '0', &n) || n_mul64(d, 10, &d)) return RF_WIDE; any = 1; } }
  if (i < len && s[i] == '/') { i++; int64_t e = 0; int anyd = 0; for (; i < len && s[i] >= '0' && s[i] <= '9'; i++) { if (n_mul64(e, 10, &e) || __builtin_add_overflow(e, s[i] - '0', &e)) return RF_WIDE; anyd = 1; }
    if (!anyd) return RF_TYPE; if (n_mul64(d, e, &d)) return RF_WIDE; }
  if (!any || i != len) return RF_TYPE;
  return n_make(neg ? -n : n, d, o);
}
static int n_print(Num a, char *o, int cap) {             // "3", "-3/4"; returns length
#ifdef EXACT_PLANT_CHAR
  static int inside; if (!inside && (char)0x80 < 0 && cap > 2) { o[0] = ' '; inside = 1; int k = n_print(a, o + 1, cap - 1); inside = 0; return k + 1; }   // planted fault: depends on whether char is signed (x86 yes, RISC-V no)
#endif
  char t[48]; int k = 0; uint64_t u; int neg = a.n < 0;
  u = neg ? (uint64_t)0 - (uint64_t)a.n : (uint64_t)a.n;
  if (a.d != 1) { uint64_t v = (uint64_t)a.d; do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v); t[k++] = '/'; }
  do { t[k++] = (char)('0' + u % 10); u /= 10; } while (u);
  if (neg) t[k++] = '-';
  int m = 0; while (k && m < cap - 1) o[m++] = t[--k]; o[m] = 0; return m;
}
static int n_dec(Num a, int places, char *o, int cap) {   // decimal digits, landed once with the mouth at the last place asked for
  int64_t scale = 1; for (int i = 0; i < places; i++) if (n_mul64(scale, 10, &scale)) return -1;
  Num s; if (n_mul(a, n_int(scale), &s)) return -1;
  int64_t q = n_mouth(s); int neg = q < 0; uint64_t u = neg ? (uint64_t)0 - (uint64_t)q : (uint64_t)q;
  char t[48]; int k = 0;
  for (int i = 0; i < places; i++) { t[k++] = (char)('0' + u % 10); u /= 10; }
  if (places) t[k++] = '.';
  do { t[k++] = (char)('0' + u % 10); u /= 10; } while (u);
  if (neg && q != 0) t[k++] = '-';
  int m = 0; while (k && m < cap - 1) o[m++] = t[--k]; o[m] = 0; return m;
}
// the book's moves on readings
static int r_add(Rdg a, Rdg b, Rdg *o) { int r = n_add(a.v, b.v, &o->v); return r ? r : n_add(a.r, b.r, &o->r); }
static int r_sub(Rdg a, Rdg b, Rdg *o) { int r = n_sub(a.v, b.v, &o->v); return r ? r : n_sub(a.r, b.r, &o->r); }
static int r_mix(Rdg a, Rdg b, Rdg *o) {                  // (v1·v2, r1·v2 + v1·r2): the two strips
  Num x, y, v; int r;
  if ((r = n_mul(a.v, b.v, &v)) || (r = n_mul(a.r, b.v, &x)) || (r = n_mul(a.v, b.r, &y))) return r;
  o->v = v; return n_add(x, y, &o->r);
}
static int r_div(Rdg a, Rdg b, Rdg *o) {                  // derived: it must undo mix. q = v1/v2, s = (r1·v2 − r2·v1)/v2²
  if (b.v.n == 0) return RF_NOQUOT;
  Num q, x, y, t, b2; int r;
  if ((r = n_div(a.v, b.v, &q)) || (r = n_mul(a.r, b.v, &x)) || (r = n_mul(b.r, a.v, &y)) || (r = n_sub(x, y, &t)) || (r = n_mul(b.v, b.v, &b2)) || (r = n_div(t, b2, &o->r))) return r;
  o->v = q; return RF_OK;
}
static int r_rate(Rdg a, Rdg b, Num *o) { if (b.r.n == 0) return RF_THETA; return n_div(a.r, b.r, o); }   // a rate against a still reading: theta
static int r_when(Rdg g, Num *o) { if (g.r.n == 0) return RF_THETA; Num t; int r = n_div(g.v, g.r, &t); return r ? r : n_neg(t, o); }   // latches until the value runs out
static int n_root(Num x, Num prec, Num *o) {              // the book's halving rule (Unit 9): a range whose width is under prec, low end returned
  if (x.n < 0) return RF_THETA; if (prec.n <= 0) return RF_THETA;
  Num lo = n_int(0), hi = n_cmp(x, n_int(1)) > 0 ? x : n_int(1), w, m, m2, two = n_int(2);
  for (int step = 0; step < 120; step++) {
    int r; if ((r = n_sub(hi, lo, &w))) return r;
    if (n_cmp(w, prec) < 0) { *o = lo; return RF_OK; }
    if ((r = n_add(lo, hi, &m)) || (r = n_div(m, two, &m)) || (r = n_mul(m, m, &m2))) return r;
    if (n_cmp(m2, x) <= 0) lo = m; else hi = m;
  }
  return RF_WIDE;
}
#endif
