# Chapter 2. Errors inside the moves

---

## E06. Multiplying the rate slots

**The error:** "(v1, r1) × (v2, r2) = (v1·v2, r1·r2)."

**See it happen.**

```check
wrong_mix = lambda a, b: R(a.value * b.value, a.rate * b.rate)
wrong_mix(isolate(3), isolate(3)) == R(9, 1)
```

At x = 3 the area x·x grows by two strips of 3 each, so its rate is 6. Multiplying the rates gives 1.

**Why it happens:** it looks symmetric and tidy.

**The fix:** the mix rule adds both strips: r1·v2 + v1·r2.

```check
isolate(3) * isolate(3) == R(9, 6)
```

**Spot it:** a rate after multiplying that does not change when you change a value.

> **Rigor.** Tier: STIPULATED (the mix rule is the one chosen rule). Planted fault: `RC_PLANT=mix-rate-product` is caught by dozens of checks. Guide 04.

---

## E07. Giving a plain number rate 1

**The error:** writing the plain number 2 as `isolate(2)`.

**See it happen.**

```check
t = isolate(2)
t * isolate(2) == R(4, 4)
t * const(2) == R(4, 2)
```

"Twice t" should grow at twice t's rate, 2. With the plain number given rate 1, it grows at 4.

**The fix:** a plain number is (c, 0): `const(c)`, or just the number.

**Spot it:** a constant written with `isolate`.

> **Rigor.** Tier: FORCED (a constant does not change). Guide 05.

---

## E08. Dropping a strip in a long chain

**The error:** carrying only one strip after the first multiplication, often when working by hand.

**See it happen.** x·x·x at x = 2, with the second strip dropped at step 2:

```check
xx = isolate(2) * isolate(2)
R(xx.value * 2, xx.rate * 2) == R(8, 8)
isolate(2) * isolate(2) * isolate(2) == R(8, 12)
```

The true rate is 12 (3·2·2). Dropping v1·r2 at step 2 gives 8.

**The fix:** a step table, one row per move, both strips written on every mix row (guide 06).

**Spot it:** check the rate against a second route. For powers, n·xⁿ⁻¹ is a second route, and here it says 12.

> **Rigor.** Tier: FORCED. Guide 06.

---

## E09. Using a remembered formula instead of running the moves

**The error:** "the rate of 1/x is −1/x", with the square forgotten.

**See it happen.**

```check
remembered = F(-1, 3)
(const(1) / isolate(3)).rate == F(-1, 9)
remembered != F(-1, 9)
```

**Why it matters:** a remembered formula is a second claim nobody checked here. Running the moves produces the rate as a by-product of computing the value.

**The fix:** run the moves. If you also remember a formula, use it as a second witness, not as the answer.

> **Rigor.** Tier: FORCED (derived division). Guide 09.

---

## E10. Reading `rate` off the values

**The error:** "rate(A, B) = A's value / B's value."

**See it happen.**

```check
A = isolate(10, 4)
B = isolate(5, 2)
A.value / B.value == 2
C = isolate(1000, 4)
C.value / B.value == 200
rate(C, B) == 2
```

With A the two happen to agree. Move A's value and the value ratio jumps to 200, while the rate comparison, 2, does not move.

**The fix:** `rate` uses rate slots only.

**Spot it:** test a second value. A rate comparison does not care where things started.

> **Rigor.** Tier: FORCED (the second move's definition). Guide 03.

---

## E11. Getting the quotient's rate backwards

**The error:** s = (r2·v1 − r1·v2)/v2² (the strips subtracted the wrong way round).

**See it happen.**

```check
wrong_div = lambda a, b: R(a.value / b.value, (b.rate * a.value - a.rate * b.value) / (b.value * b.value))
q_wrong = wrong_div(const(1), isolate(3))
q_wrong == R(F(1, 3), F(1, 9))
isolate(3) * q_wrong != R(1, 0)
```

The check that catches it is the multiply-back: the divisor times the wrong quotient does not rebuild the dividend.

**The fix:** s = (r1·v2 − r2·v1)/v2², and always multiply back.

```check
q = const(1) / isolate(3)
isolate(3) * q == R(1, 0)
```

> **Rigor.** Tier: FORCED (division is solved from mix). Planted fault: `RC_PLANT=div-sign`. Guide 09.

---

## E12. Turning a refusal into a number

**The error:** returning infinity, a huge number, 0 or NaN where the machine has no answer, to keep code running.

**See it happen.**

```check
float("inf") * 0 != float("inf") * 0
rate(isolate(8, 2), isolate(15, 0)) == THETA
const(1) / isolate(0) == NO_QUOTIENT
```

The first line is Python's float alphabet: infinity × 0 gives NaN, which is not even equal to itself. A refusal disguised as a number spreads through every later step.

**The fix:** return the named refusal, and test for it before using the answer.

**Spot it:** `try: ... except ZeroDivisionError: return 0`.

> **Rigor.** Tier: STIPULATED (refusals are named; house rule 3). Planted fault: `RC_PLANT=theta-zero`. Guides 03, 09.
