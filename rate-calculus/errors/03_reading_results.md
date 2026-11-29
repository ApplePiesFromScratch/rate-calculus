# Chapter 3. Errors when reading a result

---

## E13. Reporting a raw rate slot

**The error:** "x·x has rate 20 at 5", from a run seeded with rate 2.

**See it happen.**

```check
(isolate(5, 2) * isolate(5, 2)).rate == 20
(isolate(5, 1) * isolate(5, 1)).rate == 10
rate(isolate(5, 2) * isolate(5, 2), isolate(5, 2)) == 10
```

The raw slot changed with the seed; the comparison did not.

**The fix:** report `rate(A, B)` between two Readings that share a seed.

> **Rigor.** Tier: FORCED (the seed cancels in a ratio). Guide 07.

---

## E14. Believing a reading taken at one cut

**The error:** "the rope grows at 8/5 of A's rate," without saying which end was subtracted from which.

**See it happen.**

```check
A = isolate(0, 5)
B = isolate(10, -3)
rate(A - B, A) == F(8, 5)
rate(B - A, A) == F(-8, 5)
rate(B, A) == F(-3, 5)
```

Renaming the rope flips the first reading. `rate(B, A)` does not move.

**The fix:** take each reading at two cuts (naming, direction, seed, units, grain) and report which ones moved.

**Spot it:** a number you could only get one way.

> **Rigor.** Tier: EMPIRICAL on the cuts listed (Part V, Unit V3). Guide 07.

---

## E15. Calling two makings "the same" because one reading matched

**The error:** x·x at seed 1 and 3·x at seed 2 both give (9, 6) at x = 3, so "they are the same rule."

**See it happen.**

```check
isolate(3) * isolate(3) == 3 * isolate(3, 2)
isolate(4) * isolate(4) != 3 * isolate(4, 2)
```

One point agreed; the next point splits them.

**The fix:** grow the alphabet before calling two things one: more points, more seeds, another slot. Equality says "agrees on what was weighed"; say what was weighed.

> **Rigor.** Tier: FORCED-on-cut for the points tried; nothing beyond them. Guide 07.

---

## E16. Carrying a `when` forward as a constant

**The error:** reading "the loan is paid off in 20 months" once, and planning on it.

**See it happen.** 5000 owed at 1% a month, paying 300 a month. Read `when` at month 0, then at month 1:

```check
g0 = R(5000, 5000 * F(1, 100) - 300)
when(g0) == 20
owed1 = 5000 + 50 - 300
g1 = R(owed1, owed1 * F(1, 100) - 300)
when(g1) < 19
```

The first reading said 20. One month later the remaining `when` is under 19, because interest shrank as the debt shrank. Stepped month by month, it is paid off in month 19 (`examples/05_money`).

**The fix:** a ratio is first order. Read it again every step.

> **Rigor.** Tier: FORCED for each reading; the carried constant was the error (house rule 10). Guide 11.

---

## E17. Solving for t to find a meeting

**The error:** "10 + t·(−8) = 0, so t = 5/4." The number is right; the method brings back the free variable.

**See it happen.** The arithmetic agrees:

```check
when(gap(isolate(10, -3), isolate(0, 5))) == F(5, 4)
```

The trouble comes later. With `t` in the formula, the next step is to plug in t = 10 "to see where they are". That reads a straight-line formula far past where its rates were read: first order, used as if constant.

**The fix:** read `when` off the gap, and read again when the rates change.

> **Rigor.** Tier: STIPULATED (house rule 1). Guide 11.
