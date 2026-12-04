# expected.py  The digits KAGIRI must print, from Python's own whole numbers (isqrt for root 2; the series with an integer tail for e).
import sys
sys.set_int_max_str_digits(0)
from math import isqrt
N2, NE, G = 400005, 50000, 12
def fnv(s):
    h = 2166136261
    for ch in s.encode(): h = ((h ^ ch) * 16777619) & 0xFFFFFFFF
    return h
r = str(isqrt(2 * 10 ** (2 * N2)))[1:]                       # digits after "1."
# e: sum 10^(NE+G+20)/k! in whole numbers; the tail past k terms is below one unit at this scale long before k stops
S = NE + G + 20; one = 10 ** S; t = one; e = 0; k = 0
while t: e += t; k += 1; t //= k
es = str(e)[1:]                                              # digits after "2."
print(f"BOOKS root2 {N2} hash {fnv(r):08x} at1000 {r[1000:1040]} at100000 {r[100000:100040]} at300000 {r[300000:300040]} tail {r[N2-40:N2]} norm 1 conv 1 agree 1 | "
      f"e {NE} hash {fnv(es[:NE]):08x} tail {es[NE-40:NE]} guard {es[NE:NE+G]} ok 1 | race")
