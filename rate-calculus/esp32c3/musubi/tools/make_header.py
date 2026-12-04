# make_header.py  knots.json -> musubi/knots.h (whole numbers: x, y in 1/32 px about the centre, z the lift)
import json, sys
K = json.load(open(sys.argv[1])); LIFT = float(sys.argv[3]) if len(sys.argv) > 3 else 40
out = ["// knots.h  grown by tools/gauss_embed.py and tools/make_header.py from the Gauss codes: x, y in 1/32 px about the centre, z the lift (+ over, - under)"]; names = []
for name, k in K.items():
    P = k["poly"]; xs = [p[0] for p in P]; ys = [p[1] for p in P]; cx = (max(xs)+min(xs))/2; cy = (max(ys)+min(ys))/2
    sc = 210 * 32 / max(max(xs)-min(xs), max(ys)-min(ys)); tag = name.replace(" ", "_"); pts = []
    for i, p in enumerate(P): pts += [round((p[0]-cx)*sc), round(-(p[1]-cy)*sc), round(p[2] * LIFT * 32)]
    out.append(f"static const int16_t K_{tag}[{len(pts)}] = {{" + ",".join(map(str, pts)) + "};")
    names.append((tag, name, len(P), k["n"], k["det"], k["code"]))
out.append("typedef struct { const char *name; const int16_t *pts; int n; int crossings; int det; const char *code; } KnotSrc;")
out.append("static const KnotSrc KNOTS[] = {" + ",".join(f'{{"{nm}", K_{t}, {n}, {c}, {d}, "{code}"}}' for t, nm, n, c, d, code in names) + "};")
open(sys.argv[2], "w").write("\n".join(out) + "\n")
