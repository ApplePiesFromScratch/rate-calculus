# MISERU (見せる, to show): the limit bench in pictures, on the ESP32-C3

The limit bench (`limit/`) runs live on the chip, with no words on the glass. There are seven machines. Each one runs in whole numbers beside the way it fails without them, and its checks are lit along the bottom of the screen.

![a round of the show](pics/miseru.gif)

![one frame of each machine](pics/miseru_sheet.png)

## Hardware

- ESP32-C3 SuperMini with a 2.0" ST7789 (320 × 240 across), wired as HITOMI, KEA and IRORI:
  - Panel: SCK 4, MOSI 6, RST 10, DC 5, CS 7, BL to 3V3.
  - Stick: VRx 0, VRy 1, press 2.
  - Buttons, to ground: A 3, B 20, C 21.
- Arduino IDE settings: **ESP32C3 Dev Module**, core 3.x, USB CDC On Boot: Enabled.
- One file: `miseru/miseru.ino`.
- Serial Monitor at 115200 shows two things:
  - At boot, the `CHECKS` line: the chip's own self-checks.
  - Every 200 frames, `MISERU REAL frame avg … us`.

## What is on the glass

| # | Machine | What you see | The lamps |
|---|---|---|---|
| 1 | **Flow** | The heated box of trades (no Navier–Stokes), 64 × 40 places, with warmth on a log scale. The ghost doubles the heater every 16 frames. When the next latch's products would pass the chip's 32-bit word, the box refuses: its frame and the heater bar turn coral. | Stuff, warmth, rate x and rate y, each booked exactly |
| 2 | **Back** | A membrane run 300 steps out and 300 back, exact on the left and its float twin on the right. At the end each panel shows what it left behind: the exact one is empty; the float's leftovers are shown scaled up. | Exact home in every cell; float home in every cell (coral: it isn't) |
| 3 | **Turn** | A 52 × 52 picture turned 25 times (about once round) and back. Left: three shears, which keep every dot. Right: rounding, which loses dots every turn. The bars count the dots kept. | Shears: no collisions and every dot home; rounding: every dot kept (coral) |
| 4 | **Digits** | The square root of 2 by averaging, in big whole numbers. Each step doubles the sure digits, up to 3,840 of them, drawn dark to light for 0 to 9. Beneath them, a float's digits: orange where right, coral where wrong after the 8th. | p² − 2q² = 1 at every step; the earlier sure digits unchanged |
| 5 | **Carry** | 1/10 of a pulse a tick, 65,536 ticks a frame. The blue line is the carry's exact pulse count each frame. Orange marks where the float accumulator's count differs: under, then over by a quarter, then nothing at all once its sum stops growing (after about 21 million ticks). The coral bar is misfires, on a log scale. | Carry books d·count + carry = n·ticks; float misfires (coral) |
| 6 | **Flux** | 48 patterns served by the useful pattern's clauses. The bars are the served count, the strip under them is each pattern's load, and a flash marks a reconfiguration (white) or a refusal (coral). The field is drained at the halfway point. Dues are rebased, the evolved method, and checked against a plain run. | Books; front never moved back; rebased run == plain run |
| 7 | **Design** | An alphabet designed for an 80 × 40 RINGS picture by version 4 (passes, an index, merges in place). The target is top left. Underneath it, the letters, each its own colour, multiply during refinement and fall away during squeezing. Then the rows are played by the table, top right, with any wrong cell in coral. | Under 1,024 letters; every cell reproduced |

**The strip:**
- Seven squares say which machine is on.
- A coral square beside them means a fault is planted.
- A white square means the machine is held.
- The lamps sit at the right: green means held, coral means open, dim means waiting.

**The ghost** runs the show: the seven machines in turn, then Flow and Design again with their faults planted. Flow's plant sets warmth instead of trading it, so the warmth lamp opens. Design's plant squeezes letters without testing them, so the played picture goes coral. Then the round starts again, drawing exactly the same frames.

**Hands:**

