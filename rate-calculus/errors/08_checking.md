# Chapter 8. Errors when checking your work

---

## E39. A check that cannot fail

**The error:** a check that passes on the right answer and would also pass on a wrong one.

**See it happen.**

```check
weak = lambda r: r.value == 9
weak(isolate(3) * isolate(3)) and weak(R(9, 1))
strong = lambda r: r == R(9, 6)
strong(isolate(3) * isolate(3)) and not strong(R(9, 1))
```

The weak check passes the right answer and the "multiply the rates" answer alike.

**The fix:** plant a wrong answer beside every check and confirm the check refuses it. This repo does it for every core rule (`tools/check_all.py`).

> **Rigor.** Tier: house rule 11. Guide 20.

---

## E40. An empty grid that "passes"

**The error:** `all(...)` over a list that came out empty.

**See it happen.**

```check
all([]) == True
certify(lambda z: z * z, 3, values=()).tier == "UNPAID"
```

**The fix:** count what was weighed, and refuse when it is zero. `tools/check_docs.py` fails a guide that should carry claims but carries none.

> **Rigor.** Tier: FORCED (Python's rule). Guide 20.

---

## E41. More runs in the same setting as more evidence

**The error:** "it passed a thousand times."

**What happens:** a thousand runs in one context see one kind of failure. They are one witness.

**See it happen.** The heading trap: rounded turns lose no point for (1 : 2), so a thousand tests drawn from that family would all pass. (1 : 4) loses 860 points of 3,721.

```check
pts = [(a, b) for a in range(-30, 31) for b in range(-30, 31)]
len(pts) - len({turn_point_rounded(a, b, 1, 2) for a, b in pts}) == 0
len(pts) - len({turn_point_rounded(a, b, 1, 4) for a, b in pts}) == 860
```

**The fix:** count distinct witnesses: different families, cuts and implementations.

> **Rigor.** Tier: EMPIRICAL (Part V, Unit V7). Guide 20.

---

## E42. Scoring on the set you tuned on

**The error:** reporting a tuned threshold's score on the tuning set.

**What happens:** the score describes the tuning set. In Part V's run, a threshold tuned on 200 readings scored 186/200 there and 179/200 on a sealed set read once afterwards.

**The fix:** write the kill line first; seal it; read the sealed set once. Lesson L10 walks through it.

> **Rigor.** Tier: EMPIRICAL (Part V, Unit V8). Guide 20.

---

## E43. Editing the checker to make it pass

**The error:** a red check, and a fix to the check.

**What happens:** the witness is gone and the claim stands on nothing.

**The fix:** fix the work, or report the failure. Never edit a checker, a planted fault, a reference solution or an expected output to turn it green.

> **Rigor.** Tier: house rule 12.

---

## E44. "It compiles" reported as "it works"

**The error:** reporting a build as a run, or an emulator run as a device run.

**The fix:** report three columns, **ran**, **not run** and **skipped**, and where each ran. `tools/check_all.py` prints SKIPPED for the C core when no compiler is installed, and never counts it as passed.

> **Rigor.** House rule 6. Guide 21.

---

## E45. Patching a claim past its load

**The error:** adding one more exception, one more mechanism, one more tuned constant.

**See it happen.**

```check
standing(3, 1, 0) == (F(3, 4), "keep")
standing(3, 3, 0) == (F(1, 2), "reconfigure")
```

At load equal to witnesses, the claim's standing has halved.

**The fix:** at L ≥ C, keep the core that needed no patch, and vent the rest as a new claim at L = 0. Effort already spent is not a term.

> **Rigor.** Tier: STIPULATED (Part V, Unit V9). Guides 20, 27.

---

## E46. Writing a reading as a thing

**The error:** "the swirl", "the market's mood", "the system's memory".

**The fix:** name the rule, the cut and the grain. "The turning counted round 2 × 2 loops, read at latch 300."

```check
Box().turning(15, 10) == 0
```

*(A still box: the turning round that loop reads 0. The words name the loop.)*

> **Rigor.** House rule 8. Guide 01.

---

## E47. "It cannot be done"

**The error:** turning a failed search into a fact about the world.

**The fix:** "three approaches failed; here is how each failed." A proof about a stated set is fine. "No fraction squares to 2" is finite and checked, and it does not say the question has no answer.

```check
all(F(a, b) ** 2 != 2 for a in range(1, 60) for b in range(1, 60))
sqrt2_averaging(4)[-1] ** 2 - 2 == F(1, 221682772224)
```

The first line is only a finite search, not the proof (the proof is guide 12's). The second line is the rule answering anyway.

> **Rigor.** House rule 7. Guide 12.
