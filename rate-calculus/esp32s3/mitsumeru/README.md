# MITSUMERU (見つめる, to gaze): a head that turns to look at you

A small head on a servo, with two laser "eyes" and a radar "ear", plus an optional voice:
- It sweeps the room slowly.
- When the radar hears someone, it searches until an eye sees a body at the radar's distance.
- Then it turns toward whichever eye sees you and keeps you between them as you walk. It chirps when it first sees you, and blips while it watches, higher when you're nearer.

This builds on [KEHAI step 1](../kehai): do that one first, so the radar is already wired and known to work.

## The idea, in the frame

- **The head's angle is a reading (value, rate).**
  - Each latch (one fresh pair of eye readings, about 30 a second), the rate comes from what the eyes say, and the value adds the rate.
  - When both eyes see you, the rate keeps three quarters of itself, so the head coasts on toward the middle instead of stopping at the edge.
- **Two witnesses, one bound.** An eye's reading counts as "you" only if the radar hears someone **and** the eye's distance is inside the radar's own bound: its distance, give or take one radar gate (75 cm). A chair, a wall or a cat at the wrong distance doesn't count.
- **The sweep** is a Minsky pair, two carried shears that are each their own undoing, so the sweep never drifts off to one side.

The rule (`tools/gaze.h`) was run against a simulated room on the desk before any board code existed: a person walking 80° across, at 0.8 to 1.4 m, with a wall behind. **Measured:**
- It found them within 200 latches.
- It followed within 10° on 1,675 of 1,799 latches, and never strayed more than 11°.
- It never sat on an end stop, and swept again when they left.

**The planted fault**, the head turning away from the nearer eye, fails all of that, as it must.

## Extra things you'll need

- **A breadboard.** A board of little sockets joined in rows, so several wires can meet at one point. The two eyes share four of the S3's pins, so their wires meet in a row on the breadboard, with one wire from that row to the S3.
- **Jumper wires:** male-to-female (a pin at one end, a socket at the other) as well as female-to-female.
- **Something to mount the eyes on:** a strip of stiff card about 6 × 2 cm, and double-sided tape, Blu Tack or hot glue.
- **A good USB power source:** a computer port that gives full power, or a phone charger with a data cable. The servo pulls a lot of current when it starts moving.

## Step 1: get the library

Arduino IDE → **Sketch → Include Library → Manage Libraries…**, then search **VL53L0X** and install the one **by Pololu**. The sketch uses it only to wake the eyes and give one a new address; it reads them itself, without waiting.

## Step 2: build the head

1. **Find the servo's arm.** The bag the SG90 came in holds small white plastic arms (horns). Pick the straight one with two ends.
2. **Peel the eyes.** Each VL53L0X board has a tiny black part with two little windows; that's the laser and its catcher. Many come with a thin yellow or orange film over it. **Peel it off**, or the eye sees only the film.
3. **Mount the eyes on the card.** Tape the card across the servo arm. Stick one eye at each end, facing forward, each turned about 15° outward, so they make a shallow V that opens toward the room.
   - "Left" means the head's left, as if you were standing behind it looking where it looks.
   - Write L and R on the card.
4. **Don't fix the arm to the servo yet.** That comes in step 4, after the servo has found its middle.

## Step 3: wire it (USB unplugged)

**First, the breadboard rows.** Put a wire from each S3 pin to its own breadboard row:

| S3 pin | breadboard row |
|---|---|
| `5V` | row A, the 5 V row |
| `3V3` | row B, the 3.3 V row |
| `GND` | row C, the ground row |
| `8` | row D, the data line (SDA) for both eyes |
| `9` | row E, the clock line (SCL) for both eyes |

**Then each part:**

| part | its pin | goes to |
|---|---|---|
| radar LD2410B | VCC | row A (5 V) |
| | GND | row C |
| | TX | S3 pin 18 |
| | RX | S3 pin 17 |
| left eye (VL53L0X) | VIN | row B (3.3 V) |
| | GND | row C |
| | SDA | row D |
| | SCL | row E |
| | XSHUT | S3 pin 5 |
| right eye (VL53L0X) | VIN | row B (3.3 V) |
| | GND | row C |
| | SDA | row D |
| | SCL | row E |
| | XSHUT | S3 pin 6 |
| servo SG90 | brown wire | row C (ground) |
| | red wire | row A (5 V) |
| | orange wire | S3 pin 7 (the signal: where to point) |
| amp XC4448 (optional) | its power pins: + / VCC / 5V | row A |
| | its power ground: − / GND | row C |
| | its left input: L (or LIN) | S3 pin 15 |
| | its input ground: G (beside L and R) | row C |
| | its left output pair: L+ and L− | the speaker's two wires (either way round) |

