# MUSUBI (結び, knot): is it knotted? On the ESP32-C3, bare metal

The oldest question in knot theory, asked on the glass: **is this tangle really knotted, or can it be untied without cutting?** Five closed curves relax in whole-number 3D. Every move of every point is checked exactly and refused if a strand would pass through another. The chip reads three things from the picture as it moves: the crossings, the **determinant |Δ(−1)|**, and a **Fox colouring** of the arcs.

![a round of MUSUBI](pics/musubi.gif)

![the trefoil coloured, the figure eight, the fake trefoil seen with no crossings, Goeritz stalled, the 4D pass, untied](pics/musubi_sheet.png)

## What is on the glass

| # | Knot | What happens | What it proves |
|---|---|---|---|
| 1 | **Trefoil** | It relaxes into the classic three-lobed shape, drawn as a tube with gaps at its crossings and its arcs in three colours. The determinant stays 3 and the colourings stay at 9 on every frame. | **Knotted.** Its determinant isn't 1, and the 3-colouring survives every move. Proven by an invariant. |
| 2 | **Figure eight** | Determinant 5, with 25 colourings by five colours. | Knotted, and not the trefoil. |
| 3 | **Fake trefoil** | The trefoil's drawing with one crossing changed. Its determinant is 1, which can't decide. The chip searches 289 view directions while it relaxes, and finds one with **0 crossings**. The main view turns to it, and the "trefoil" is a plain loop. | **The unknot.** Proven by a witness: a view with no crossings, reached without one strand passing another. |
| 4 | **Goeritz's hard unknot** (1934, 11 crossings) | Its determinant is 1. The flow takes its best view down to 9 crossings, then stalls. | **Not finished.** See below. |
| 5 | **4D** | The trefoil again, pulled toward a circle with strands **allowed to pass**. Each pass is marked in coral. The determinant jumps from 3 to 1 at the first pass, and the curve unties to 0 crossings. | Knotted is a relation, (curve, space, no passing), not a property of the curve alone. A pass is a crossing change. In 4D a crossing change needs no meeting, which is why every knot unties there. |

**The strip:**
- Five squares say which knot is on.
- The lamps sit at the right: green means held, coral means open, dim means waiting.

The inset at the top right always shows the best view found so far.

## The tools, evolved as the attempt went (each kept because it fixed a failure that was seen)

1. **Gauss code → layout.** Burton et al.'s appendix gives the hard unknots as signed Gauss codes (+ over, − under), with no layout. A code is planar only for the right turn at each crossing: the faces must number n + 2. Searching the turns finds it.
2. **Tutte's drawing, with a frame.** Pinning the largest face put crossings on the rim, so a frame was pinned outside instead.
3. **Each edge resampled evenly, crossings left out.** Tutte's drawing crowds points at crossings, and rounding made repeated points that jammed everything. Resampling the whole curve cut a corner and **changed Goeritz into a determinant-3 knot**, which the exact check caught. Each edge is now resampled on its own, and each pass runs straight across its crossing.
4. **An exact polygon check** (`tools/check_poly.py`): crossings, touches and the determinant, read from the integer polygon itself, before the chip sees it.
5. **The no-pass rule.** A moving point's two edges sweep two triangles, and no other edge may meet them: exact integer orientation tests, with touching counted as meeting. A one-unit nudge breaks exact coincidences, and each nudge is checked as a move: 4 of Goeritz's were refused.
6. **Collinear isn't touching.** Disjoint segments on one line had been read as touching, which blocked every reading.
7. **Physics, in five failures:**
   - Fixed springs exploded.
   - Repulsion between nearby points of the same strand stretched it.
   - A pull to the plane pressed every crossing shut.
   - Springs pulling the rope tight locked it.
   - Point-only repulsion let strands press into the middle of segments.

   What survived:
   - edge springs;
   - all-pairs inverse-square repulsion;
   - **point-to-segment contact repulsion**;
   - kicks, each still checked;
   - **sliding:** a refused move tries its x, y and z parts one at a time.
8. **Reading the best of many views**, not one. A crossing count along a single view isn't a property of the 3D curve. A 0-crossing view of the 3D curve proves the unknot.

## The hard unknot: how close it got, and what that says

Goeritz's unknot reached **9 crossings** in its best view, from 11 in its diagram and 12 after the checked nudge. It never reached 0. Breathing the repulsion and searching 220 view directions didn't change that, and neither did Thistlethwaite's 15-crossing unknot, which reached 10 on the desk.

