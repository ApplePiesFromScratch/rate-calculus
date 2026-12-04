# KAKERU (掛ける, to multiply): what multiplying does, drawn in 3D

**Board:** an ESP32-C3 SuperMini with a 2.0" ST7789 screen (320 × 240), wired as MUSUBI, KAGIRI and MISERU. The chip has no float unit; everything on screen is computed in whole numbers.

**What it shows:** six scenes in a loop, about two minutes in all.
- **Amber lines:** what is often taught about multiplying.
- **Green lines:** what the picture shows instead.
- **Lamps along the bottom:** live checks of each claim. They are green on every frame of the checked cycle.

The words assume only what a viewer already knows from school. They use no special vocabulary from this project.

![one cycle](pics/kakeru.gif)

![the six scenes](pics/kakeru_sheet.png)

These are desk renders. The emulated chip's screen matches them frame for frame (see the checks below).

## The six scenes

**1. A box grows (width × depth × height).** Three edges, each a reading (size, rate), take one step at a time. The new shell is pulled apart so you can see its pieces:
- three **slabs** (one rate, two sizes);
- three **rods** (two rates, one size);
- one **corner** (three rates).

*Often taught:* the thin pieces are "infinitely small" and vanish.
*Shown:* every piece is counted, and old + slabs + rods + corner = new, exactly, every step.

*Often guessed:* a product's rate is the rates multiplied.
*Shown:* 6 × 5 × 7 = 210 is only the corner. The rate is the slabs: the book's mix rule `(v1·v2, r1·v2 + v1·r2)` applied twice gives exactly the slabs. The rods and corner are how the slabs themselves grow.

**2. Times minus one.** An arrow (3, 1) turns a half turn, then another, and comes home exactly.

*Often taught:* "two negatives make a positive", a rule to learn by heart.
*Shown:* ×(−1) is a half turn, and two half turns are a whole turn.

The turn itself has no angle in it. It is two whole numbers (P : Q), and the tip is (Q² − P², 2PQ) / (P² + Q²). That point is on the circle for any whole P and Q, because (Q² − P²)² + (2PQ)² = (P² + Q²)². One of the two numbers steps by one each latch.

**3. Times i.** The same arrow turns a quarter turn, then another, landing where ×(−1) put it.

*Often taught:* i is "the square root of −1", an imaginary number.
*Shown:* on a number line nothing squares to −1, and that stays true. But i is a quarter turn, and done twice it is a half turn, which is ×(−1). That is all i × i = −1 says.

**4. Arrow times arrow.** (a, b)(c, d) = (ac − bd, ad + bc): four whole multiplies. The triangle (0, 1, w) and the triangle (0, z, zw) have the same shape, so lengths multiply and turns add. The length check |zw|² = |z|²·|w|² is exact in whole numbers.

*Often taught:* to multiply, change to angles with sin, cos and π, add, and change back.
*Shown:* no angle appears, and nothing is rounded. The −bd is the one special part: two quarter turns make a half turn.

**5. A turn in 3D: four whole numbers.** Two cubes spin by the same turn.

- **Left cube:** its turn is four whole numbers (a, b, c, d). This is Hamilton's 1843 rule, called quaternions in standard texts. Each latch it is composed with the step turn, and halved (with the nearest-even rounding) whenever any of the four passes 4,096. Its nine-entry matrix is whole numbers over a² + b² + c² + d². M·Mᵀ = n²·I is checked every latch, so lengths and right angles are kept exactly.
- **Right cube:** "the usual way". The corners are kept in 1/16 pixel and turned every latch by the same turn's table, rounded to 1/4,096, with products floored by a shift. Over the scene's 1,800 turns it slides up to **90 pixels**, and its edges wander between about 92% and 100% of their start.

*Often asked:* can you add a third part to complex numbers to turn in 3D? No three-part number multiplies that way. That's a classical theorem (Frobenius, 1877), stated here, not derived. A 3D turn takes four numbers.

The flat turn (P : Q) is the four-number turn with two of the four at zero. Turning the y–z plane by (a, b, 0, 0) gives exactly the heading (b : a) (checked in `core_test`).

*Often assumed:* spinning a model again and again keeps it rigid. The rounded way creeps. The usual cure is to recompute from an angle counter every frame. That works, but the counter is time itself, which this project doesn't use. Here the turn itself is kept and composed.

**6. Order matters in 3D.** The left cube tilts then spins; the right one spins then tilts. They end differently.

As four numbers, with tilt = (1,1,0,0) and spin = (1,0,1,0), each a quarter turn:
- spin × tilt = (1,1,1,−1);
- tilt × spin = (1,1,1,1).

