# Desk fingerprints: the Python library's own runs, hashed, for the page to match exactly.
import sys, json
import os; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from ratecalc import *
from fractions import Fraction

def fnv(vals):
    h = 2166136261
    for ch in ",".join(str(v) for v in vals).encode():
        h = ((h ^ ch) * 16777619) & 0xFFFFFFFF
    return h

out = {}
# 1 flow: 32 x 20, puff at (16, 17), 300 latches
b = Box(); b.puff(16, 17, 4000)
for _ in range(300): b.latch()
out["flow"] = {"hash": fnv(b.s + b.mx + b.my + b.w), "warm_row": str(b.warm_row()), "fed": b.fed, "vented": b.vented}
# 2 flux: the four-pattern run, drained at 1000
f = Flux(400, THETA=60, KAPPA=4)
f.add("simple", C=2, cells={0, 1}, take=2, vent_num=1, vent_den=2)
f.add("venting", C=2, cells={1, 2}, take=3, vent_num=1, vent_den=4)
f.add("heavy", C=2, cells={2, 3}, take=3, vent_num=0, vent_den=1)
f.add("lonely", C=1, cells={9}, take=2, vent_num=1, vent_den=8)
for k in range(2000):
    if k == 1000: f.drain(f.field - 4)
    f.latch()
out["flux"] = {"rows": [[q.name, q.served, q.refused, q.reconfigs, q.L] for q in f.p], "field": f.field}
# 3 turning: collisions on 61 x 61, and one turned image hash
pts = [(x, y) for x in range(-30, 31) for y in range(-30, 31)]
out["turn"] = {"rounded_1_4": len(pts) - len({turn_point_rounded(x, y, 1, 4) for x, y in pts}),
               "shears_1_4": len(pts) - len({turn_point_shears(x, y, 1, 4) for x, y in pts}),
               "hash_1_4": fnv([v for p in pts for v in turn_point_shears(*p, 1, 4)])}
# 4 membrane: 32 x 32 ring, run-back step, push = mouth(laplacian, 8)
G = 32
def lap_push(now):
    return [mouth(now[((y - 1) % G) * G + x] + now[((y + 1) % G) * G + x] + now[y * G + (x - 1) % G] + now[y * G + (x + 1) % G] - 4 * now[y * G + x], 8) for y in range(G) for x in range(G)]
before = [0] * (G * G)
now = [0] * (G * G)
now[10 * G + 12] = 4000; now[20 * G + 21] = -2500
b0, n0 = list(before), list(now)
for _ in range(1000):
    p = lap_push(now); before, now = now, [2 * n - bb + q for n, bb, q in zip(now, before, p)]
h_out = fnv(now)
for _ in range(1000):
    p = lap_push(before); before, now = [2 * bb - n + q for bb, n, q in zip(before, now, p)], before
out["membrane"] = {"hash_after_1000": h_out, "home": sum(1 for a, c in zip(before, b0) if a == c) + sum(1 for a, c in zip(now, n0) if a == c)}
# 5 precision: sqrt 2 averaging step 6 and e stage 20
x = sqrt2_averaging(6)[-1]
out["sqrt2"] = {"p": str(x.numerator), "q": str(x.denominator)}
out["e20"] = {"value": str(E_poly(20, 1)[0]), "bound": str(E_tail_bound(20))}
# 6 carry 7/3, 1e5 ticks
c = Carry(7, 3)
for _ in range(100000): c.tick()
out["carry"] = {"count": c.count, "acc": c.acc}
json.dump(out, open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "desk.json"), "w"), indent=1)
print(json.dumps(out)[:900])
