# Chapter 6. Errors when stepping a system

---

## E26. Assigning a place from its neighbours

**The error:** `new[i] = (old[i-1] + 2*old[i] + old[i+1]) // 4`: a blur that sets each place.

**See it happen.**

```check
row = [0] * 30 + [8435] + [0] * 30
blurred = assign_blur_step(row)
sum(blurred) < 8435
traded = transfer_step(row, 1, 4)
sum(traded) == 8435
```

Every rounding in the blur loses total; nothing records where it went.

**The fix:** transfer. Each face moves an amount from one place to the other as one take and one give.

> **Rigor.** Tier: FORCED (a trade keeps the sum by construction). Guide 16.

---

## E27. Books that close while the values go wrong

**The error:** "the total held, so the run is right."

**See it happen.** Move three quarters of the difference at each face:

```check
r = [0] * 31 + [8000] + [0] * 32
_ = [r := transfer_step(r, 3, 4) for _ in range(40)]
sum(r) == 8000
any(v < 0 for v in r)
```

The total is exact, and places have gone below zero.

**The fix:** check the range beside the books, every step.

> **Rigor.** Tier: FORCED (conservation is not correctness; Part V, Unit V5). Guide 16.

---

## E28. Sweeping faces in place

**The error:** updating places face by face, so each face reads the result of the face before.

**See it happen.** One step from a single peak, swept in place, then the same on the mirror image:

```check
row = [0, 0, 100, 0, 0]
swept = transfer_step_inplace(row, 1, 4)
mirrored = transfer_step_inplace(row[::-1], 1, 4)[::-1]
swept != mirrored
sum(swept) == 100
```

The total is kept, yet the peak spreads differently to the left and to the right: the face swept second read a place the first face had already changed. The mirror of the result is not the result of the mirror.

**See the fix.**

```check
row = [0, 0, 100, 0, 0]
a = transfer_step(row, 1, 4)
b = transfer_step(row[::-1], 1, 4)[::-1]
a == b
a == [0, 25, 50, 25, 0]
```

As-found trades treat left and right alike. Lesson L08's mirror check uses exactly this test.

**The fix:** every trade reads the places as the latch found them; hand all trades on together afterwards.

> **Rigor.** Tier: FORCED for the as-found version's symmetry; the planted sweep is caught in L08. Guide 28.

---

## E29. Expecting floats to run back

**The error:** stepping a reversible rule in floats and expecting to come home.

**See it happen.**

```check
def push(p): return -mouth(p * 3, 50)
out = run_forward(7, 9, push, 2000)
run_back(out[0], out[1], push, 2000) == (7, 9)
```

In whole numbers it comes home exactly, though the push rounds every latch. `examples/09_run_back` runs the same step in floats: 0 of 32 places come home exactly.

**Why:** every float step lands the state itself, and a landing sends two states to one. The whole-number version lands only inside the push, which both directions share.

> **Rigor.** Tier: FORCED for the whole-number run (the step is solved both ways). Guide 16.

---

## E30. An instruction that loses a bit

**The error:** expecting to undo `x → 2x` on bytes.

**See it happen.**

```check
collisions(lambda v: v + v) == 128
collisions(lambda v: v * 5) == 256
```

Doubling sends 256 bytes to 128 outputs. Two inputs land on each output, so no later step can tell them apart.

**The fix:** count distinct outputs over the whole alphabet before relying on an inverse.

> **Rigor.** Tier: FORCED (enumerated over all 256 bytes). Guide 16.
