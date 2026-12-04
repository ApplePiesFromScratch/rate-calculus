# expected.py  pose counts for SUGATA's boot checks, done apart from the chip: Python's own whole numbers, a plain walk of the gap's
# sign (no rate slot) at 4,096 and at 8,192 headings round the turn. A setting is used as a check only where the two agree.
import sys
R = (255, 0, 160, 273, 212, 257); L1 = 240
def gap(rho, p, q):
    ax2, ax3, ay3, bx2, bx3, by3 = R; c = q*q - p*p; s = 2*p*q; d = p*p + q*q
    u2x = c*bx2 - d*ax2; u2y = s*bx2; u3x = c*bx3 - s*by3 - d*ax3; u3y = s*bx3 + c*by3 - d*ay3
    K2 = d*d*(rho[1]-rho[0]) - u2x*u2x - u2y*u2y; K3 = d*d*(rho[2]-rho[0]) - u3x*u3x - u3y*u3y
    nx = u3y*K2 - u2y*K3; ny = u2x*K3 - u3x*K2; den = 2*d*(u2x*u3y - u2y*u3x); f = nx*nx + ny*ny - rho[0]*den*den
    return (f > 0) - (f < 0)
def count(L2, L3, S):
    rho = (L1*L1, L2*L2, L3*L3); hs = [(k, S) for k in range(S)] + [(S, S - k) for k in range(2*S)] + [(S - k, -S) for k in range(S)]
    sg = [gap(rho, p, q) for p, q in hs]; sg = [x for x in sg if x]; sg.append(sg[0])
    return sum(1 for a, b in zip(sg, sg[1:]) if a != b)
cells = [(221, 155), (455, 415), (245, 367), (96, 460), (300, 300), (100, 100), (420, 120), (286, 300)]
for L2, L3 in cells:
    a, b = count(L2, L3, 1024), count(L2, L3, 2048)
    print(L2, L3, a, b, "" if a == b else "DISAGREE")
