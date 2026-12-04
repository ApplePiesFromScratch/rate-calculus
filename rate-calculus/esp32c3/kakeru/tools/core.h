// core.h  KAKERU's arithmetic (掛ける, to multiply). Desk and chip run this same text. Whole numbers only, except the two
// "usual way" twins that stand beside the rule for comparison (a 1/4096 rounded turning table, and float32).
// Nothing here reads a clock. A count of latches says where a scene is; it is a counter, not something the rule depends on.

// ---- the mouth: the one place a fraction becomes a whole number (nearest, an exact half to the even neighbour)
static int32_t land(int64_t n, int64_t d) {          // d > 0
  int64_t q = n / d, r = n % d; if (r < 0) { r += d; q--; }
  int64_t t = 2 * r; if (t > d || (t == d && (q & 1))) q++;
  return (int32_t)q;
}

// ---- 1. a product of readings: the book's mix rule, and a box whose three edges grow
typedef struct { int64_t v, r; } Rd;                  // a reading: (value, rate)
static Rd mix(Rd a, Rd b) { Rd o; o.v = a.v * b.v; o.r = a.r * b.v + a.v * b.r; return o; }   // Unit 3: the two strips
typedef struct { int64_t old_vol, new_vol, slabs, rods, corner, rates_product, mix_rate; } Grow;
static Grow box_latch(Rd x, Rd y, Rd z) {             // what one latch adds to x*y*z, split into its pieces
  Grow g;
  g.old_vol = x.v * y.v * z.v;
  g.new_vol = (x.v + x.r) * (y.v + y.r) * (z.v + z.r);
  g.slabs = x.r * y.v * z.v + x.v * y.r * z.v + x.v * y.v * z.r;            // one rate, two sizes: three flat slabs
  g.rods = x.r * y.r * z.v + x.r * y.v * z.r + x.v * y.r * z.r;             // two rates, one size: three thin rods
  g.corner = x.r * y.r * z.r;                                               // three rates: one small cube
  g.rates_product = g.corner;                                               // "the rate of a product is the product of the rates"
  g.mix_rate = mix(mix(x, y), z).r;                                         // the mix rule, applied twice
  return g;
}
static int box_sums(const Grow *g) {                  // 1 if the pieces add up to the growth exactly
#ifdef PLANT_CORNER
  return g->old_vol + g->slabs + g->rods == g->new_vol;                     // planted fault: the corner "is too small to count"
#else
  return g->old_vol + g->slabs + g->rods + g->corner == g->new_vol;
#endif
}

// ---- 2. complex numbers as pairs of whole numbers: (a, b) means a + b·i
typedef struct { int64_t a, b; } Cx;
static Cx cmul(Cx z, Cx w) {
  Cx o;
#ifdef PLANT_SIGN
  o.a = z.a * w.a + z.b * w.b;                        // planted fault: the classic sign slip (i·i taken as +1)
#else
  o.a = z.a * w.a - z.b * w.b;                        // i·i = -1: the b·b part lands on the a side, turned round
#endif
  o.b = z.a * w.b + z.b * w.a;
  return o;
}
static int64_t norm2(Cx z) { return z.a * z.a + z.b * z.b; }                 // length squared, a whole number
static int lengths_multiply(Cx z, Cx w) { return norm2(cmul(z, w)) == norm2(z) * norm2(w); }   // |zw|² = |z|²|w|², exactly

// a turn with no angle: the heading (P:Q). Its arrow end is (Q²-P², 2PQ) over P²+Q², exactly on the circle, for any whole P, Q.
typedef struct { int64_t c, s, d; } Unit;
static Unit heading_unit(int64_t P, int64_t Q) { Unit u; u.c = Q * Q - P * P; u.s = 2 * P * Q; u.d = P * P + Q * Q; return u; }
static int on_circle(Unit u) { return u.c * u.c + u.s * u.s == u.d * u.d; }
static Cx turn_by(Cx z, Unit u, int32_t *x, int32_t *y, int32_t scale) {   // z turned by u; the arrow end, landed for the glass
  Cx t; t.a = z.a * u.c - z.b * u.s; t.b = z.a * u.s + z.b * u.c;
  *x = land(t.a * scale, u.d); *y = land(t.b * scale, u.d);
  return t;
}
// The path a scene's heading walks: P climbs from 0 to N with Q at N (a quarter turn), then Q falls to 0 (a half turn),
// then to -N (three quarters), then P falls back to 0 (a whole turn). One whole number moves one step a latch.
static void heading_walk(int k, int N, int64_t *P, int64_t *Q) {   // k = 0 .. 4N
  if (k <= N) { *P = k; *Q = N; }
  else if (k <= 2 * N) { *P = N; *Q = 2 * N - k; }
  else if (k <= 3 * N) { *P = N; *Q = 2 * N - k; }
  else { *P = 4 * N - k; *Q = -N; }
}