**Why XSHUT?** Both eyes arrive answering to the same address on the shared wires. The sketch keeps the right eye asleep through its XSHUT pin, gives the left eye a new address, then wakes the right one.

**The eye's GPIO1 pin** stays unconnected.

## Step 4: upload, then fit the arm

1. Open `mitsumeru_1/mitsumeru_1.ino`. Use the board settings from KEHAI: **ESP32S3 Dev Module**, **USB CDC On Boot: Enabled**, the port marked **USB**.
2. Upload. For its **first 3 seconds** after starting, the servo holds its middle. Watch which way the shaft settles.
3. Unplug. Push the arm onto the servo's shaft **pointing straight ahead**, with the eyes facing the room, and fix it with the small screw from the bag.
4. Plug in again.

## Step 5: watch it work

Open the Serial Monitor at **115200**:

```
TRACK  head  96.25 deg | eyes L 1012 R 1180 mm | radar 1 at  105 cm | frames 3120 bad 0 | eyes both
```

| piece | means |
|---|---|
| `SWEEP` / `SEARCH` / `TRACK` | nobody there / the radar hears someone the eyes can't see yet / an eye sees you |
| `head 96.25 deg` | where it points: 90 is straight ahead, more is to its left |
| `eyes L ... R ... mm` | each eye's distance (8190 means it sees nothing in reach) |
| `radar 1 at 105 cm` | the radar's state (0 nobody, 1 moving, 2 still, 3 both) and distance |
| `eyes both` | both eyes answered at start-up |

**The LED:** blue while it sweeps, amber while it searches, green while it watches you.

**Try it:**
1. **Stand about a metre in front of it, a little to one side.** It should search, find you (with a chirp), turn to face you, and blip.
2. **Walk slowly across in front of it.** The head should follow.
3. **Walk out of the room.** It goes back to sweeping.

Its eyes reach only about 1 to 2 metres, so beyond that it hears you but can't see you, and keeps searching.

**Prove the check (one minute):** remove the `//` before `#define GAZE_PLANT` at the top and upload. Now the head should turn **away** from you. Put the `//` back.

## If something's wrong

| you see | try |
|---|---|
| it turns **away** from you (without the plant) | the eyes are swapped: swap the wires on pins 5 and 6, or swap the eyes on the card |
| `eyes NONE` | check rows B, C, D and E and the XSHUT wires; make sure both VINs are on 3.3 V |
| `LEFT ONLY` or `RIGHT ONLY` | the other eye's wires, especially its XSHUT |
| eyes read 8190 all the time | the protective film is still on, or the eye faces the card |
| the board restarts when the servo moves | not enough power: try a stronger USB port or charger, or a shorter cable |
| servo buzzes at one end | it's against its stop: check the arm went on pointing ahead in step 4 |
| it's too loud or too quiet | change `#define VOLUME 12` (up to 128); `#define QUIET` turns the voice off |
| `radar 0` always | go back to KEHAI step 1 and check the radar there |

## What was checked before you build

- **On the desk** (`tools/gaze_test.c`): the gaze rule against a simulated room, with the figures above. The planted sign flip fails the same test.
- **The radar reader** is KEHAI 1's, which reads real logged frames and refuses planted damage.
- **Compiled** for the ESP32-S3 (arduino-cli, esp32 core 4.0.0, Pololu VL53L0X 1.3.1): 353,007 B flash.
- **Not run:** on real parts. The eyes' real field of view, how fast the servo moves, and how the radar behaves in your room are what the board will tell us. Your Serial Monitor lines are the next data.

**An honest note on "bare metal":** the eyes' start-up uses Pololu's library, because the VL53L0X needs dozens of tuning writes before it ranges. Once your eyes are reading, that start-up can be replaced with our own, checked against the library's on your board.

## Files

- `mitsumeru_1/mitsumeru_1.ino`: the sketch, one file. It is assembled by `tools/assemble.py` from `tools/gaze.h` (the rule) and `tools/body.txt`.
- `tools/gaze_test.c`: the desk test (`gcc -O2 tools/gaze_test.c -o gaze_test -lm && ./gaze_test`).
