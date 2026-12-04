# SUGATA (姿, pose): every pose of a parallel robot, by exact signs

ESP32-C3 SuperMini + 2.0" ST7789 (320 × 240). Whole numbers only.

![SUGATA](pics/sugata.gif)

## What it shows

**The robot.** A planar 3-RPR parallel robot: a triangular platform held by three straight legs from three base points. Set the three leg lengths and the platform can sit in up to six poses, its assembly modes.

**The hard direction.** Finding every pose from the legs is the forward kinematics of a parallel robot. For the 3-RPR it is a degree-6 problem. The usual tools are a numerical solver from a starting guess, which finds the one pose near the guess, or a symbolic sextic solved in floats.

**What the chip does.** It finds them all, every frame, by reading signs:

- **Left: the robot.** The base is three white squares. The followed pose is gold, with its legs. Every other pose is a blue ghost.
- **Right: joint space.** Leg 2 runs across, leg 3 up, and leg 1 is held at 240. It paints itself in while you watch, coloured by the number of poses:
  - 0 dark, 2 blue, 4 teal, 6 gold.
  - Its edges are where two poses meet and end (singularities). Its sharp points are cusps.
- **Bottom: the gap's sign** at each of the 256 headings round the turn. A tick marks every pose found: gold for the followed pose, green for one found inside a dip.

**The show.**
1. **Pose 2, once round the cusp.** The legs go once round the cusp at the foot of the six-pose region. The followed pose comes back to the same three leg lengths as **a different pose** (pose 2 → pose 5). On the whole way round, it never comes within 513 units of any other pose: an assembly-mode change with no singularity crossed. Innocenti and Parenti-Castelli first showed such motions; McAree and Daniel, and Zein, Wenger and Chablat, showed a path that does it must encircle a cusp. Here it is found and followed live.
2. **Pose 5, the same loop.** Round again, following pose 5. At step 27 it meets another pose, and both end: `SINGULARITY`.

**Hands:**
- Stick: legs 2 and 3.
- A: follow the next pose. B: the tour. C: hold.
- Press: the show again. After about 75 seconds alone, the show returns.

## The machine ([`tools/sugata_core.h`](tools/sugata_core.h))

- **No angle, no root, no trig.** The platform's turn is a heading pair (P : Q), with unit (c, s) / d:

  ```
  c = Q² − P²,  s = 2PQ,  d = P² + Q²      (c² + s² = d² exactly)
  ```

- **The gap.** With the turn fixed, legs 2 and 3 minus leg 1 are linear in the platform's place w. So w = (Nx, Ny) / Den: whole numbers over whole numbers. Leg 1 then asks |w|² = ρ₁. Cleared of fractions, its gap

  ```
  F(P, Q) = Nx² + Ny² − ρ₁ · Den²
  ```

  is a whole number of degree 12 in (P, Q). The chip reads only its **sign**, with whole numbers up to 255 bits (sign and size, eight 32-bit limbs).
- **The walk.** Every pose is a heading where F changes sign. The chip walks the heading circle: 256 headings, the boundary of the square |P|, |Q| ≤ 64, half way round.
- **The rate slot.** Two poses closer together than a step would cancel, so F is carried as a reading (value, rate):
  - The heading is seeded with a rate along the walk, and every product is a mix, `(v₁, r₁)(v₂, r₂) = (v₁v₂, r₁v₂ + v₁r₂)`.
  - Where F keeps its sign but its rate turns toward zero and back, there is a dip.
  - The chip closes in on where the rate changes sign and reads F there. If it crossed, that is two poses (Rolle).
- **Mediants.** Each sign change is closed in on by mediants: between (P₁ : Q₁) and (P₂ : Q₂) lies (P₁+P₂ : Q₁+Q₂). The place is read off Nx/Den, Ny/Den to 1/256 unit.
- **Following a pose** as the legs move means taking the nearest pose by corner distance, in whole numbers. A step of more than 150 units means the followed pose ended at a singularity.

## Checked

