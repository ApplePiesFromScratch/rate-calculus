# koto_arith.py  a second implementation of KOTO's numbers and readings, in Python's Fraction, written from the manual,
# not from y_num.h. It makes random expressions, types them into the desk, and compares every answer.
#   FAIL: the desk prints a number different from the exact one, or prints a number where an intermediate cannot be
#         held in 64-bit tops (that would be a silent wrap), or refuses with the wrong name.
#   allowed, counted: the desk refuses "wide" where the exact value fits (a refusal is never a wrong answer: CONDITIONAL).
#   python3 koto_arith.py [count] [seed]
import random, subprocess, sys, os
from fractions import Fraction as F
LIM = 2**63 - 1
class Wide(Exception): pass
class NoQuot(Exception): pass
def hold(x):                                   # every value KOTO keeps is a reduced fraction with 64-bit top and bottom
    if abs(x.numerator) > LIM or x.denominator > LIM: raise Wide()
    return x
def op(o, a, b):
    if o == '+': return hold(a + b)
    if o == '-': return hold(a - b)
    if o == '*': return hold(a * b)
    if o == '/':
        if b == 0: raise NoQuot()
        return hold(a / b)
    if o == '%':                               # a - b*floor(a/b), as the manual's floor
        if b == 0: raise NoQuot()
        q = hold(a / b); f = hold(F(q.numerator // q.denominator)); t = hold(b * f); return hold(a - t)
def rop(o, a, b):                              # readings (v; r): + adds both, * is the mix, / is derived division
    (v1, r1), (v2, r2) = a, b
    if o == '+': return (hold(v1 + v2), hold(r1 + r2))
    if o == '-': return (hold(v1 - v2), hold(r1 - r2))
    if o == '*': v = hold(v1 * v2); x = hold(r1 * v2); y = hold(v1 * r2); return (v, hold(x + y))
    if o == '/':
        if v2 == 0: raise NoQuot()
        q = hold(v1 / v2); x = hold(r1 * v2); y = hold(r2 * v1); t = hold(x - y); b2 = hold(v2 * v2); return (q, hold(t / b2))
def show(x): return str(x.numerator) if x.denominator == 1 else "%d/%d" % (x.numerator, x.denominator)
def leaf(rng):
    k = rng.random()
    if k < 0.45: n = rng.randint(-20, 20); return str(n), F(n)
    if k < 0.75: a, b = rng.randint(-30, 30), rng.randint(1, 30); return "(%d/%d)" % (a, b), F(a, b)
    if k < 0.85: d = rng.choice(["0.25", "1.5", "0.125", "2.75", "0.1"]); return d, F(d)
    n = rng.choice([2**31 + 11, 2**40 - 3, 3**30, 2**62 - 57, 10**18 + 9]) * rng.choice([1, -1]); return "(%d)" % n, F(n)
def expr(rng, depth):
    if depth == 0 or rng.random() < 0.3: return leaf(rng)
    o = rng.choice("+-*/%" if rng.random() < 0.8 else "+-*/")
    sa, va = expr(rng, depth - 1); sb, vb = expr(rng, depth - 1)
    def val():
        a = va() if callable(va) else va; b = vb() if callable(vb) else vb; return op(o, a, b)
    return "(%s %s %s)" % (sa, o, sb), val
def rleaf(rng):
    a = F(rng.randint(-12, 12), rng.randint(1, 6)); b = F(rng.randint(-12, 12), rng.randint(1, 6))
    return "(%s; %s)" % (show(a), show(b)), (a, b)
def main():
    count = int(sys.argv[1]) if len(sys.argv) > 1 else 600; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 11
    rng = random.Random(seed); cases = []
    for _ in range(count):
        s, v = expr(rng, rng.randint(1, 4)); s = s[1:-1] if s.startswith("(") and s.endswith(")") and rng.random() < 0.5 and s.count("(") == 1 else s
        try: want = show(v() if callable(v) else v)
        except Wide: want = "wide"
        except NoQuot: want = "no quotient"
        cases.append((s, want, False))
    for _ in range(count // 3):
        o = rng.choice("+-*/"); sa, a = rleaf(rng); sb, b = rleaf(rng)
        if rng.random() < 0.1: k = rng.randint(1, 5); sb, b = "(0; %d)" % k, (F(0), F(k))   # a still value: division must refuse
        try: w = rop(o, a, b); want = "(%s; %s)" % (show(w[0]), show(w[1]))
        except Wide: want = "wide"
        except NoQuot: want = "no quotient"
        cases.append(("%s %s %s" % (sa, o, sb), want, True))
    # the shell starts a line with an expression when it begins with a number, a minus, a bracket or a known name
    lines = ["let z = 0"] + ["z = %s" % s + "\necho $z" for s, _, _ in cases]
    out = subprocess.run([os.environ.get("DESK", "./yado_desk"), "--plain"], input="\n".join(lines) + "\n", capture_output=True, text=True).stdout
    got = []
    for chunk in out.split("$ echo $z\n")[1:]: got.append(chunk.split("\n")[0].strip())
    bad = 0; conservative = 0; refused = 0
    for (s, want, rd), g in zip(cases, got):
        if g == want: refused += want in ("wide", "no quotient"); continue
        if g == "wide" and want not in ("wide", "no quotient"): conservative += 1; continue
        bad += 1
        if bad <= 8: print("   FAIL  %s   desk: %s   exact: %s" % (s, g, want))
    n = len(cases); missing = n - len(got)
    print("   %d expressions (%d readings): %d equal (%d of them refusals, named alike), %d refused wide where the exact value fits, %d wrong, %d unanswered"
          % (n, count // 3, n - bad - conservative - missing, refused, conservative, bad, missing))
    ok = bad == 0 and missing == 0
    print("  %s  KOTO's numbers and readings agree with a separate exact implementation" % ("pass" if ok else "FAIL"))
    return 0 if ok else 1
if __name__ == "__main__": sys.exit(main())
