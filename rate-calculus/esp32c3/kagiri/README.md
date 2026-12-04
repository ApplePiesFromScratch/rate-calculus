# KAGIRI (限り, the limit): how far a rule reaches on this chip

**An ESP32-C3, a $2 chip with no float unit and 400 KB of memory, writes out 400,005 digits of √2 and 50,000 digits of e, every one of them proven, with the math on the glass.**

√2 is not its digits. It is a rule, x → (x + 2/x)/2, run on whole numbers p/q, together with a bound that says how many digits are sure. KAGIRI runs that rule as far as this chip's memory goes, then changes the result into base ten nine digits at a time, in front of you. A float and a double sit beside each number, with how far they are right: 8 digits and 16.

![a round of KAGIRI](pics/kagiri.gif)

![intro, a step, the stream, the end of √2, e, the summary](pics/kagiri_sheet.png)

## What is on the glass

| Part | What you see |
|---|---|
| **Intro** | <ul><li>The rule.</li><li>√2 from a float, from a double, and from the rule. The float and double are read exactly from their bits; wrong digits are coral.</li><li>Each number in its own alphabet: √2 = [1; 2, 2, 2, …] and e = (2; 1, 1, 1, …) in base 1/2, 1/3, 1/4, …. Their digits are a change of base into ten.</li></ul> |
| **Steps 1–19** | Each step shows:<ul><li>p' = 2p² − 1 and q' = (p+q)² − p² − (p² − 1)/2;</li><li>the sizes of p and q in bits;</li><li>p² − 2q² = 1, checked exactly up to step 16 and modulo three primes beyond;</li><li>the bound 0 < p/q − √2 < 1/(2q²), with the sure digits it gives;</li><li>the word multiplies the step took, against the plain schoolbook way;</li><li>the first 1,540 digits of p/q on the wall.</li></ul> Step 19's squarings are too big for Karatsuba's scratch, so they run row by row with a progress bar. |
| **The stream** | <ul><li>All 400,005 digits pour onto the wall: r = r·10⁹; d = r/q; r = r − d·q.</li><li>The work done so far, in base ten against the work to reach √2 itself.</li><li>One digit a pass does 30× the work of nine a pass (raced at boot).</li><li>At the end: r₀·10ᴺ = q·D + R, modulo three primes.</li></ul> |
| **e** | <ul><li>e = 2 + 1/2! + 1/3! + …, with the tail after N terms below 1/(N!·N). 13,620 terms make all 50,000 digits sure.</li><li>Each pass changes base from (2; 1, 1, …) into ten, 4 digits at a time. Terms are dropped once no remaining digit needs them.</li><li>The guard digits must not be all 9s.</li></ul> |
| **Summary** | What was reached and its proof. Saying √2 in base ten took 1,953 M word operations, against 113 M to reach the number: 17 times as much. |

**The strip:**
- Five squares say which part is on.
- A coral square means a fault is planted.
- A white square means the part is held.
- The lamps sit at the right: green means held, coral means open, dim means waiting.

## Hardware

- ESP32-C3 SuperMini + 2.0" ST7789 (320 × 240 across), wired as MISERU, IRORI and KEA: SCK 4, MOSI 6, RST 10, DC 5, CS 7, BL to 3V3. Buttons to ground: A 3, B 20, C 21. Stick press 2.
- Arduino IDE: **ESP32C3 Dev Module**, core 3.x, USB CDC On Boot: Enabled. One file: `kagiri/kagiri.ino`.
- Serial Monitor at 115200 shows:
  - at boot, the first 60 digits of each number and the race;
  - after each part, `KAGIRI REAL part n took … ms`;
  - every 200 frames, the frame times.

**Hands:**

| Control | What it does |
|---|---|
| A | Next part |
| B | Plant a fault: the division's correction is skipped, and the check lamps must turn coral |
| C | Hold |
| Stick press | Start again |

## Others' work, de-reified

`DEREIFIED_DIGITS.md` reads y-cruncher's √2 records and logs, the e spigot (Sale; Rabinowitz–Wagon) and GMP's algorithm thresholds by the project's de-reification method. Each claim is written as a relation, every cut is named, and the question is what moves when each cut moves. What it gave KAGIRI:

1. **The invariant is free.** On p/q the rule squares 1 + √2 in its own ring, so p² − 2q² = 1 at every step. That proves every digit, and it rewrites the step as two squarings, with no multiply.
2. **Base ten costs more than the number.** In y-cruncher's log, base conversion takes about as long as everything before it. Here it is 17 times the work, so it is shown.
3. **Check the conversion with an identity modulo a prime**, as y-cruncher does, instead of trusting it.
4. **e is (2; 1, 1, 1, …) in its own base.** Its digits are only a change of base, and terms can go once no remaining digit needs them.
5. **Choose the algorithm by memory as well as size.** Karatsuba up to step 18, schoolbook at step 19. That is what reaches 400,005 digits instead of 200,000.

## How it was evolved (each measured by the emulator's count at 160 MHz)

| Version | Change | Steps part | Worst frame | Stream part | √2's own work |
|---|---|---|---|---|---|
| 1 | p' = 2p² − 1, q' = 2pq; two passes per nine digits | 26.5 s | 18.8 s (step 19) | 204.5 s | 170 M |
| 2 | q' = (p+q)² − p² − (p² − 1)/2: two squarings. Step 19 row by row. Exact check up to step 16. One fused signed pass. | 17.1 s | 1.0 s | 189.7 s | 113 M |
| 3 | The pass as two unsigned carry chains and a 32-bit borrow: 21 instructions a word, against 27 for two passes and 25 for the signed fused pass (counted from the compiled RISC-V) | 17.1 s | 1.0 s | **174.8 s** | 113 M |

Every version was checked against Python's digits, and every version's chip glass equals its desk glass.

## What was run

`bash tools/check_kagiri.sh` runs all six steps. `bash tools/check_kagiri.sh desk` runs steps 1–3, which is what `tools/check_all.py` runs.

1. **The digits from Python's own whole numbers** (`tools/expected.py`): √2 from `isqrt(2·10^(2N))`, and e from the series summed in integers.
2. **The desk twin:**
   - All 400,005 digits of √2 and all 50,000 of e equal Python's, by a hash of every digit, three 40-digit windows, the last 40, and e's 12 guard digits.
   - Panel == picture on every frame.
   - Every line of text fits the glass.
3. **The planted fault** (the division's correction skipped) is caught: the digits go wrong, and the agreement and identity lamps turn coral.
4. **The board build:** flash 340,387 bytes; globals 243,624 bytes, leaving 84,056 bytes.
5. **The emulated chip** (Espressif QEMU, 3,450 frames: one whole round and the start of the next). Its digits equal Python's. 6,216 stack words were never touched, and 54,296 bytes of heap were left.
6. **Chip == desk:** the glass is identical on all 3,450 frames.

Also run: the address and undefined-behaviour sanitizers over the same 3,450 frames found nothing.

**One round, by the emulator's count:**
- intro: 1.4 s;
- steps: 17.1 s;
- stream: 175 s (400,005 digits, about 2,300 a second);
- e: 16 s;
- summary: 1.4 s.

That is QEMU's instruction count, not real cycles. The board prints its real times per part.

## What each claim rests on

| Claim | Tier |
|---|---|
| p₁₉/q₁₉ is within 1/(2q²) of √2, so 401,367 digits are sure | FORCED, given p² − 2q² = 1 and exact arithmetic |
| p² − 2q² = 1 at steps 1–16 | FORCED: checked exactly on the chip |
| p² − 2q² = 1 at steps 17–19 | FORCED by the algebra, given exact arithmetic. The arithmetic is checked modulo three primes: EMPIRICAL. |
| The 400,005 streamed digits are p/q's | EMPIRICAL, three ways: the identity modulo three primes, agreement with step 18's preview, and Python on the desk |
| e's 50,000 digits are sure | FORCED by the tail bound and the guard digits. Python agrees: EMPIRICAL. |
| The chip did this | EMPIRICAL: chip == desk in QEMU |

## Not run

- The real board: its real speed, the buttons, and colours on your panel. The fixes at the top of the sketch cover colour order, inversion and rotation.
- Nothing checks that "√2" on the glass means √2. The rule and the bound say so; a checker checks a relation, never its meaning.
