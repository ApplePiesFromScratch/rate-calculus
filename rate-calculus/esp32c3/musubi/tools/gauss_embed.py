# gauss_embed.py  From a Gauss code (signed: + over, - under) to a 3D polygon the chip can relax.
#  1. the planar layout: at each crossing the four ends must alternate (over, under, over, under) in one of two turns;
#     the map is planar exactly when its faces number n + 2 (Euler: V - E + F = 2 with V = n, E = 2n). Search the turns.
#  2. a straight-line drawing: points along every edge, a centre in every face joined to its boundary, the largest face
#     pinned on a circle, every other point the average of its neighbours (Tutte), by repeated averaging.
#  3. lift: the over pass at a crossing goes up, the under pass down, easing back to the plane along each edge.
import itertools, json, sys, math
from fractions import Fraction

def parse(code):
    seq = [int(t) for t in code.split()]
    n = max(abs(v) for v in seq); assert len(seq) == 2 * n
    return seq, n

def faces_of(seq, n, turn):
    # darts: edge e goes from position e to position e+1 (mod 2n); dart (e, 0) forward, (e, 1) backward
    L = len(seq); pos = {}
    for i, v in enumerate(seq): pos.setdefault(abs(v), {})['o' if v > 0 else 'u'] = i
    # half-edges at crossing c: oi (edge pos_o - 1, arriving), oo (edge pos_o, leaving), ui, uo
    rot = {}
    for c in range(1, n + 1):
        o, u = pos[c]['o'], pos[c]['u']
        oi, oo, ui, uo = ((o - 1) % L, 1), (o, 0), ((u - 1) % L, 1), (u, 0)   # half-edge = (edge, end): end 1 = the edge's head is here, 0 = tail
        order = [oi, ui, oo, uo] if turn[c - 1] == 0 else [oi, uo, oo, ui]
        for k in range(4): rot[order[k]] = order[(k + 1) % 4]
    # a dart leaving along half-edge h arrives at the other end of its edge; the face goes on by the rotation there
    def other(h): return (h[0], 1 - h[1])
    seen = set(); faces = []
    for h0 in rot:
        if h0 in seen: continue
        f = []; h = h0
        while h not in seen:
            seen.add(h); f.append(h); h = rot[other(h)]
        faces.append(f)
    return faces, pos

def find_turns(seq, n):
    for bits in itertools.product((0, 1), repeat=n - 1):
        turn = (0,) + bits
        faces, pos = faces_of(seq, n, turn)
        if len(faces) == n + 2: return turn, faces, pos
    raise SystemExit("no planar layout: not a realizable Gauss code")

TARGET = 120
def embed(seq, n, K=6, iters=20000):
    turn, faces, pos = find_turns(seq, n)
    L = len(seq)
    cross_at = [abs(v) - 1 for v in seq]                      # position -> crossing index
    # points: crossings 0..n-1; edge e has K inner points; faces get centres
    P = {}; idx = 0
    for c in range(n): P[('c', c)] = idx; idx += 1
    for e in range(L):
        for k in range(K): P[('e', e, k)] = idx; idx += 1
    nbr = {}
    def link(a, b): nbr.setdefault(a, set()).add(b); nbr.setdefault(b, set()).add(a)
    for e in range(L):
        chain = [P[('c', cross_at[e])]] + [P[('e', e, k)] for k in range(K)] + [P[('c', cross_at[(e + 1) % L])]]
        for a, b in zip(chain, chain[1:]): link(a, b)
    # the boundary of each face, in order: a face is a cycle of half-edges (edge, end) leaving their crossing
    def walk(h):  # points along edge h[0] leaving from end h[1]
        e, end = h
        pts = [P[('e', e, k)] for k in range(K)]
        return pts if end == 0 else pts[::-1]
    bnd = []
    for f in faces:
        ring = []
        for h in f:
            e, end = h; c = cross_at[e] if end == 0 else cross_at[(e + 1) % L]
            ring.append(P[('c', c)]); ring += walk(h)
        bnd.append(ring)
    outer = max(range(len(bnd)), key=lambda i: len(bnd[i]))
    for i, ring in enumerate(bnd):
        if i == outer: continue
        cidx = idx; idx += 1
        for p in ring: link(cidx, p)
    # a frame outside the knot: a pinned circle, each frame point joined to its share of the outer face, so every crossing is inside
    ring = bnd[outer]; m = len(ring); FR = m; frame = list(range(idx, idx + FR)); idx += FR
    for k in range(FR): link(frame[k], frame[(k + 1) % FR])
    for k, p in enumerate(ring): link(p, frame[k]); link(p, frame[(k + 1) % FR])
    xy = [[0.0, 0.0] for _ in range(idx)]; fixed = set()
    for k, p in enumerate(frame):
        a = 2 * math.pi * (k + 0.5) / FR; xy[p] = [math.cos(a), math.sin(a)]; fixed.add(p)
    free = [p for p in range(idx) if p not in fixed]
    W = {}
    def w(p, q): return W.get((min(p, q), max(p, q)), 1.0)
    for rnd in range(40):                                    # Tutte with weights; then weights grow with edge length, to even the drawing out
        for it in range(3000):
            big = 0.0
            for p in free:
                nb = nbr[p]; ws = sum(w(p, q) for q in nb); x = sum(w(p, q) * xy[q][0] for q in nb) / ws; y = sum(w(p, q) * xy[q][1] for q in nb) / ws
                big = max(big, abs(x - xy[p][0]) + abs(y - xy[p][1])); xy[p] = [x, y]
            if big < 1e-10: break
        lens = {}
        for p in nbr:
            for q in nbr[p]:
                if p < q: lens[(p, q)] = math.hypot(xy[p][0] - xy[q][0], xy[p][1] - xy[q][1])
        mean = sum(lens.values()) / len(lens)
        for e, l in lens.items(): W[e] = W.get(e, 1.0) * (l / mean) ** 0.5
    # the polygon along the knot: each edge (crossing to crossing, through its drawn points) resampled evenly by length,
    # the crossing points themselves left out, so each pass runs straight across its crossing; z eases from +-1 at a crossing to 0 mid-edge
    paths = []
    for e in range(L):
        chain = [xy[P[('c', cross_at[e])]]] + [xy[P[('e', e, k)]] for k in range(K)] + [xy[P[('c', cross_at[(e + 1) % L])]]]
        seg = [math.dist(chain[i], chain[i + 1]) for i in range(len(chain) - 1)]; paths.append((chain, seg, sum(seg)))
    total = sum(p[2] for p in paths); poly = []
    for e, (chain, seg, ln) in enumerate(paths):
        m = max(3, round(TARGET * ln / total)); s0 = 1 if seq[e] > 0 else -1; s1 = 1 if seq[(e + 1) % L] > 0 else -1
        for k in range(m):
            target = ln * (k + 0.5) / m; i = 0; acc = 0.0
            while acc + seg[i] < target: acc += seg[i]; i += 1
            t = (target - acc) / seg[i] if seg[i] else 0.0; a_ = chain[i]; b_ = chain[i + 1]
            u = (k + 0.5) / m; z = s0 * max(0.0, 1 - 2 * u) + s1 * max(0.0, 2 * u - 1)
            poly.append(([a_[0] + t * (b_[0] - a_[0]), a_[1] + t * (b_[1] - a_[1])], z, 'e'))
    return turn, poly