| Control | What it does |
|---|---|
| A | Next machine |
| B | Plant a fault (Flow and Design) |
| C | Hold this machine |
| Stick left/right | Heater power (Flow) or heading (Turn, before it starts) |
| Stick press | Restart this machine |

## What the chip checks on itself at boot

Before the show, the chip runs four reference runs and prints them on one line. `tools/expected.py` computes the same line from the repo's Python library and JavaScript bench:

| Check | Reference | Result |
|---|---|---|
| Flow box, 64 × 40, heater 3,000, 300 latches | Python `ratecalc.Box` | fingerprint `872928997` |
| The guide's four-pattern flux run, 2,000 latches, drained at 1,000 | Python `ratecalc.Flux` | 932/213/0/2, 135/84/0/3, 163/84/9/57, 319/70/0/14, field 1 |
| Design version 4, RINGS 80 × 40 | `limit/engines.js` | 213 → 47 letters, 2,785 entries, 3,200 / 3,200 cells; planted: 1,595 |
| √2 at averaging step 6 | Python `isqrt` | p² − 2q² = 1, and its first 40 digits are the true ones |

## What was run

`bash tools/check_miseru.sh` runs every step. `bash tools/check_miseru.sh desk` runs steps 1–3, which is what `tools/check_all.py` runs.

1. **References**, computed live from the Python library and the JavaScript bench.
2. **The desk twin** (`tools/st7789_desk.cpp`). It decodes the sketch's own panel commands into a 320 × 240 picture. The chip's checks equal the references, and the panel equals the picture on every frame.
3. **A planted fault:** the mouth rounding halves away from zero. The checks catch it.
4. **The board build:** flash 361,681 bytes; globals 205,936 bytes, leaving 121,744 bytes.
5. **The emulated chip** (Espressif QEMU, esp32c3, 3,100 frames: a whole round, both plants, and the start of the next round). The chip's checks equal the references. 6,036 stack words were never touched, and 92,108 bytes of heap were left.
6. **Chip == desk:** the glass is identical on all 3,100 frames.

Also run: the address and undefined-behaviour sanitizers over the same 3,100 frames found nothing.

**Work per frame**, by the emulator's count at 160 MHz:

| Machine | Average | Worst |
|---|---|---|
| Flow | 30.4 ms | 36.1 ms |
| Back | 39.0 ms | 50.9 ms |
| Turn | 8.8 ms | 20.8 ms |
| Digits | 10.1 ms | 44.2 ms |
| Carry | 70.0 ms | 70.9 ms |
| Flux | 7.8 ms | 67.9 ms |
| Design | 18.5 ms | 51.4 ms |

The panel's wire takes about 31 ms a frame at 40 MHz. On the board, drawing overlaps the wire, so most machines should run close to 30 frames a second, and Carry near 14. That is QEMU's instruction count, not real cycles. The board prints its real frame times.

## Found on the way

- **Version 4's merge could list an entry twice.** An entry that already held letter a was pushed onto a's list again when b merged into a. Fixed in `limit/engines.js` as well; version 4 still equals version 3 at every size tried.
- **List nodes ran out on the chip.** Copying b's list onto a's on every merge filled the pool partway through the squeeze. After that, entries were missing from their lists and wrong merges passed: 33 letters and 1,845 of 3,200 cells. The fix moves the nodes across instead of copying them, so the pool never grows. With it, the chip's numbers equal JavaScript's exactly.
- **Removed slots fill an open-addressing table.** Once more than a quarter of its slots are removed, the table is rebuilt from the live entries.
- **Repeated lattice turns scramble a picture**, though they lose no dot and come home exactly. After 120 turns the exact picture was unreadable halfway through, so the show turns 25 times, about once round.
- **The limit page drew the flow box upside down.** In `ratecalc/flow.py` the floor is y = H − 1 and the vent is y = 0. Fixed.

## Not run

- The real board. Its colours, the buttons and stick, and the real frame times have not been seen.
- A float on this chip is software, with no FPU, and the emulator counts its cost. Its results equal the desk's on every frame, because both follow IEEE single precision with no fused multiply-add.
