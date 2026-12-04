# check_trace.py  what the desk (or chip) trace must show, scene by scene. Exit 1 on any failure.
import sys, subprocess, os
D = os.path.dirname(os.path.abspath(__file__))
lines = [l.split() for l in open(sys.argv[1], errors="replace") if l.startswith("F ")]
checks = next(l for l in open(sys.argv[1], errors="replace") if l.startswith("CHECKS")).split()[1:]
exp = dict(t.rsplit(":", 1) for t in subprocess.check_output([sys.executable, os.path.join(D, "expected.py")]).decode().replace("FAKE TREFOIL", "FAKE_TREFOIL").replace("FIGURE EIGHT", "FIGURE_EIGHT").split())
got = {}
for t in " ".join(checks).replace("FAKE TREFOIL", "FAKE_TREFOIL").replace("FIGURE EIGHT", "FIGURE_EIGHT").split():
    name, v = t.split(":"); got[name] = v.split("/")[1]
ok = True
def say(cond, msg):
    global ok; print(("PASS " if cond else "FAIL ") + msg); ok = ok and cond
say(all(got[k] == exp[k] for k in exp), f"boot determinants from the polygons == from the Gauss codes {exp}")
F = lambda l, key: int(l[l.index(key) + 1])
sc = {s: [l for l in lines if F(l, "scene") == s] for s in range(5)}
first = lambda s: [l for l in sc[s] if F(l, "it") <= max(F(m, "it") for m in sc[s])][:max(1, len(sc[s]))]
r0 = [l for l in sc[0] if F(l, "ok") == 1]; r1 = [l for l in sc[1] if F(l, "ok") == 1]
say(r0 and all(F(l, "det") == 3 and F(l, "col") == 9 for l in r0), f"trefoil: determinant 3 and 9 colourings on all {len(r0)} read frames")
say(r1 and all(F(l, "det") == 5 and F(l, "col") == 25 for l in r1), f"figure eight: determinant 5 and 25 colourings on all {len(r1)} read frames")
r2 = [l for l in sc[2] if F(l, "ok") == 1]; z2 = [l for l in sc[2] if F(l, "best") == 0]
say(r2 and all(F(l, "det") == 1 for l in r2) and len(z2) > 0, f"fake trefoil: determinant 1 throughout; seen with 0 crossings from frame {z2[0][1] if z2 else '-'}")
r3 = [l for l in sc[3] if F(l, "ok") == 1]
say(r3 and all(F(l, "det") == 1 for l in r3), f"Goeritz: determinant 1 on all {len(r3)} read frames; fewest crossings in a view {min((F(l, 'best') for l in sc[3] if F(l, 'best') >= 0), default='-')}")
r4 = [l for l in sc[4] if F(l, "ok") == 1]; ch = [l for l in r4 if F(l, "det") != 3]
say(ch and all(F(l, "passed") > 0 for l in ch) and all(F(l, "det") == 3 for l in r4 if F(l, "passed") == 0), f"4D: the determinant leaves 3 only after a pass (first at frame {ch[0][1] if ch else '-'})")
sys.exit(0 if ok else 1)
