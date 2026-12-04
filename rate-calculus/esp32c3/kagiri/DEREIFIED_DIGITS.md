# Others' work on digits, de-reified: what it gave KAGIRI

This applies the method from `claude/VP_VNP_DEREIFIED.md` and lesson L11 to published work on computing the digits of constants. For each claim:
- write it as it is usually said;
- write it again as a relation, with every cut named;
- ask what moves when each cut moves.

Read from the sources listed at the end, on 29 Nov 2026.

## The map

| Map | What it reifies | The relation | What you use |
|---|---|---|---|
| "√2 to 28 trillion digits" (y-cruncher, 2025, Newton's method) | √2 as a decimal string, finished to a length | (rule, alphabet, certificate, memory): a rule reaching √2, written out in base ten, with a check, inside a machine's memory and disk | The record is a fact about all four cuts, not about √2 |
| y-cruncher's event log: InvSqrt → Multiplying → Base Converting → Verifying Base Conversion | "Computing √2" as one job | Two jobs: reach the number in binary, then change it into the base-ten alphabet. In the 2016 ten-trillion-digit run, base conversion takes about as long as everything before it. | **Base ten costs about as much as the number.** In KAGIRI it costs more: 1,953 M word operations to say √2 in base ten, against 113 M to reach it, 17 times as much. That is shown on the glass. |
| The record rule: two computationally independent methods, whose digits must match | "These digits are right" as a property of the digits | Agreement between two implementations: one kind of witness, done twice (habit 3 of the VP note) | KAGIRI has three implementations: the chip, the desk twin and Python's `isqrt`. That is still one kind of witness, done three times. |
| y-cruncher's base-conversion check, Floor(bin × 10^dec) mod (2^61 − 1) | "The conversion is right" | An exact identity between the binary value and the decimal digits, checked modulo a prime | **Adopted.** After streaming, r₀·10ᴺ = Q·D + R must hold modulo 2³¹−1, 2³¹−19 and 2³¹−61. It is a strong check, not a proof. The plant (the division's correction skipped) must turn it coral. |
| "Newton's method for √2" | A method separate from the number | On p/q, the averaging rule x → (x + 2/x)/2 is squaring 1 + √2 in its own ring Z[√2]: pₖ + qₖ√2 = (1 + √2)^(2ᵏ) | **The invariant is free.** The norm p² − 2q² is multiplicative, so it stays 1 at every step: the certificate comes from the rule itself, not from a second run. It also rewrites the step. p' = p² + 2q² becomes 2p² − 1. Then 2pq = (p+q)² − p² − q², with q² = (p² − 1)/2 from the invariant, so a step is two squarings and no multiply: n² word products instead of 3n². Measured: 170 M → 113 M for the whole climb. |
| The e spigot (Sale 1968; Rabinowitz–Wagon 1995) | e's digits as something extracted from e | In the mixed-radix base (1/2, 1/3, 1/4, …), e = (2; 1, 1, 1, …). The spigot is only a base conversion from that alphabet into base ten. | **The cost belongs to the alphabet**, as in TSUZURI and in the VP note's alphabet cut. In its own alphabet e has no work in it at all. The glass says so. |
| "The spigot needs n terms" | A fixed term count | Terms needed against digits still to come: n! > 10^(digits left + guard) | **Drop terms as digits come out.** By the end KAGIRI uses a fraction of its 13,620 terms, and no digit left needs the rest. |
| GMP's thresholds: basecase → Karatsuba → Toom → FFT by size | One best algorithm | Cost against (size, memory, machine): each method wins over a range of sizes | **Choose by memory as well as size.** Karatsuba where its scratch (about 4n words) fits, up to step 18. Schoolbook at step 19, which needs no scratch, so the last step fits in 216 KB. This is what reaches 400,005 digits rather than 200,000. |

## Tiers for KAGIRI's claims

| Claim | Tier |
|---|---|
| p₁₉/q₁₉ − √2 < 1/(2q²), so 401,367 digits are sure | FORCED, given p² − 2q² = 1 and exact arithmetic |
| p² − 2q² = 1 at steps 1–16 | FORCED: checked exactly on the chip |
| p² − 2q² = 1 at steps 17–19 | FORCED by the algebra, given exact arithmetic. The arithmetic is checked modulo three primes: EMPIRICAL. |
| The streamed digits are p/q's digits | EMPIRICAL: three checks, each independent of the others: <ul><li>the modular identity on the chip;</li><li>agreement with step 18's preview;</li><li>Python's `isqrt` on the desk (all 400,005 digits, by hash, samples and tail).</li></ul> |
| e's 50,000 digits are sure | FORCED by the tail bound (13,620 terms, n!·n > 10^50,012) and the guard digits not being all 9s. Python's series on the desk agrees: EMPIRICAL. |
| The chip computed them, as the desk did | EMPIRICAL: chip glass == desk glass on every frame in QEMU. The real board has not been run. |

**What no check covers:** that "√2" on the glass means √2. The rule and the bound say it does, but no machine checks that the claim was written down correctly (habit 2 of the VP note).

## Sources

- [numberworld.org: Square Root of 2 computations](https://www.numberworld.org/digits/Sqrt(2)) and [y-cruncher records rules](https://numberworld.org/y-cruncher/records.html)
- y-cruncher validation logs: [2016 ten trillion](https://www.numberworld.org/y-cruncher/records/2016_5_24_sqrt2.txt), [2016 five trillion](https://www.numberworld.org/y-cruncher/records/2016_4_2_sqrt2.txt), [2025 28 trillion](https://numberworld.org/y-cruncher/records/2025_6_8_sqrt2.txt)
- Rabinowitz & Wagon, "A Spigot Algorithm for the Digits of Pi", American Mathematical Monthly 102 (1995), [copy](https://www.cs.williams.edu/~heeringa/classes/cs135/s15/readings/spigot.pdf)
- [GMP manual: Multiplication Algorithms](https://gmplib.org/manual/Multiplication-Algorithms) and [Divide and Conquer Division](https://gmplib.org/manual/Divide-and-Conquer-Division)