| check | how | result |
|---|---|---|
| gap signs vs Python's whole numbers | `tools/check_kernel.py`, random legs and headings up to 2¹⁵ | 5,000 of 5,000 agree |
| sizes | `tools/sizes.py`; the desk build counts any product past 255 bits | largest product 241 bits; 0 overflows over the whole map |
| boot checks: pose counts at 8 settings | `tools/expected.py`, plain walks of 4,096 and 8,192 headings in Python (they agree) | the chip: agree 8 of 8 |
| joint space, 50 × 50 settings | the chip's walk vs a plain walk 16 times finer | 2,498 of 2,500 the same; odd counts: 0 |
| the rate slot earns its place | without it, a plain 2,048-heading walk misses a line of close pairs right across the map | the 256-heading reading walk has no such line |
| the tour | desk twin | pose 2 → pose 5, no singularity, nearest other pose 513. Tour 2 meets a singularity at step 27 |
| emulated chip vs desk twin | Espressif QEMU, `-DFRAMES=1200` | glass identical on 1,200 of 1,200 frames |
| planted fault (rate slot ignored: dips never looked into) | desk twin | caught: boot checks agree 6 of 8 |
| board build | arduino-cli, esp32 core 4.0.0 | 345,339 B flash, 25,360 B globals |
| emulated cost | QEMU cycle counter | 13.1 M cycles a frame average (one tour step and two map settings: about 800 gap readings). About 80 ms at 160 MHz, if the board runs as the emulator counts |

**Not run:** on a real ESP32-C3. The frame time on the board prints on the Serial Monitor (115200). If it is slow, `MAP_PER_FRAME` (default 2) trades how fast the map paints against how smoothly the robot moves.


**On the board: the lag fix (30 Nov).** The first board run lagged every couple of seconds and then froze. Following James's Hiccup tools, the board build now:
- sets `Serial.setTxTimeoutMs(0)` and prints its report only when the port has room, so a USB print never waits on a host that isn't reading;
- never returns from `loop()`. It feeds the loop watchdog itself and rests one tick a second, so the core's pause between passes on a single-core chip never comes.

The emulated and desk builds are unchanged, so their checks above still hold.

## Tiers

- **FORCED:** every sign change is a pose. Between two headings where a whole-number polynomial has opposite signs, it is zero. Each count is even, since F has the same sign at (P : Q) and (−P : −Q).
- **FORCED:** a dip that crosses is two poses.
- **EMPIRICAL:** the walk's resolution.
  - Two dips inside one step, or a pose where F only touches zero, are not seen.
  - Over joint space the walk agrees with one 16 times finer on 2,498 of 2,500 settings. In two of the five differences found at 100 × 100, the finer plain walk was the one that missed a pair.
- **EMPIRICAL:** some poses are drawn **loose**. Near a turn where Den and the N's are both nearly zero, the place swings fast with the heading. Seven mediants then leave the drawn platform off its legs.
  - The chip checks every drawn pose's legs in whole numbers (|length² − ρ| at the drawn corners) and draws a loose one dashed red, with a count.
  - None came up in the tour.
- **STIPULATED:** the robot is Wenger and Chablat's 3-RPR, the one Zein, Wenger and Chablat use for their joint-space slices (A₂ = (15.91, 0), A₃ = (0, 10), platform sides 17.04, 16.54, 20.84), scaled by 16 to half-pixels and rounded.
  - Leg 1 = 240 is their slice L₁ = 14.98 at this scale, so the map is the same slice as their figure (arXiv 0707.1193, Fig. 2).
  - The tour circle (centre (221, 125), radius 45) was found on the desk (`tools/track2.c`).

## How it was found

1. **The first map had a thin line across it** where the count dropped by two. Two poses there sit half a degree apart in turn, but far apart in place.
   - A finer walk only thinned the line.
   - Carrying the gap as a reading cleared it. The rate slot sees the dip that the value alone steps over.
2. **A finer walk with readings looked better still, and was wrong.** Its deep mediants grew the heading pairs past what 255 bits hold, so its extra poses were overflow.
   - The fix is a guard at 2¹⁵ on both closing loops, a size check in Python, and an overflow counter in the desk build.
   - The check caught my own guessed boot-check values too. Three of eight were wrong until `expected.py` computed them.
3. **Following by turn alone hopped between poses.** Distinct poses can share a turn and differ in place, so the nearest turn is not the same pose. Corner distance, whole place and turn together, followed it.
4. **Two's complement wasted the chip's time.** A 256-bit two's-complement product multiplies sign-extension limbs that are mostly 0xFFFFFFFF. Sign and size, with live limb counts, halved the emulated cost (33 M → 16 M cycles a frame) with an identical map.

## Files

- `sugata/sugata.ino`: assembled by `tools/assemble.py` from `head.txt`, `panel.txt`, `font.txt`, `sugata_core.h` and `body.txt`.
- `tools/sugata_core.h`: the machine.
- `tools/probe.c`: signs on demand, and root-count maps.
- `tools/track2.c`: following a pose round a loop; how the tour was chosen.
- `tools/extent.c`: the drawing's scale.
- `tools/expected.py`, `tools/sizes.py`, `tools/check_kernel.py`, `tools/check_map.py`, `tools/check_sugata.sh`: the checks (`desk` for the desk steps only).
- `pics/`: frames from the desk twin, whose glass equals the emulated chip's frame for frame.