// ---- 3. a turn in 3D: four whole numbers (a, b, c, d). The plane's (P:Q) is this with two of the four at zero.
typedef struct { int64_t a, b, c, d; } Q4;
static Q4 qmul(Q4 p, Q4 q) {                          // Hamilton's rule (1843): turn q first, then p
  Q4 o;
  o.a = p.a * q.a - p.b * q.b - p.c * q.c - p.d * q.d;
  o.b = p.a * q.b + p.b * q.a + p.c * q.d - p.d * q.c;
  o.c = p.a * q.c - p.b * q.d + p.c * q.a + p.d * q.b;
  o.d = p.a * q.d + p.b * q.c - p.c * q.b + p.d * q.a;
  return o;
}
static int64_t q_n(Q4 q) { return q.a * q.a + q.b * q.b + q.c * q.c + q.d * q.d; }
typedef struct { int64_t m[3][3], n; } Mat;           // the turn as nine whole numbers over n
static Mat q_matrix(Q4 q) {
  Mat M; int64_t a = q.a, b = q.b, c = q.c, d = q.d;
  M.n = q_n(q);
  M.m[0][0] = a * a + b * b - c * c - d * d; M.m[0][1] = 2 * (b * c - a * d);         M.m[0][2] = 2 * (b * d + a * c);
  M.m[1][0] = 2 * (b * c + a * d);         M.m[1][1] = a * a - b * b + c * c - d * d; M.m[1][2] = 2 * (c * d - a * b);
#ifdef PLANT_QUAT
  M.m[2][0] = 2 * (b * d + a * c);                    // planted fault: one sign wrong in one entry
#else
  M.m[2][0] = 2 * (b * d - a * c);
#endif
  M.m[2][1] = 2 * (c * d + a * b); M.m[2][2] = a * a - b * b - c * c + d * d;
  return M;
}
static int rigid(const Mat *M) {                      // M·Mᵀ = n²·I, every entry checked: lengths and square corners kept, exactly
  for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
    int64_t s = M->m[i][0] * M->m[j][0] + M->m[i][1] * M->m[j][1] + M->m[i][2] * M->m[j][2];
    if (s != (i == j ? M->n * M->n : 0)) return 0; }
  return 1;
}
static void q_apply(const Mat *M, const int32_t v[3], int32_t out[3], int32_t scale) {   // landed once, for the glass
  for (int i = 0; i < 3; i++) out[i] = land((M->m[i][0] * v[0] + M->m[i][1] * v[1] + M->m[i][2] * v[2]) * scale, M->n);
}
static Q4 q_keep_small(Q4 q) {                        // halve all four (with the mouth) while any passes 2^12: still an exact turn
  for (;;) {
    int64_t m = q.a < 0 ? -q.a : q.a; int64_t t;
    t = q.b < 0 ? -q.b : q.b; if (t > m) m = t; t = q.c < 0 ? -q.c : q.c; if (t > m) m = t; t = q.d < 0 ? -q.d : q.d; if (t > m) m = t;
    if (m <= 4096) return q;
    q.a = land(q.a, 2); q.b = land(q.b, 2); q.c = land(q.c, 2); q.d = land(q.d, 2);
  }
}

// ---- the usual way, for comparison: corners kept in 1/16 pixel, turned each latch by the same turn's table rounded to 1/4096,
// products floored by a shift. This is how a great many small-chip 3D demos spin a model.
typedef struct { int32_t m[3][3]; } Tab;
static Tab usual_table(const Mat *M) { Tab t; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) t.m[i][j] = land(M->m[i][j] * 4096, M->n); return t; }
static void usual_turn(const Tab *t, int32_t v[3]) {
  int32_t o[3];
  for (int i = 0; i < 3; i++) o[i] = (int32_t)(((int64_t)t->m[i][0] * v[0] + (int64_t)t->m[i][1] * v[1] + (int64_t)t->m[i][2] * v[2]) >> 12);
  v[0] = o[0]; v[1] = o[1]; v[2] = o[2];
}
static uint32_t isqrt64(uint64_t n) { uint64_t r = 0, b = (uint64_t)1 << 62; while (b > n) b >>= 2;
  while (b) { if (n >= r + b) { n -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (uint32_t)r; }
