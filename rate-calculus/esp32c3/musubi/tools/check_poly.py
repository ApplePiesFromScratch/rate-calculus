# check_poly.py  the integer polygon's own picture: crossings (exact), repeated points, and the determinant read from the polygon itself
import re, sys
from fractions import Fraction
def polys(h):
    for m in re.finditer(r"K_(\w+)\[(\d+)\] = \{([^}]*)\}", h):
        v = list(map(int, m.group(3).split(","))); yield m.group(1), [tuple(v[i:i+3]) for i in range(0, len(v), 3)]
def orient(a, b, c): return (b[0]-a[0])*(c[1]-a[1]) - (b[1]-a[1])*(c[0]-a[0])
def read(P):
    n = len(P); cr = []; bad = 0
    for i in range(n):
        for j in range(i + 2, n):
            if (j + 1) % n == i: continue
            a, b, c, d = P[i], P[(i+1)%n], P[j], P[(j+1)%n]
            o1, o2, o3, o4 = orient(a, b, c), orient(a, b, d), orient(c, d, a), orient(c, d, b)
            if (o1 > 0 and o2 > 0) or (o1 < 0 and o2 < 0) or (o3 > 0 and o4 > 0) or (o3 < 0 and o4 < 0): continue
            if o1 == 0 and o2 == 0:                                  # on one line: they meet only if their spans overlap
                ax = 0 if a[0] != b[0] else 1
                lo1, hi1 = sorted((a[ax], b[ax])); lo2, hi2 = sorted((c[ax], d[ax]))
                if hi1 < lo2 or hi2 < lo1: continue
                bad += 1; continue
            if 0 in (o1, o2, o3, o4): bad += 1; continue
            t = Fraction(o3, o3 - o4); s = Fraction(o1, o1 - o2)
            zi = a[2] + (b[2]-a[2]) * t; zj = c[2] + (d[2]-c[2]) * s
            if zi == zj: bad += 1; continue
            cr.append(((i, t), (j, s)) if zi > zj else ((j, s), (i, t)))
    # arcs and determinant
    m = len(cr)
    if m == 0: return 0, bad, 1
    under = sorted(range(m), key=lambda c: cr[c][1]); pos = {c: k for k, c in enumerate(under)}
    def arc(pl): 
        for k, c in enumerate(under):
            if pl <= cr[c][1]: return k
        return 0
    M = [[0]*m for _ in range(m)]
    for c in range(m): k = pos[c]; M[c][arc(cr[c][0])] += 2; M[c][k] -= 1; M[c][(k+1) % m] -= 1
    A = [[Fraction(x) for x in r[:-1]] for r in M[:-1]]; d = Fraction(1); q = len(A)
    for i in range(q):
        piv = next((r for r in range(i, q) if A[r][i] != 0), None)
        if piv is None: return m, bad, 0
        if piv != i: A[i], A[piv] = A[piv], A[i]; d = -d
        d *= A[i][i]
        for r in range(i + 1, q):
            f = A[r][i] / A[i][i]
            for k in range(i, q): A[r][k] -= f * A[i][k]
    return m, bad, abs(int(d))
h = open(sys.argv[1]).read()
for name, P in polys(h):
    m, bad, det = read(P)
    import math
    L = [math.dist(P[i], P[(i+1) % len(P)]) for i in range(len(P))]
    print(f"{name}: edges {min(L):.0f}..{max(L):.0f}, {len(P)} points, repeated {len(P) - len(set(P))}, crossings {m}, touching {bad}, determinant {det}")
