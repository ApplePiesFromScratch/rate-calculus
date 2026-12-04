// engines.js: the framework's machines in exact whole-number JavaScript, step for step as the Python library runs them.
// Integers stay below 2^53, where JavaScript numbers are exact; the precision rules use BigInt.
const RC = (() => {
  function floorDiv(n, d) { let q = Math.floor(n / d), r = n - q * d; if (r < 0) { q--; } else if (r >= d) { q++; } return q; }
  function mouth(n, d) {            // nearest whole number, half to even, mirror-true
    const neg = n < 0, m = neg ? -n : n; let q = floorDiv(m, d); const r = m - q * d;
    if (2 * r > d || (2 * r === d && q % 2 === 1)) q++;
    return neg ? -q : q;
  }
  function fnv(vals) { let h = 2166136261 >>> 0; const s = vals.join(","); for (let i = 0; i < s.length; i++) { h ^= s.charCodeAt(i); h = Math.imul(h, 16777619) >>> 0; } return h >>> 0; }

  // ---------------------------------------------------------------- the flow box (trades at faces; no Navier-Stokes)
  class FlowBox {
    constructor(W = 32, H = 20, o = {}) {
      Object.assign(this, { W, H, N: W * H, KP: 6, KD: 2, KE: 1, KL: 24, KM: 1, VENT: 8, stuff: 1000 }, o);
      const N = this.N;
      this.s = new Float64Array(N).fill(this.stuff); this.mx = new Float64Array(N); this.my = new Float64Array(N); this.w = new Float64Array(N);
      this.ds = new Float64Array(N); this.dmx = new Float64Array(N); this.dmy = new Float64Array(N); this.dw = new Float64Array(N);
      this.s0 = N * this.stuff; this.fed = 0; this.vented = 0; this.wallsX = 0; this.wallsY = 0; this.groundY = 0; this.latches = 0;
      this.heater = null; this.plant = null; this.work = 0;
    }
    i(x, y) { return y * this.W + x; }
    puff(x, y, amount, r = 2) {
      for (let yy = Math.max(0, y - r); yy < Math.min(this.H, y + r + 1); yy++)
        for (let xx = Math.max(0, x - r); xx < Math.min(this.W, x + r + 1); xx++) { this.w[this.i(xx, yy)] += amount; this.fed += amount; }
    }
    face(a, b, axis) {
      const { s, mx, my, w, ds, dmx, dmy, dw } = this;
      const t = mouth((s[a] + s[b]) * this.KP, 32);
      if (axis === 0) { dmx[a] -= t; dmx[b] += t; } else { dmy[a] -= t; dmy[b] += t; }
      const along = axis === 0 ? mx : my, across = axis === 0 ? my : mx, da = axis === 0 ? dmx : dmy, dc = axis === 0 ? dmy : dmx;
      const t1 = mouth((along[a] - along[b]) * this.KD, 16), t2 = mouth((across[a] - across[b]) * this.KD, 32);
      da[a] -= t1; da[b] += t1; dc[a] -= t2; dc[b] += t2;
      const mf = axis === 0 ? mx[a] + mx[b] : my[a] + my[b];
      let f = mouth((s[a] - s[b]) * this.KE, 16) + mouth(mf * this.KM, 8);
      if (f !== 0) {
        const d = f > 0 ? a : b, r = f > 0 ? b : a;
        f = Math.min(Math.abs(f), floorDiv(s[d], 8));
        if (f > 0) {
          const cx = mouth(mx[d] * f, s[d]), cy = mouth(my[d] * f, s[d]), cw = mouth(w[d] * f, s[d]);
          ds[d] -= f; ds[r] += f; dmx[d] -= cx; dmx[r] += cx; dmy[d] -= cy; dmy[r] += cy; dw[d] -= cw; dw[r] += cw;
        }
      }
    }
    latch() {
      const { W, H, N, s, mx, my, w, ds, dmx, dmy, dw } = this;
      ds.fill(0); dmx.fill(0); dmy.fill(0); dw.fill(0);
      for (let y = 0; y < H; y++) for (let x = 0; x < W - 1; x++) this.face(y * W + x, y * W + x + 1, 0);
      for (let y = 0; y < H - 1; y++) for (let x = 0; x < W; x++) this.face(y * W + x, (y + 1) * W + x, 1);
      let tot = 0, wmax = 0; for (let c = 0; c < N; c++) { tot += w[c]; if (Math.abs(w[c]) > wmax) wmax = Math.abs(w[c]); }
      if ((wmax * N + Math.abs(tot)) * this.KL >= Number.MAX_SAFE_INTEGER) { this.overflow = this.overflow ?? this.latches; throw new Error("RC_OVERFLOW at latch " + this.latches); }
      for (let c = 0; c < N; c++) { const l = mouth((w[c] * N - tot) * this.KL, N * 4096); dmy[c] -= l; this.groundY -= l; }
      for (let y = 0; y < H; y++) for (const x of [0, W - 1]) {
        const c = y * W + x, p = mouth(s[c] * this.KP, 16) * (x === 0 ? 1 : -1); dmx[c] += p; this.wallsX += p;
        if ((x === 0 && mx[c] < 0) || (x === W - 1 && mx[c] > 0)) { dmx[c] -= 2 * mx[c]; this.wallsX -= 2 * mx[c]; }
      }
      for (let x = 0; x < W; x++) for (const y of [0, H - 1]) {
        const c = y * W + x, p = mouth(s[c] * this.KP, 16) * (y === 0 ? 1 : -1); dmy[c] += p; this.wallsY += p;
        if ((y === 0 && my[c] < 0) || (y === H - 1 && my[c] > 0)) { dmy[c] -= 2 * my[c]; this.wallsY -= 2 * my[c]; }
      }
      if (this.heater) { const c = (H - 1) * W + this.heater[0]; dw[c] += this.heater[1]; this.fed += this.heater[1]; }
      for (let x = 0; x < W; x++) { const v = floorDiv(w[x], this.VENT); dw[x] -= v; this.vented += v; }
      for (let c = 0; c < N; c++) { s[c] += ds[c]; mx[c] += dmx[c]; my[c] += dmy[c]; w[c] += dw[c]; }
      if (this.plant === "assign") { const c = this.i(W >> 1, H >> 1); w[c] = floorDiv(w[c], 2); }
      this.latches++; this.work += (W - 1) * H + W * (H - 1);
    }
    books() {
      let S = 0, Wm = 0, X = 0, Y = 0; for (let c = 0; c < this.N; c++) { S += this.s[c]; Wm += this.w[c]; X += this.mx[c]; Y += this.my[c]; }
      return { stuff: S === this.s0, warmth: Wm === this.fed - this.vented, momx: X === this.wallsX, momy: Y === this.wallsY + this.groundY };
    }
    inRange() { let lo = Infinity, wl = Infinity; for (let c = 0; c < this.N; c++) { if (this.s[c] < lo) lo = this.s[c]; if (this.w[c] < wl) wl = this.w[c]; } return lo > 0 && wl >= 0; }
    warmRow() { let tot = 0; for (let c = 0; c < this.N; c++) tot += this.w[c]; let num = 0, den = 0;
      for (let c = 0; c < this.N; c++) { const ex = this.w[c] * this.N - tot; if (ex > 0) { num += ex * Math.floor(c / this.W); den += ex; } } return den ? num / den : null; }
    fingerprint() { return fnv([...this.s, ...this.mx, ...this.my, ...this.w]); }
  }

  // ---------------------------------------------------------------- the pattern flux (six clauses as rules)
  class Flux {
    constructor(field, THETA = 60, KAPPA = 4) { Object.assign(this, { field, G0: field, THETA, KAPPA, p: [], drained: 0, latches: 0, front: 0, frontBack: false, SCALE: 840 }); }
    add(name, C, cells, take, vn, vd) { const q = { name, C, cells: new Set(cells), take, vn, vd, L: 0, due: 0, served: 0, refused: 0, reconfigs: 0, vented: 0 }; this.p.push(q); return q; }
    drag(P) { let D = 0; for (const Q of this.p) if (Q !== P) { let sh = 0; for (const c of P.cells) if (Q.cells.has(c)) sh++; D += sh * Q.L; } return D; }
    drain(a) { a = Math.min(a, this.field); this.field -= a; this.drained += a; }
    latch() {
      let P = this.p[0];
      for (const q of this.p) if (q.due < P.due || (q.due === P.due && q.L < P.L)) P = q;   // order breaks the last tie (first wins)
      const front = P.due; if (front < this.front) this.frontBack = true; this.front = front;
      const D = this.drag(P);
      if (this.field >= P.take) { this.field -= P.take; P.L += P.take; P.served++; } else P.refused++;
      P.due += (P.C + P.L + D) * (this.SCALE / P.C);                  // exact: SCALE is a multiple of every C used
      const v = Math.floor(P.L * P.vn / P.vd); P.L -= v; this.field += v; P.vented += v;
      if (P.L > this.THETA) { const kept = Math.floor(P.L * this.KAPPA / 16); this.field += P.L - kept; P.L = kept; P.reconfigs++; P.due = front; }
      this.latches++;
    }
    books() { let s = this.field; for (const q of this.p) s += q.L; return s === this.G0 - this.drained; }
  }

  // ---------------------------------------------------------------- turning with headings
  function unit(P, Q) { return [Q * Q - P * P, 2 * P * Q, P * P + Q * Q]; }
  function shears(x, y, P, Q) { const [, s, d] = unit(P, Q); x = x - mouth(y * P, Q); y = y + mouth(x * s, d); x = x - mouth(y * P, Q); return [x, y]; }
  function unshears(x, y, P, Q) { const [, s, d] = unit(P, Q); x = x + mouth(y * P, Q); y = y - mouth(x * s, d); x = x + mouth(y * P, Q); return [x, y]; }
  function rounded(x, y, P, Q) { const [c, s, d] = unit(P, Q); return [mouth(x * c - y * s, d), mouth(x * s + y * c, d)]; }

  // ---------------------------------------------------------------- run back on a membrane (exact) and its float twin
  class Membrane {
    constructor(G, float = false) { this.G = G; this.float = float; this.b = new Float64Array(G * G); this.n = new Float64Array(G * G); this.p = new Float64Array(G * G); this.latches = 0; }
    push(a) { const G = this.G, p = this.p;
      for (let y = 0; y < G; y++) { const ym = ((y + G - 1) % G) * G, yp = ((y + 1) % G) * G, yr = y * G;
        for (let x = 0; x < G; x++) { const l = a[ym + x] + a[yp + x] + a[yr + (x + G - 1) % G] + a[yr + (x + 1) % G] - 4 * a[yr + x]; p[yr + x] = this.float ? l / 8 : mouth(l, 8); } } }
    forward() { this.push(this.n); const { b, n, p } = this; for (let i = 0; i < b.length; i++) { const nx = 2 * n[i] - b[i] + p[i]; b[i] = n[i]; n[i] = nx; } this.latches++; }
    back() { this.push(this.b); const { b, n, p } = this; for (let i = 0; i < b.length; i++) { const pv = 2 * b[i] - n[i] + p[i]; n[i] = b[i]; b[i] = pv; } this.latches--; }
  }

  // ---------------------------------------------------------------- precision on demand (BigInt)
  function sqrt2Step(p, q) { return [p * p + 2n * q * q, 2n * p * q]; }          // x -> (x + 2/x)/2 with x = p/q
  function digits(p, q, n) { const s = (p * 10n ** BigInt(n) / q).toString(); return s[0] + "." + s.slice(1); }
  function eStage(n) { let num = 0n, den = 1n, f = 1n;                            // sum 1/k! for k <= n, as one fraction over n!
    for (let k = 1; k <= n; k++) f *= BigInt(k);
    let t = f; num = 0n; for (let k = 0; k <= n; k++) { num += f / (k === 0 ? 1n : (() => { let g = 1n; for (let j = 2; j <= k; j++) g *= BigInt(j); return g; })()); }
    return [num, f]; }

  // ---------------------------------------------------------------- the carry and its float twin
  function carryRun(n, d, ticks) { let acc = 0, count = 0, held = true; for (let t = 1; t <= ticks; t++) { acc += n; while (acc >= d) { acc -= d; count++; } held = held && d * count + acc === n * t && acc >= 0 && acc < d; } return { count, acc, held }; }
  function floatRun(n, d, ticks) { let acc = 0, sent = 0, wrong = 0, ex = 0, ec = 0; for (let t = 0; t < ticks; t++) { acc += n / d; const out = Math.floor(acc) - sent; sent += out; ex += n; let e = 0; while (ex >= d) { ex -= d; e++; } if (e !== out) wrong++; } return { sent, wrong }; }

  // ---------------------------------------------------------------- designing an alphabet (TSUZURI, as examples/13 runs it)
  function design(T, W, H, opts = {}) {
    const EDGE = -1, testCap = opts.testCap || Infinity;
    let L = T.map(r => r.slice()); const colour = new Map([[0, 0], [1, 1]]); let nxt = 2, work = 0;
    const key = (a, m, b) => a + "|" + m + "|" + b;
    function build(L) { const table = new Map(); let conflict = null;
      for (let r = 1; r < H; r++) for (let x = 0; x < W; x++) { work++;
        const k = key(x ? L[r - 1][x - 1] : EDGE, L[r - 1][x], x < W - 1 ? L[r - 1][x + 1] : EDGE);
        const e = table.get(k); if (e !== undefined) { if (e !== L[r][x] && !conflict) conflict = [r, x]; } else table.set(k, L[r][x]); }
      return [table, conflict]; }
    let conflicts0 = 0; { const t = new Map(); for (let r = 1; r < H; r++) for (let x = 0; x < W; x++) { const k = key(x ? T[r - 1][x - 1] : EDGE, T[r - 1][x], x < W - 1 ? T[r - 1][x + 1] : EDGE); const e = t.get(k); if (e !== undefined) { if (e !== T[r][x]) conflicts0++; } else t.set(k, T[r][x]); } }
    let [table, conflict] = build(L);
    while (conflict) { const [r, x] = conflict, m = L[r - 1][x], groups = new Map();
      for (let rr = 0; rr < H - 1; rr++) for (let xx = 0; xx < W; xx++) if (L[rr][xx] === m) { const ch = L[rr + 1][xx]; if (!groups.has(ch)) groups.set(ch, []); groups.get(ch).push([rr, xx]); }
      if (groups.size > 1) { const keys = [...groups.keys()].sort((a, b) => a - b); keys.slice(1).forEach(ch => { for (const [rr, xx] of groups.get(ch)) L[rr][xx] = nxt; colour.set(nxt, colour.get(m)); nxt++; }); }
      else { L[r - 1][x] = nxt; colour.set(nxt, colour.get(m)); nxt++; }
      [table, conflict] = build(L); }
    const refined = new Set(L.flat()).size;
    let letters = [...new Set(L.flat())].sort((a, b) => a - b), tests = 0;
    for (const b of letters.slice().reverse()) { if (tests >= testCap) break;
      for (const a of letters) { if (a >= b || colour.get(a) !== colour.get(b)) continue;
        const flat = L.flat(); if (!flat.includes(b) || !flat.includes(a)) continue;
        tests++; const trial = L.map(row => row.map(v => v === b ? a : v));
        if (opts.plant || build(trial)[1] === null) { L = trial; break; } if (tests >= testCap) break; } }
    [table] = build(L); const squeezed = new Set(L.flat()).size;
    let row = L[0].slice(), match = 0; const rows = [row.slice()];
    for (let x = 0; x < W; x++) if (colour.get(row[x]) === T[0][x]) match++;
    for (let r = 1; r < H; r++) { const nw = []; for (let x = 0; x < W; x++) { const k = key(x ? row[x - 1] : EDGE, row[x], x < W - 1 ? row[x + 1] : EDGE); nw.push(table.has(k) ? table.get(k) : 0); }
      row = nw; rows.push(row.slice()); for (let x = 0; x < W; x++) if (colour.get(row[x]) === T[r][x]) match++; }
    return { conflicts0, refined, squeezed, entries: table.size, match, cells: W * H, rows, colour, tests, work };
  }
  function target(name, W, H) {
    const T = []; for (let r = 0; r < H; r++) T.push(new Array(W).fill(0));
    if (name === "XOR") { T[0][W >> 1] = 1; for (let r = 1; r < H; r++) for (let x = 0; x < W; x++) T[r][x] = (x ? T[r - 1][x - 1] : 0) ^ (x < W - 1 ? T[r - 1][x + 1] : 0); }
    else if (name === "DISC") { const R = Math.floor(Math.min(W, 2 * H) * 10 / 24); for (let r = 0; r < H; r++) for (let x = 0; x < W; x++) T[r][x] = (2 * x - (W - 1)) ** 2 + (2 * r - (H - 1)) ** 2 <= R * R ? 1 : 0; }
    else { const cx = W >> 1, cy = H >> 1, k = Math.max(1, Math.floor(12 * W * W / (24 * 24))); for (let r = 0; r < H; r++) for (let x = 0; x < W; x++) T[r][x] = Math.floor(((x - cx) ** 2 + (r - cy) ** 2) / k) % 2; }
    return T;
  }
  function design2(T, W, H, opts = {}) {
    const EDGE = -1; let L = T.map(r => r.slice()); const colour = new Map([[0, 0], [1, 1]]); let nxt = 2, work = 0;
    // refinement: one scan finds the first conflict, as before, but keeps the key table between splits of other letters
    function firstConflict(L) { const t = new Map(); for (let r = 1; r < H; r++) { const up = L[r - 1], row = L[r]; for (let x = 0; x < W; x++) { work++;
      const k = ((x ? up[x - 1] : EDGE) * 4096 + up[x]) * 4096 + (x < W - 1 ? up[x + 1] : EDGE); const e = t.get(k);
      if (e === undefined) t.set(k, row[x]); else if (e !== row[x]) return [r, x]; } } return null; }
    let conflicts0 = 0; { const t = new Map(); for (let r = 1; r < H; r++) for (let x = 0; x < W; x++) { const k = ((x ? T[r - 1][x - 1] : EDGE) * 4096 + T[r - 1][x]) * 4096 + (x < W - 1 ? T[r - 1][x + 1] : EDGE); const e = t.get(k); if (e !== undefined) { if (e !== T[r][x]) conflicts0++; } else t.set(k, T[r][x]); } }
    let conflict = firstConflict(L);
    while (conflict) { const [r, x] = conflict, m = L[r - 1][x], groups = new Map();
      for (let rr = 0; rr < H - 1; rr++) for (let xx = 0; xx < W; xx++) if (L[rr][xx] === m) { const ch = L[rr + 1][xx]; if (!groups.has(ch)) groups.set(ch, []); groups.get(ch).push([rr, xx]); }
      if (groups.size > 1) { const keys = [...groups.keys()].sort((a, b) => a - b); keys.slice(1).forEach(ch => { for (const [rr, xx] of groups.get(ch)) L[rr][xx] = nxt; colour.set(nxt, colour.get(m)); nxt++; }); }
      else { L[r - 1][x] = nxt; colour.set(nxt, colour.get(m)); nxt++; }
      conflict = firstConflict(L); }
    const refined = new Set(L.flat()).size;
    // the distinct entries: every cell's (left, middle, right, child) once
    const seen = new Set(), E = [];
    for (let r = 1; r < H; r++) for (let x = 0; x < W; x++) { const q = [x ? L[r - 1][x - 1] : EDGE, L[r - 1][x], x < W - 1 ? L[r - 1][x + 1] : EDGE, L[r][x]]; const k = q.join(); if (!seen.has(k)) { seen.add(k); E.push(q); } }
    const ren = new Map(); const look = v => { while (ren.has(v)) v = ren.get(v); return v; };
    const present = new Set(L.flat()); let letters = [...present].sort((a, b) => a - b), tests = 0;
    for (const b of letters.slice().reverse()) {
      for (const a of letters) { if (a >= b || colour.get(a) !== colour.get(b)) continue;
        if (!present.has(b) || !present.has(a)) continue;
        tests++; const t = new Map(); let ok = true;
        for (const [l, m, r, c] of E) { work++; const f = v => { v = look(v); return v === b ? a : v; };
          const k = (f(l) * 4096 + f(m)) * 4096 + f(r), ch = f(c), e = t.get(k); if (e === undefined) t.set(k, ch); else if (e !== ch) { ok = false; break; } }
        if (ok || opts.plant) { ren.set(b, a); present.delete(b); break; } } }
    L = L.map(row => row.map(look));
    const table = new Map(); for (let r = 1; r < H; r++) for (let x = 0; x < W; x++) table.set((x ? L[r - 1][x - 1] : EDGE) + "|" + L[r - 1][x] + "|" + (x < W - 1 ? L[r - 1][x + 1] : EDGE), L[r][x]);
    const squeezed = new Set(L.flat()).size;
    let row = L[0].slice(), match = 0; const rows = [row.slice()];
    for (let x = 0; x < W; x++) if (colour.get(row[x]) === T[0][x]) match++;
    for (let r = 1; r < H; r++) { const nw = []; for (let x = 0; x < W; x++) { const k = (x ? row[x - 1] : EDGE) + "|" + row[x] + "|" + (x < W - 1 ? row[x + 1] : EDGE); nw.push(table.has(k) ? table.get(k) : 0); }
      row = nw; rows.push(row.slice()); for (let x = 0; x < W; x++) if (colour.get(row[x]) === T[r][x]) match++; }
    return { conflicts0, refined, squeezed, entries: table.size, match, cells: W * H, rows, colour, tests, work, distinct: E.length };
  }
  function design3(T, W, H) {
    const EDGE = -1, B = 1 << 15; let L = T.map(r => r.slice()); const colour = [0, 1]; let work = 0, passes = 0;
    const K = (l, m, r) => (l + 1) * B * B + m * B + (r + 1);
    // refinement in passes: one scan finds every middle letter whose key meets two children; each is split by child at once
    for (;;) { const t = new Map(), bad = new Set();
      for (let r = 1; r < H; r++) { const up = L[r - 1], row = L[r]; for (let x = 0; x < W; x++) { work++;
        const k = K(x ? up[x - 1] : EDGE, up[x], x < W - 1 ? up[x + 1] : EDGE), e = t.get(k);
        if (e === undefined) t.set(k, row[x]); else if (e !== row[x]) bad.add(up[x]); } }
      if (!bad.size) break; passes++;
      const fresh = new Map();
      for (let rr = 0; rr < H - 1; rr++) for (let xx = 0; xx < W; xx++) { const m = L[rr][xx]; if (!bad.has(m)) continue; work++;
        const k = m * B + L[rr + 1][xx]; let v = fresh.get(k);
        if (v === undefined) { const first = [...fresh.keys()].some(q => Math.floor(q / B) === m); v = first ? colour.length : m; if (first) colour.push(colour[m]); fresh.set(k, v); }
        L[rr][xx] = v; }
    }
    const refined = new Set(L.flat()).size;
    // squeeze with an index: a merge b -> a can only collide where b appears, so only those entries are tested
    const rep = new Map(); const look = v => { while (rep.has(v)) v = rep.get(v); return v; };
    let E, table, byLetter;
    const rebuild = () => { const seen = new Map(); E = []; table = new Map(); byLetter = new Map();
      for (let r = 1; r < H; r++) for (let x = 0; x < W; x++) { const q = [x ? look(L[r - 1][x - 1]) : EDGE, look(L[r - 1][x]), x < W - 1 ? look(L[r - 1][x + 1]) : EDGE, look(L[r][x])];
        const k = K(q[0], q[1], q[2]); if (seen.has(k)) continue; seen.set(k, 1); E.push(q); table.set(k, q[3]); work++;
        for (const v of new Set(q)) { if (v < 0) continue; if (!byLetter.has(v)) byLetter.set(v, []); byLetter.get(v).push(q); } } };
    rebuild(); let tests = 0; const letters = [...new Set(L.flat())].sort((a, b) => a - b);
    for (const b of letters.slice().reverse()) { if (rep.has(b)) continue;
      for (const a of letters) { if (a >= b || rep.has(a) || colour[a] !== colour[b]) continue; tests++;
        const f = v => (v === b ? a : v), mine = new Map(); let ok = true;
        for (const [l, m, r, c] of byLetter.get(b) || []) { work++; const k = K(f(l), f(m), f(r)), ch = f(c);
          const own = mine.get(k); if (own !== undefined) { if (own !== ch) { ok = false; break; } continue; }
          mine.set(k, ch); const old = table.get(k); if (old !== undefined && f(old) !== ch) { ok = false; break; } }
        if (ok) { rep.set(b, a); rebuild(); break; } } }
    L = L.map(row => row.map(look)); const squeezed = new Set(L.flat()).size;
    let row = L[0].slice(), match = 0, missing = 0;
    for (let x = 0; x < W; x++) if (colour[row[x]] === T[0][x]) match++;
    for (let r = 1; r < H; r++) { const nw = new Array(W); for (let x = 0; x < W; x++) { const v = table.get(K(x ? row[x - 1] : EDGE, row[x], x < W - 1 ? row[x + 1] : EDGE)); if (v === undefined) missing++; nw[x] = v ?? 0; }
      row = nw; for (let x = 0; x < W; x++) if (colour[row[x]] === T[r][x]) match++; }
    return { refined, squeezed, entries: table.size, match, cells: W * H, tests, work, passes, missing, colour, L };
  }
  function design4(T, W, H, opts = {}) {
    const EDGE = -1, B = 1 << 15; let L = T.map(r => r.slice()); const colour = [0, 1]; let work = 0, passes = 0;
    const K = (l, m, r) => (l + 1) * B * B + m * B + (r + 1);
    // refinement in passes: one scan finds every middle letter whose key meets two children; each is split by child at once
    for (;;) { const t = new Map(), bad = new Set();
      for (let r = 1; r < H; r++) { const up = L[r - 1], row = L[r]; for (let x = 0; x < W; x++) { work++;
        const k = K(x ? up[x - 1] : EDGE, up[x], x < W - 1 ? up[x + 1] : EDGE), e = t.get(k);
        if (e === undefined) t.set(k, row[x]); else if (e !== row[x]) bad.add(up[x]); } }
      if (!bad.size) break; passes++;
      const fresh = new Map();
      for (let rr = 0; rr < H - 1; rr++) for (let xx = 0; xx < W; xx++) { const m = L[rr][xx]; if (!bad.has(m)) continue; work++;
        const k = m * B + L[rr + 1][xx]; let v = fresh.get(k);
        if (v === undefined) { const first = [...fresh.keys()].some(q => Math.floor(q / B) === m); v = first ? colour.length : m; if (first) colour.push(colour[m]); fresh.set(k, v); }
        L[rr][xx] = v; }
    }
    const refined = new Set(L.flat()).size;
    // squeeze with an index: a merge b -> a can only collide where b appears, so only those entries are tested
    const rep = new Map(); const look = v => { while (rep.has(v)) v = rep.get(v); return v; };
    let E, table, byLetter;
    const rebuild = () => { const seen = new Map(); E = []; table = new Map(); byLetter = new Map();
      for (let r = 1; r < H; r++) for (let x = 0; x < W; x++) { const q = [x ? look(L[r - 1][x - 1]) : EDGE, look(L[r - 1][x]), x < W - 1 ? look(L[r - 1][x + 1]) : EDGE, look(L[r][x])];
        const k = K(q[0], q[1], q[2]); if (seen.has(k)) continue; seen.set(k, 1); E.push(q); table.set(k, q[3]); work++;
        for (const v of new Set(q)) { if (v < 0) continue; if (!byLetter.has(v)) byLetter.set(v, []); byLetter.get(v).push(q); } } };
    // the merge updates the table in place: only entries holding b are renamed; an entry that lands on a key already held is dropped
    const merge = (b, a) => { const list = (byLetter.get(b) || []).filter(q => !q.dead), f = v => (v === b ? a : v);
      for (const q of list) table.delete(K(q[0], q[1], q[2]));
      const keep = byLetter.get(a) || []; byLetter.set(a, keep); byLetter.delete(b);
      for (const q of list) { work++; const had = q.includes(a); for (let i = 0; i < 4; i++) q[i] = f(q[i]); const k = K(q[0], q[1], q[2]);
        if (table.has(k)) { q.dead = true; continue; } table.set(k, q[3]); if (!had) keep.push(q); } };
    rebuild(); let tests = 0; const letters = [...new Set(L.flat())].sort((a, b) => a - b);
    for (const b of letters.slice().reverse()) { if (rep.has(b)) continue;
      for (const a of letters) { if (a >= b || rep.has(a) || colour[a] !== colour[b]) continue; tests++;
        const f = v => (v === b ? a : v), mine = new Map(); let ok = true;
        for (const q of byLetter.get(b) || []) { if (q.dead) continue; const [l, m, r, c] = q; work++; const k = K(f(l), f(m), f(r)), ch = f(c);
          const own = mine.get(k); if (own !== undefined) { if (own !== ch) { ok = false; break; } continue; }
          mine.set(k, ch); const old = table.get(k); if (old !== undefined && f(old) !== ch) { ok = false; break; } }
        if (ok || opts.plant) { rep.set(b, a); merge(b, a); break; } } }
    L = L.map(row => row.map(look)); const squeezed = new Set(L.flat()).size;
    let row = L[0].slice(), match = 0, missing = 0;
    for (let x = 0; x < W; x++) if (colour[row[x]] === T[0][x]) match++;
    for (let r = 1; r < H; r++) { const nw = new Array(W); for (let x = 0; x < W; x++) { const v = table.get(K(x ? row[x - 1] : EDGE, row[x], x < W - 1 ? row[x + 1] : EDGE)); if (v === undefined) missing++; nw[x] = v ?? 0; }
      row = nw; for (let x = 0; x < W; x++) if (colour[row[x]] === T[r][x]) match++; }
    return { refined, squeezed, entries: table.size, match, cells: W * H, tests, work, passes, missing, colour, L };
  }
  function play(r, W, H) {            // replay a version 3 or 4 design: rows by its own table, as target colours
    const EDGE = -1, col = r.colour, tab = new Map(), k = (l, m, q) => l + "|" + m + "|" + q;
    for (let y = 1; y < H; y++) for (let x = 0; x < W; x++) tab.set(k(x ? r.L[y - 1][x - 1] : EDGE, r.L[y - 1][x], x < W - 1 ? r.L[y - 1][x + 1] : EDGE), r.L[y][x]);
    let row = r.L[0].slice(); const out = [row.map(c => col[c])];
    for (let y = 1; y < H; y++) { row = row.map((c, x) => tab.get(k(x ? row[x - 1] : EDGE, c, x < W - 1 ? row[x + 1] : EDGE)) ?? 0); out.push(row.map(c => col[c])); }
    return out;
  }
  return { play, design4, design3, design2, floorDiv, mouth, fnv, FlowBox, Flux, unit, shears, unshears, rounded, Membrane, sqrt2Step, digits, eStage, carryRun, floatRun, design, target };
})();
if (typeof module !== "undefined") module.exports = RC;
