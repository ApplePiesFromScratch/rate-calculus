# check_kernel.py  the chip's gap signs (probe s, built from sugata_core.h) against Python's whole numbers at 5,000 random settings
import random, subprocess, sys
probe = sys.argv[1]; R = (255, 0, 160, 273, 212, 257)
def F(rho, p, q):
    ax2, ax3, ay3, bx2, bx3, by3 = R; c = q*q - p*p; s = 2*p*q; d = p*p + q*q
    u2x = c*bx2 - d*ax2; u2y = s*bx2; u3x = c*bx3 - s*by3 - d*ax3; u3y = s*bx3 + c*by3 - d*ay3
    K2 = d*d*(rho[1]-rho[0]) - u2x*u2x - u2y*u2y; K3 = d*d*(rho[2]-rho[0]) - u3x*u3x - u3y*u3y
    nx = u3y*K2 - u2y*K3; ny = u2x*K3 - u3x*K2; den = 2*d*(u2x*u3y - u2y*u3x); f = nx*nx + ny*ny - rho[0]*den*den
    return (f > 0) - (f < 0)
random.seed(5); lines = []; ref = []
for _ in range(5000):
    rho = [random.randint(40, 460)**2 for _ in range(3)]; p = random.randint(-32768, 32768); q = random.randint(-32768, 32768)
    if p == 0 and q == 0: q = 1
    ref.append(F(rho, p, q)); lines.append("%d %d %d %d %d" % (rho[0], rho[1], rho[2], p, q))
out = subprocess.run([probe, 's'] + [str(x) for x in R], input="\n".join(lines), capture_output=True, text=True).stdout.split()
ok = sum(int(a) == b for a, b in zip(out, ref)); print("gap signs: chip code == Python on %d of %d settings" % (ok, len(ref))); sys.exit(0 if ok == len(ref) else 1)
