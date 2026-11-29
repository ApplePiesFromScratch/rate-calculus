# Chapter 7. Errors in models and code

---

## E31. Pushing by the difference of crowding

**The error:** in a fluid built from trades, letting a face push by s[a] − s[b].

**See it happen.** Lesson L08's planted `push_by_difference.py` runs this rule on a ring. The bump of crowding sharpens instead of spreading: its top never falls below 3/4 of its start. The 2-D box shows the same thing: places pile up to many times their start, and others empty.

The working rule pushes by the crowding on **both** sides. Each place then feels the difference between its two faces, so even crowding cancels:

```check
b = Box()
do b.puff(16, 17, 4000)
_ = [b.latch() for _ in range(200)]
min(b.s) > 900 and max(b.s) < 1100
all(b.books())
```

> **Rigor.** Tier: EMPIRICAL (L08's plant; the box runs). Guide 28.

---

## E32. Relating lift to the neighbour instead of the context

**The error:** a warm place lifted by how much warmer it is than the place next to it.

**What happens:** the neighbour is usually part of the same puff, so the lift is near zero inside a puff and large only at its rim. The puff shreds into streaks. In the project's runs, relating each place to the box as a whole made the puff rise as one.

**See the fix.**

```check
b = Box()
do b.puff(16, 17, 4000)
start = b.warm_row()
_ = [b.latch() for _ in range(300)]
b.warm_row() < start - 8
```

The warm row (warmth above the box's mean) climbs more than eight rows in 300 latches, with lift read against the box's own warmth.

> **Rigor.** Tier: EMPIRICAL (one run; the constants are choices). Guide 28.

---

## E33. Feeding a score back into the rule

**The error:** optimising a pattern, design or model against a fitness number that is itself a reading.

**What happens:** the rule learns the reading, not the situation. The rule takes up whatever raises the number, including what the number cannot see.

**See the fix.** Let the context decide, and read the result:

```check
f = Flux(400)
s = f.add("simple", C=2, cells={0, 1}, take=2, vent_num=1, vent_den=2)
h = f.add("heavy", C=2, cells={2, 3}, take=3, vent_num=0, vent_den=1)
_ = [f.latch() for _ in range(300)]
do f.drain(f.field - 2)
_ = [f.latch() for _ in range(300)]
h.refused > 0 and f.books()
```

No pattern was scored. After the context changed, the heavy one was refused when the field could not cover it.

> **Rigor.** Tier: STIPULATED (readings never feed rules; Part V, Unit V8). Guide 27.

---

## E34. Calling a greedy answer optimal

**The error:** "the squeeze found 39 letters, so 39 is the fewest."

**What happens:** a greedy merge stops when no single merge is allowed. A different order can do better. So 39 is a **roof**: a design with 39 letters exists. Whether fewer letters would work was not searched; no floor was computed.

**See it:** `examples/13_custom_alphabet` reports letters after squeezing and makes no "fewest" claim.

```check
scan_closure2({1, 2, 3, 4}, lambda a, b: F(a, b))[0] == 8
```

*(The closure scan above is a complete enumeration, so its count is a floor and a roof at once. A greedy search gives only one side.)*

> **Rigor.** Tier: name roofs and floors separately. Guide 19.

---

## E35. Trusting a hash match as equality

**The error:** skipping work because two hashes match.

**See it happen.**

```check
collisions(lambda v: v & 0x0F) == 16
```

Folding 256 bytes onto 16 values means 16 bytes share each value. Any hash folds many inputs onto few.

**The fix:** treat a match as a reading. If you skip work on a match, bound the cost of a wrong skip (for example, rewrite everything every N steps anyway).

> **Rigor.** Tier: FORCED (counting). Guide 18.

---

## E36. Letting a bool act as a number

**The error:** `True + True == 2` in Python, so a flag slips into arithmetic.

**See it happen.**

```check
(True + True) == 2
```

**The fix:** refuse bools where numbers belong. `ratecalc` does:

```check
F(1) == 1
```

*(`F(True)` raises TypeError: "a bool is not in this alphabet".)*

> **Rigor.** Tier: STIPULATED (bool leaves the alphabet; math-of-logic's rule). Guide 18.

---

## E37. Dropping a live rate when changing type

**The error:** `float(reading)` or `int(...)` on a quantity that is still changing, losing its rate silently.

**See it happen and the fix together.**

```check
drop_rate(R(5, 0)) == 5
drop_rate(R(5, 2)) == LIVE_RATE
```

A Reading with rate 0 can become a plain value. One with a live rate cannot: the conversion is refused by name.

> **Rigor.** Tier: STIPULATED (channel preservation). Guide 18.

---

## E38. Reading the cycle counter as a clock

**The error:** timing code by counting CPU cycles across a wait.

**What happens:** on some chips (the ESP32-C3 in the project's runs) the cycle counter nearly stops while a task sleeps, so a wait looks almost free. A cycle count measures work, not time passed.

**The fix:** read two counters, work (cycles) and world (ticks), and read their ratio: about cycles-per-tick while awake, near 0 while asleep. Read any clock only as its change.

```check
rate(isolate(0, 160000), isolate(0, 1)) == 160000
rate(isolate(0, 1600), isolate(0, 1)) == 1600
```

*(The two lines are readings of the same chip over the same number of ticks, awake and mostly asleep: the ratio shows the sleep.)*

> **Rigor.** Tier: PRESUMED for any chip you have not measured; EMPIRICAL for the C3 in the project's runs. Guide 18.
