# MODOSU (戻す, put back): a break on two tables, run back

ESP32-C3 SuperMini + 2.0" ST7789 (320 × 240). Whole numbers only in the rule. The same rule file runs on the Uno R3 ([`uno/modosu`](../../uno/modosu)).

![MODOSU](pics/modosu.gif)

## What it shows

- **The setup.** Sixteen balls on two tables, stacked: green on top for whole numbers, blue below for 32-bit float. Same rack, same shot, same law.
- **The run.** The cue breaks the rack. Balls touch, scatter and keep going (the table is ideal: no friction, no pockets).
- **The run back.** Then both tables run back.
  - The whole-number rack lands in its rings **bit for bit**. Every value and every rate is the one it started with, and its fingerprint matches.
  - The float rack comes home after 1,000 latches, but not after 3,000. Its rounding is not its own undoing, and each touch magnifies what it lost.

The show plays itself: the same shot run back after 1,000 latches, then after 3,000. The panel shows the latch count, touches, the fingerprint of each table and the momentum books.

**Hands:**
- Stick: aim (left/right) and power (up/down).
- A: shoot. B: run back now. C: hold.
- Press: rack again. After 20 seconds alone, the show returns.

## The rule ([`tools/modosu_core.h`](tools/modosu_core.h), pasted word for word into both sketches)

Every ball is a reading: a value (x, y) and a rate slot (vx, vy) = how far it went last latch. One latch:

```
rate += push(values)      value += rate
```

- **The push between two balls** closer than a diameter is `f = (((D² − r²) >> 12) · dx) >> 20`, rounded to nearest.
  - D² − r² is how deep they are, as a difference of squares, so no root is taken.
  - The same whole number is given to one ball and taken from the other.
- **A cushion** pushes a ball back by `(depth · 9 + 64) >> 7`.
- **Why it runs back:** the push reads values only, never rates. That makes the latch its own undoing:

```
run back:   value −= rate;  rate = −rate        then the same forward latch walks the past
```

Out N latches, turn, N latches, turn: you are back at the start, bit for bit, for any N. There is no friction and no pocket, because both throw information away, and a rule that throws information away cannot be run back.

## Checked

| check | how | result |
|---|---|---|
| exact return, out and back | desk (`tools/proto.c`), shot (768, 16) | 1,000 / 3,000 / 8,000 / 24,000 latches: back bit for bit every time (731 touches in 24,000) |
| float32 return, same law | same | 16/16 home after 1,000; 10/16 after 1,500; 0/16 after 2,000, 3,000, 8,000 |
| float64 return (not on the chip; asked about) | desk | 16/16 through 3,000; 0/16 from 4,000. 29 more bits buy about 1,000 more latches |
| momentum books: Δ(Σ rate) = the cushion pushes, every latch | desk twin and chip | shut on every latch |
| the chip checks its own undoing at boot | 3,000 out and back | `EXACT (rack DD4C1CEC, at 3000 9DB32692, back DD4C1CEC)` |
| emulated chip vs desk twin | Espressif QEMU, `-DMOUTH_FIFO -DNULL_WIRE -DFRAMES=1420` | glass identical on 1,420 of 1,420 frames, float table included |
| ESP32-C3 vs Uno R3 | QEMU uart and simavr frames | at latch 3,000 both print **9DB32692** (whole numbers) and **6B85FCB6** (float); DD4C1CEC when home |
| planted fault BOOKS (one push given 1 more than taken) | desk twin | caught: books open on 206 latches. It still comes home exactly, since the push still reads values only |
| planted fault RATE (a drag that reads the rate) | desk twin | caught: boot check MISSED, 0 frames home |
| board build (DMA queue) | arduino-cli, esp32 core 4.0.0 | 341,599 B flash, 21,312 B globals |
| emulated world cost | QEMU cycle counter | 0.25 M cycles a frame on average (8 latches on both tables) |

**Not run:** on a real ESP32-C3. Frame times on the board will print on the Serial Monitor (115200).


**On the board: the lag fix (30 Nov).** The first board run lagged every couple of seconds and then froze. Following James's Hiccup tools, the board build now:
- sets `Serial.setTxTimeoutMs(0)` and prints its report only when the port has room, so a USB print never waits on a host that isn't reading;
- never returns from `loop()`. It feeds the loop watchdog itself and rests one tick a second, so the core's pause between passes on a single-core chip never comes.

The emulated and desk builds are unchanged, so their checks above still hold.

## Tiers

- **FORCED:**
  - The run back is exact. The latch is a bijection of whole numbers, since the push reads values only. Checked for every N tried.
  - Ball-on-ball pushes conserve momentum exactly: one whole number, given and taken.
- **EMPIRICAL:**
  - Total energy (motion plus the stores in squeezed pairs and cushions) stays within about ±10 % over 600 touches. It drifts about 8 % over 24,000 latches.
  - It is not exactly kept: the floor and the stepped push each trade a little. Momentum and reversibility are the claims. Energy is not.
- **EMPIRICAL:** stiffness (shift 20, cushion 9/128), units (2,048 to a dot), cue rate 768. Chosen by measuring energy and overlap on the desk.
- **UNPAID:** real balls have friction and real tables have pockets. Both throw information away, and this table has neither.

## How it was found

1. **Floor rounding heated the table.** The first pushes floored, and the kinetic energy crept up about 50 % in 3,000 latches. Rounding to nearest halved that. What it took was finer units: int32 values at 2,048 to a dot, with the push split into two shifts so it stays in 32 bits.
2. **The cushions were stiffer than the balls.** Matching them took the energy swing from ±30 % to ±10 %.
3. **The float table agrees across chips.** Before the run, I expected the AVR's and RISC-V's floats to disagree. They don't: the float fingerprint is the same on both boards. So the float table's failure is not noise or portability. It is that its rounding cannot be undone.

## Files

- `modosu/modosu.ino`: the sketch, assembled by `tools/assemble.py` from `head.txt`, `panel.txt`, `font.txt`, `modosu_core.h` and `body.txt`.
- `tools/modosu_core.h`: the rule (also pasted into the Uno sketch).
- `tools/proto.c`: out N and back; float32 beside it.
- `tools/energy.c`: the energy measurement behind the tiers.
- `tools/check_modosu.sh`: every step above (`desk` for the desk steps only).
- `tools/st7789_desk.cpp`: the desk twin's panel.
- `pics/`: frames from the desk twin, whose glass equals the emulated chip's frame for frame.