*Often taught:* order never matters in multiplying.
*Shown:* that's true for numbers, and for turns in one flat plane. In 3D the turns go round different axes.

## Hands

| Control | What it does |
|---|---|
| **A** | next scene |
| **B** | the other caption page (scene 5 has three) |
| **C** | hold |
| **stick press** | start this scene again |

With no hands, it loops.

**Wiring:** SCK 4, MOSI 6, RST 10, DC 5, CS 7, BL to 3V3. Buttons to ground: A 3, B 20, C 21. Stick press 2.

**Arduino IDE:** "ESP32C3 Dev Module", USB CDC On Boot: Enabled. The Serial Monitor at 115200 shows the boot checks and real frame times. The sketch carries the lag fix from MODOSU: USB prints never wait, `loop()` never returns, and the watchdog is fed.

## Checks

| Check | How | Result |
|---|---|---|
| The rules over many values | `tools/core_test.c` | box: growth = slabs + rods + corner on 100,000 boxes, and the mix rule twice = slabs; arrows: \|zw\|² = \|z\|²\|w\|² on 100,000 pairs, i·i = −1, (−1)(−1) = 1; headings on the circle at every step for N = 1..40; 3D: M·Mᵀ = n²·I on 100,000 four-number turns; order: (1,1,1,−1) ≠ (1,1,1,1); the composed turn rigid on all 3,000 latches |
| The board checks itself | `boot_checks()` at power-up | the same three rules on 2,000 values each; printed on the Serial Monitor |
| The picture's claims, recomputed | `tools/check_trace.py` reads every frame's numbers and checks them again in Python | 2,830 frames, all six scenes: no lamp red, box pieces add up, every turn on the circle, every 3D turn rigid |
| Planted faults | `PLANT_CORNER` (the corner "too small to count"), `PLANT_SIGN` (i·i taken as +1), `PLANT_QUAT` (one sign in the 3D matrix) | each makes `core_test` FAIL and the trace FAIL (527, 781 and 1,231 problems) |
| Fits the screen | the desk twin flags any line wider than the glass | none |
| Compiles | arduino-cli, `esp32:esp32:esp32c3:CDCOnBoot=cdc` | 352,145 B flash; 35,256 B RAM (10%) |
| Emulated chip == desk | `tools/check_kakeru.sh`: the C3's own build (`-DMOUTH_FIFO -DNULL_WIRE -DFRAMES=2830`) in Espressif QEMU | **IDENTICAL: 2,830 of 2,830 frames**, chip screen == desk screen; the trace checker passes on the chip's own numbers |
| Drawing cost (emulated) | the chip's cycle counter, per frame, in QEMU | 2.5–3.7 million cycles, about 16–26 ms at 160 MHz. On the board the screen wire (153,690 bytes at 40 MHz, about 31 ms) should set the frame time. |

**Not run:** a real board. The QEMU run executes the C3's own instructions but draws to no wire, so real frame times are only known from the board's Serial Monitor.

**Two things found on the way, and what was done:**

- **Drawing was too slow (fixed).** Before the line-drawing fix, the arrows scene cost 18.7 million cycles a frame, about 8 frames a second.
  - Each thick-line pixel did a 64-bit division, which this chip does in software, and long grid lines scanned whole rows.
  - Now each row's span is computed once, and pixels are tested with multiplies only. The picture's claims are unchanged, and the run above is after the fix.
- **One emulator reset (most likely QEMU, not the sketch).** That same earlier run hit one interrupt-watchdog reset at frame 1,277.
  - It struck in the system's idle loop, waiting for an interrupt, not in this sketch's code.
  - After restarting, that run matched the desk on all 2,830 frames.
  - The run after the fix had no reset.
  - It is recorded here in case a board ever shows the same thing.

## Files

- `kakeru/kakeru.ino`: the one file to upload. `tools/assemble.py` builds it from `head.txt`, `panel.txt` (MUSUBI's screen driver), `font.txt` and `core.h` (the arithmetic, word for word), plus `body.txt` (scenes, drawing, words).
- `tools/core_test.c`, `tools/check_trace.py`, `tools/check_kakeru.sh`, `tools/st7789_desk.cpp` (the desk twin).

## Prior art

None of the mathematics is new:
- the product rule (Leibniz);
- complex multiplication and its geometry (Wessel 1799, Argand 1806);
- the Pythagorean parametrisation behind (P : Q);
- quaternions (Hamilton 1843);
- Frobenius's theorem.

What is particular here:
- every turn is kept as whole numbers and composed, never as an angle;
- the misconceptions are set beside a picture that checks itself on every frame;
- it all runs on a $2 chip with no float unit, checked frame for frame against the desk.
