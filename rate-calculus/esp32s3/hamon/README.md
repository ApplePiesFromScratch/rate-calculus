# HAMON (波紋, ripples): time runs back, in whole numbers

An ESP32-S3 drives a 2.8" parallel touch screen, the Uno shield sold as Jaycar XC4630 and under many other names (yours: panel *TP28017*). The screen shows two ripple tanks side by side:

- **Same picture, same rule on paper.** Both tanks scramble the picture into noise over 3,000 steps.
- **Then the S3 turns time around.**
  - The **whole-number** tank walks home **cell for cell: 0 of 9,600 cells off**, every picture, every time.
  - The **float** tank comes back as noise: **about 8,400 of 9,600 cells off**.
- **Draw your own picture** with a fingernail and it happens to yours too.

![a full cycle](hamon.gif)

| the picture | 600 steps out | 3,000 steps out | home |
|---|---|---|---|
| ![](hamon_show.png) | ![](hamon_out600.png) | ![](hamon_far.png) | ![](hamon_home.png) |

These are desk renders, made by the same `scene_column` code the board runs. Build steps for beginners: **[HAMON_STEP_BY_STEP.md](HAMON_STEP_BY_STEP.md)**.

## The rule

Each cell carries a reading: (h now, h before). There is one latch:

```
h_next = 2·h_now − h_before + push(h_now)
push(c) = (sum of 4 neighbours − 4c) >> 3  −  (64 · cube(c)) >> 8,   cube(c) = c³ / 4096²   (c fenced to ±4096 inside the push)
```

The push looks only at the present. So the way back is to **swap now and before and run the same latch**.

- **Whole numbers:** the rounding inside the push (the shifts) is a rule of the present value alone, so each step can be undone exactly. The latch is computed in wrapping 32-bit arithmetic, so it is a one-to-one map even if a value ever wrapped (none comes near).
- **Floats:** the same formula, but each float operation rounds by a rule that the reverse step cannot see. Undoing a step leaves a tiny remainder.
- **Why the floats fail on the way back:** the cubic term makes the water a little stiff, so tiny remainders grow as they travel. On the desk, a float tank turned back at 1,400 steps still comes home looking right (every cell within 256). Turned at 1,500–1,800 it starts to miss. Turned at 3,000, it misses almost everywhere.
- **What APART means:** the two tanks part ways long before that. By step 700, 87% of the screen differs by more than 256 between them, because their roundings differ. **Parting is not failing.** Both are honest tanks. Only one of them can retrace its own path.

## What was checked, and how

| Check | How | Result |
|---|---|---|
| Every built-in picture, out 3,000 and back | `tools/tank_test.c` (desk, the same `tank.h`) | whole: **0 cells off** ×5; float: 8454, 8402, 8218, 8275, 8322 cells off |
| A turn at any step comes home | turns at 1, 7, 1234 | 0 cells off each |
| The picture is really gone at the far end | likeness (correlation) with the picture | at most 0.13 for all five (`tank_test` passes under 0.30) |
| The water stays calm | 20,000 steps, the picture with the most ink | tallest wave 4,329; at the worst moment 1 cell beyond the drawn height |
| The show machine | a full cycle with no hands; a drawing turned early by a tap | every phase reached, home exact; far-end fingerprint = the one the board compares with |
| Touch calibration | a pretend panel turned four ways | worst miss 0 px |
| **The board's own driver** | `tools/bus_test.cpp` compiles `hamon_1.ino` word for word against a pretend panel that latches bytes on WR's rising edge, as the real one does | ID recognised for all 6 controller types, and a write-only bus says "unknown"; a frame lands in the panel memory with **0 of 76,800 pixels wrong**, for all 6 types × 7 views |
| Planted faults | `HAMON_PLANT` (the spring peeks at *before*), `HAMON_CAL_PLANT` (touch axes swapped), `BUS_PLANT` (pixel bytes swapped) | each makes its test **FAIL** |
| Compiles for the S3 | arduino-cli, `esp32:esp32:esp32s3:CDCOnBoot=cdc`, core 4.0.0 | 329,613 B flash; 235,680 B RAM (71%) |
| `tools/check_all.py` | the whole repo | 35 passed, 0 failed |

**Not yet run:**

- **Nothing here has run on your board or screen.** There is no S3 emulator in this workspace (QEMU here covers only the C3), so the Xtensa build has not been executed anywhere.
- The board compares itself with the desk instead. For each built-in picture that goes the full way out, it prints its fingerprint beside the desk's (C3C64CD2, CC5584F3, 75132566, A9AD0B8D, B9BBC63A) and says SAME or DIFFERENT. It also prints its float miss beside the desk's.
- Whether the S3's float unit rounds exactly as the desk does is an **open question**. The float part is compiled with fused multiply-add turned off. If it does round the same, the float numbers will match too.
- **Untested on hardware:** frame rate (estimated 15–25 per second; the board prints it), touch detection on this shield, and which view your panel needs.

## The screen driver

The sketch does not use a library. Each byte to the screen is written to the S3's GPIO registers directly:

- LCD_D0–D7 sit on GPIO 8–15, so a single write sets all eight data lines.
- One byte takes three register writes: data cleared with WR low, data set, WR high. The screen latches on that last edge.

**At start-up it reads the controller's ID, following MCUFRIEND_kbv's `readID` recipe.** These screens ship with different controllers from batch to batch. It recognises:

| Controller | IDs it answers to |
|---|---|
| ILI9341 | D3 → 93xx |
| ST7789 | 04 → 8552 |
| ILI9325 / ST7781 | 0 → 9325, 9328, 9331, 9335, 7783 |
| ILI9320 / SPFD5408 | 0 → 9320, 5408, 1505 |
| UC8230 | 0 → 8230 |
| HX8347-D/G/I | 0 → 4747, 7575, 9595, 6767 |

Some of these shields cannot be read back. If that happens, it shows **SCREEN TEST n OF 6** with each setup in turn, and you tap BOOT on the one you can read.

It always draws in the panel's own portrait order. The 16 **views** cover the rest in software:

- 4 turns (mirror and flip);
- red/blue swap;
- invert.

The views, the chosen controller and the touch calibration are kept in flash (Preferences).

**Touch** shares four of the screen's wires (two control lines, which need ADC pins, and two data lines). The sketch finds them by test:

- It drives one candidate data pin high, low, then high again, and watches each candidate ADC pin.
- A floating pin cannot follow all three, so only a real touch plate passes, and it must pass twice.
- Three crosses then fix scale, direction and which plate is which.

## Files

- `hamon_1/hamon_1.ino`: the one file to upload. It is made by `tools/assemble.py` from `tools/font.h` and `tools/tank.h` (the rule, word for word) plus `tools/body.txt` (the board). Assembling runs the desk test first and writes the desk's fingerprints into the sketch.
- `tools/tank_test.c`: the desk run. `./tank_test shots` writes the stills; `./tank_test gif` writes the frames.
- `tools/bus_test.cpp` and `tools/mock/`: the pretend panel.
- `tools/make_font.py`: our own 5×7 font, drawn as pictures.

## Credits

The controller init tables and the ID-reading recipe are from **MCUFRIEND_kbv** by David Prentice (BSD-style licence). Everything else here is ours.