def resample_poly(poly, M):
    pts = [(p[0][0], p[0][1], p[1]) for p in poly]; L = len(pts)
    seg = [math.hypot(pts[(i + 1) % L][0] - pts[i][0], pts[(i + 1) % L][1] - pts[i][1]) for i in range(L)]
    total = sum(seg); out = []; i = 0; acc = 0.0
    for k in range(M):
        target = total * k / M
        while acc + seg[i] < target: acc += seg[i]; i += 1
        t = (target - acc) / seg[i] if seg[i] else 0.0; a = pts[i]; b = pts[(i + 1) % L]
        out.append(([a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1])], a[2] + t * (b[2] - a[2]), 'e'))
    return out

def knot_det(seq, n):
    # |Alexander at -1| from the Gauss code: arcs run under-crossing to under-crossing; at crossing c, 2*over - in - out
    L = len(seq); unders = [i for i, v in enumerate(seq) if v < 0]
    arc_of = {}
    a = 0; start = unders[0]
    for s in range(L):
        i = (start + s) % L
        if seq[i] < 0 and s > 0: a += 1
        arc_of[i] = a % n
    M = [[0] * n for _ in range(n)]
    for c in range(1, n + 1):
        o = seq.index(c); u = seq.index(-c)
        M[c - 1][arc_of[o]] += 2; M[c - 1][arc_of[(u - 1) % L]] -= 1; M[c - 1][arc_of[u]] -= 1
    A = [row[1:] for row in M[1:]]
    # exact determinant (fractions)
    A = [[Fraction(x) for x in r] for r in A]; d = Fraction(1); m = len(A)
    for i in range(m):
        piv = next((r for r in range(i, m) if A[r][i] != 0), None)
        if piv is None: return 0
        if piv != i: A[i], A[piv] = A[piv], A[i]; d = -d
        d *= A[i][i]
        for r in range(i + 1, m):
            f = A[r][i] / A[i][i]
            for k in range(i, m): A[r][k] -= f * A[i][k]
    return abs(int(d))

KNOTS = {
    "TREFOIL": "1 -2 3 -1 2 -3",
    "FAKE TREFOIL": "-1 -2 3 1 2 -3",
    "FIGURE EIGHT": "1 -2 3 -4 2 -1 4 -3",
    "GOERITZ": "1 -2 3 -4 -5 6 -7 8 -9 -10 11 -1 2 -3 4 -11 10 7 -8 9 -6 5",
    "THISTLETHWAITE": "1 2 -3 4 5 -6 -7 8 -9 10 -11 -5 12 -1 6 13 -10 -14 -4 15 -2 9 -8 7 -13 11 14 3 -15 -12",
}
if __name__ == "__main__":
    out = {}
    for name, code in KNOTS.items():
        seq, n = parse(code)
        turn, poly = embed(seq, n, K=max(5, 160 // (2 * n) - 1))
        print(f"{name}: {n} crossings, turns {''.join(map(str, turn))}, {len(poly)} points, determinant {knot_det(seq, n)}")
        out[name] = {"code": code, "n": n, "det": knot_det(seq, n), "poly": [[p[0][0], p[0][1], p[1]] for p in poly]}
    json.dump(out, open(sys.argv[1] if len(sys.argv) > 1 else "/tmp/knots.json", "w"))