**De-reified:** "hard" is usually said of a diagram. A hard diagram must get more tangled under Reidemeister moves before it can get simpler. As a relation, hardness belongs to (diagram, moves, a measure that may only go down). This flow is another monotone procedure: energy only goes down, and the near-flat start keeps it close to the diagram. It stalls in the same way. The easy unknot (the fake trefoil) falls open in about 120 moves; the hard one doesn't. **The difficulty moved with the method, not with the knot.** This proves nothing about the knot; it only says this method has the same blind spot.

What would finish it, not built here:
- a move sequence that is allowed to go up first (Reidemeister search with one extra crossing, as the literature finds for Goeritz);
- a non-monotone 3D path, such as a large lift, or a pulled-tight phase followed by inflation.

## What each claim rests on

| Claim | Tier |
|---|---|
| The trefoil and figure eight are knotted | FORCED: the determinant (mod two primes, agreeing) is 3 or 5, not 1, and it is unchanged at every frame |
| The fake trefoil is the unknot | FORCED on the cut "moves checked by exact orientation tests": a 0-crossing projection of a curve reached without a pass |
| The relaxation never passed a strand | FORCED by the check on every move (refusals counted on the glass), given the arithmetic |
| Goeritz's knot type | Unknot by the literature. On this chip, only determinant 1 and 9 crossings: undecided here |
| The 4D trefoil changed knot type at a pass | FORCED: the determinant left 3 only on frames after a pass |
| The chip did this | EMPIRICAL: chip glass == desk glass in QEMU (see below) |

## What was run

`bash tools/check_musubi.sh` runs all six steps. `desk` runs steps 1–3.

1. **Determinants from the Gauss codes alone** (Python, exact fractions): 3, 1, 5, 1, 1.
2. **The desk twin.** These hold over a whole round of 4,500 frames:
   - The boot determinants, read from the polygons, equal the Gauss-code ones.
   - Trefoil: determinant 3 and 9 colourings on all 570 read frames.
   - Figure eight: determinant 5 and 25 colourings on all 570 read frames.
   - Fake trefoil: determinant 1 throughout, and seen with 0 crossings from frame 1,245.
   - Goeritz: determinant 1 on all 1,720 read frames.
   - 4D: the determinant left 3 only after a pass.
   - Panel == picture on every frame, and every line fits the glass.
3. **The planted fault** (the no-pass rule off in the trefoil scene, with the circle pull on) is caught: the trefoil's determinant changes.
4. **The board build:** flash 321,737 bytes; globals 84,552 bytes.
5. **The emulated chip** (Espressif QEMU, 4,520 frames: one whole round and the start of the next). Every trace check above holds on the chip too. 6,092 stack words were never touched, and 211,512 bytes of heap were left.
   - The first run, stopped at 4,500 frames, was reset by the interrupt watchdog in the end-of-run idle wait. The CPU was in the idle task, waiting for an interrupt that QEMU's instruction-counted clock didn't deliver.
   - Its frames 1–4,499 were already identical to the desk.
   - The rerun went through the round's wrap and ended cleanly.
6. **Chip == desk:** the glass is identical on all 4,520 frames.

Work per frame, by the emulator's count at 160 MHz: about 80 ms of math (two relaxation steps, the readings, and four view directions), plus the drawing. So expect several frames a second on the board, which prints its real frame times.

## Hardware

- ESP32-C3 SuperMini + 2.0" ST7789, wired as KAGIRI and MISERU: SCK 4, MOSI 6, RST 10, DC 5, CS 7, BL 3V3. Buttons to ground: A 3, B 20, C 21. Stick press 2.
- Arduino IDE: **ESP32C3 Dev Module**, USB CDC On Boot: Enabled. One file: `musubi/musubi.ino`.

**Hands:**

| Control | What it does |
|---|---|
| A | Next knot |
| B | Let strands pass, or not, in any scene |
| C | Hold |
| Stick press | Start this knot again |

## Sources

- Burton, Chang, Löffler, de Mesmay, Maria, Schleimer, Sedgwick and Spreer, ["Hard Diagrams of the Unknot"](https://arxiv.org/abs/2104.14076), Appendix A (Gauss codes of Goeritz, Thistlethwaite and others)
- Kauffman & Lambropoulou, ["Hard Unknots and Collapsing Tangles"](https://arxiv.org/abs/math/0601525)
- [Wikipedia: Hard unknot](https://en.wikipedia.org/wiki/Hard_unknot)
