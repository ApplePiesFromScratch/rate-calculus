# Chapter 5. Errors with whole numbers

---

## E22. Rounding as you go

**The error:** landing each intermediate result on a whole number.

**See it happen.** Scale 7 by 3/2 three times, landing at every step, then once at the end:

```check
v1 = mouth(7 * 3, 2)
v2 = mouth(v1 * 3, 2)
v3 = mouth(v2 * 3, 2)
(v1, v2, v3) == (10, 15, 22)
mouth(7 * 27, 8) == 24
F(7 * 27, 8) == F(189, 8)
```

The exact answer is 189/8 = 23 5/8, which lands on 24. Landing at every step gives 22: 10.5 landed on 10 (half to even), and that half unit was then multiplied by 3/2 twice.

**The fix:** keep exact fractions (or carry remainders) through the chain; land once, at the edge.

> **Rigor.** Tier: FORCED (each landing loses up to half a unit; products multiply the losses). Guide 15.

---

## E23. `if` where the carry needs `while`

**The error:** sending at most one pulse a tick.

**See it happen.** At 7/3 a tick can owe three pulses:

```check
c = Carry(7, 3)
[c.tick() for _ in range(3)] == [2, 2, 3]
```

With `if`, every tick sends one pulse and the carry grows without bound. The books still hold, because they count the carry. That is why the books alone are not the check: `0 <= carry < d` is part of it.

**The fix:** `while carry >= d`, and check the bound with the books.

> **Rigor.** Tier: FORCED. Planted fault: `RC_PLANT=carry-if`. Guide 15.

---

## E24. Using a floor, or truncation, as the mouth

**The error:** `int(x)` or `x // 1` to "round".

**See it happen.**

```check
toward_negative(-7, 2) == -4
toward_zero(-7, 2) == -3
toward_negative(7, 2) == 3
mouth(-7, 2) == -mouth(7, 2)
toward_negative(-7, 2) != -toward_negative(7, 2)
```

A floor is not mirror-true: −7/2 lands on −4 while 7/2 lands on 3. Anything turned or reflected then lands differently on the two sides.

**The fix:** the mouth: nearest, half to even, mirror-true.

> **Rigor.** Tier: STIPULATED (half to even is a choice). Planted fault: `RC_PLANT=mouth-floor`. Guide 15.

---

## E25. Reading a shift as division

**The error:** `x >> 1` for "half of x".

**See it happen.**

```check
3 >> 1 == 1
mouth(3, 2) == 2
-1 >> 1 == -1
mouth(-1, 2) == 0
```

A right shift lands toward the more negative number. On −1 it gives −1.

**The fix:** name the landing you want. If the mouth is meant, use it.

> **Rigor.** Tier: FORCED (two's complement). Guide 15.
