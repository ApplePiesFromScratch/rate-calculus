# sizes.py  the largest product SUGATA's gap makes, in bits, for legs up to 460 units and heading pairs up to 2^15 (Python's own whole numbers)
import random
R = (255, 0, 160, 273, 212, 257); random.seed(3); mx = 0
for _ in range(40000):
    rho = [random.randint(40, 460)**2 for _ in range(3)]; p = random.randint(-32768, 32768); q = random.choice([-32768, 32768, random.randint(-32768, 32768)])
    dp, dq = random.choice([(1, 0), (0, -1), (-1, 0)])
    ax2, ax3, ay3, bx2, bx3, by3 = R; c = q*q - p*p; s = 2*p*q; d = p*p + q*q
    u2x = c*bx2 - d*ax2; u2y = s*bx2; u3x = c*bx3 - s*by3 - d*ax3; u3y = s*bx3 + c*by3 - d*ay3
    K2 = d*d*(rho[1]-rho[0]) - u2x*u2x - u2y*u2y; K3 = d*d*(rho[2]-rho[0]) - u3x*u3x - u3y*u3y
    nx = u3y*K2 - u2y*K3; ny = u2x*K3 - u3x*K2; den = 2*d*(u2x*u3y - u2y*u3x)
    for v in [nx*nx, ny*ny, nx*nx + ny*ny, rho[0]*den*den, den*den, u3y*K2, u2x*K3]: mx = max(mx, abs(v).bit_length())
print("largest value product: %d bits (room 255)" % mx)
