# Chapter 4. Errors with numbers that are not fractions

---

## E18. "The number approaches its limit"

**The error:** treating √2 as a finished thing out there, approached by a process.

**See it happen.** Ask "how close is 577/408?" without a rule, and the honest answer is "close-ish". With the rule, the answer is a named fraction:

```check
x3 = sqrt2_averaging(3)[-1]
x3 == F(577, 408)
x3 * x3 - 2 == F(1, 166464)
```

**The fix:** name a precision; the rule hands back a fraction and a proven bound. Nothing is approached.

> **Rigor.** Tier: FORCED (the gap is computed exactly). Guide 12.

---

## E19. Treating floats as fractions

**The error:** writing 0.1 and expecting one tenth.

**See it happen.**

```check
0.1 + 0.2 != 0.3
F(1, 10) + F(2, 10) == F(3, 10)
0.1 + 0.1 + 0.1 != 0.3
F(1, 10) + F(1, 10) + F(1, 10) == F(3, 10)
```

**Why:** a float is a different alphabet: every result is landed on the nearest binary fraction, and one tenth is not a binary fraction.

The float alphabet's rules can even change with the host. From Python 3.12, `sum()` adds floats with a compensated rule, so `sum([0.1] * 10)` gives exactly 1.0 there, while ten plain `+` steps still do not. Same symbols, two rules: check which rule your version uses.

**The fix:** write `F(1, 10)`. The library refuses floats so this cannot slip in:

```check
isolate(F(1, 10)) == R(F(1, 10), 1)
```

> **Rigor.** Tier: FORCED (IEEE 754's rule). Guide 18.

---

## E20. Taking a square root to compare distances

**The error:** `sqrt(dx*dx + dy*dy) < 5`.

**See it happen.** The root of 2 is not a fraction, so the float version lands it:

```check
(2 ** 0.5) ** 2 != 2
F(1) ** 2 + F(1) ** 2 < 5 * 5
```

**The fix:** compare squares. "Within 5" is `dx*dx + dy*dy <= 25`, exact.

```check
closest(R(5, -2), R(5, 0))[1] == 25
```

> **Rigor.** Tier: FORCED. Guide 11.

---

## E21. Stopping a rule early and calling it done

**The error:** running the e series to 1/6! and reporting "e is within 1/720" (the last term), not the tail.

**See it happen.**

```check
E_poly(6, 1)[2] == F(1, 720)
E_tail_bound(6) == F(1, 4410)
E_tail_bound(5) > F(1, 720)
```

The shortfall of the stage (1/720) is not the distance to e. The proven distance after stage 6 is the whole tail, at most 1/4410. Stop at stage 5 and the tail is larger than 1/720.

**The fix:** report the proven bound on the whole remainder, not the last term.

> **Rigor.** Tier: FORCED (the tail bound is a closed fraction). Guide 13.
