# expected.py  The CHECKS line MISERU's chip should print, computed here from the repo's own Python library and JavaScript bench.
import json, os, subprocess, sys
from math import isqrt
R = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
sys.path.insert(0, R)
from ratecalc import Box, Flux
def fnv(vals):
    h = 2166136261
    for ch in ",".join(str(v) for v in vals).encode(): h = ((h ^ ch) * 16777619) & 0xFFFFFFFF
    return h
b = Box(W=64, H=40); b.heater = (32, 3000)
for _ in range(300): b.latch()
f = Flux(400, THETA=60, KAPPA=4)
f.add("simple", C=2, cells={0, 1}, take=2, vent_num=1, vent_den=2); f.add("venting", C=2, cells={1, 2}, take=3, vent_num=1, vent_den=4)
f.add("heavy", C=2, cells={2, 3}, take=3, vent_num=0, vent_den=1); f.add("lonely", C=1, cells={9}, take=2, vent_num=1, vent_den=8)
for k in range(2000):
    if k == 1000: f.drain(f.field - 4)
    f.latch()
js = "const RC=require(process.argv[1]);const T=RC.target('RINGS',80,40);const r=RC.design4(T,80,40),p=RC.design4(T,80,40,{plant:true});console.log(JSON.stringify([r.refined,r.squeezed,r.entries,r.match,p.match]))"
d = json.loads(subprocess.check_output(["node", "-e", js, os.path.join(R, "limit", "engines.js")]).decode())
digits = str(isqrt(2 * 10 ** 82))[1:41]
rows = " ".join(",".join(str(v) for v in (q.served, q.refused, q.reconfigs, q.L)) for q in f.p)
print(f"flow64 {fnv(b.s + b.mx + b.my + b.w)} flux {rows} field {f.field} design {d[0]} {d[1]} {d[2]} {d[3]} plant {d[4]} sqrt2step6 1 1.{digits}")
