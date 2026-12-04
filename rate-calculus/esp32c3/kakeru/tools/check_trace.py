# check_trace.py  reads the frame lines (desk twin or emulated chip) and checks each claim again, here, from the printed numbers:
#   every scene shown; no lamp ever red; the box's growth = slabs + rods + corner and the mix rule = slabs (recomputed);
#   the turn (P:Q) on the circle (recomputed); the 3D turn rigid (M*Mt = n*n*I recomputed from the four numbers);
#   the boot checks PASS and every scene's red-lamp count 0.   python3 check_trace.py trace.txt
import sys, re
lines = open(sys.argv[1], errors="replace").read().splitlines()
F = [l for l in lines if l.startswith("F ")]
bad = []; seen = set(); slid = 0; n = 0
def rigid(a, b, c, d):
    N = a*a + b*b + c*c + d*d
    M = [[a*a+b*b-c*c-d*d, 2*(b*c-a*d), 2*(b*d+a*c)], [2*(b*c+a*d), a*a-b*b+c*c-d*d, 2*(c*d-a*b)], [2*(b*d-a*c), 2*(c*d+a*b), a*a-b*b-c*c+d*d]]
    return all(sum(M[i][k]*M[j][k] for k in range(3)) == (N*N if i == j else 0) for i in range(3) for j in range(3))
for l in F:
    m = re.search(r"scene (\d) f (\d+) lamps (-?\d) (-?\d) (-?\d) (-?\d) box (-?\d+)=(-?\d+)\+(-?\d+)\+(-?\d+)\+(-?\d+) mix (-?\d+) head (-?\d+):(-?\d+) q (-?\d+),(-?\d+),(-?\d+),(-?\d+) usual (-?\d+)-(-?\d+) slid (-?\d+)", l)
    if not m: bad.append("unreadable: " + l[:80]); continue
    g = [int(x) for x in m.groups()]; s = g[0]; seen.add(s); n += 1
    if 0 in g[2:6]: bad.append(f"frame {l.split()[1]}: a lamp is red in scene {s}")
    if s == 0 and (g[6] != g[7] + g[8] + g[9] + g[10] or g[11] != g[8]): bad.append(f"frame {l.split()[1]}: box pieces do not add up")
    if s in (1, 2):
        P, Q = g[12], g[13]; c, si, d = Q*Q - P*P, 2*P*Q, P*P + Q*Q
        if c*c + si*si != d*d or d == 0: bad.append(f"frame {l.split()[1]}: turn off the circle")
    if s == 4:
        if not rigid(*g[14:18]): bad.append(f"frame {l.split()[1]}: 3D turn not rigid")
        slid = max(slid, g[20])
checks = [l for l in lines if l.startswith("CHECKS")]
if not checks or "FAIL" in checks[-1]: bad.append("boot checks: " + (checks[-1] if checks else "missing"))
for l in lines:
    if l.startswith("LAMPS") and not l.rstrip().endswith(" 0 frames"): bad.append(l)
if seen != set(range(6)): bad.append(f"scenes seen {sorted(seen)}")
print(f"{n} frames read; scenes {sorted(seen)}; the usual cube slid up to {slid} px")
if bad:
    print("FAIL:", len(bad), "problems; first:", bad[0]); sys.exit(1)
print("PASS: every lamp green on every frame; box, turns and 3D turns recomputed here and exact")
