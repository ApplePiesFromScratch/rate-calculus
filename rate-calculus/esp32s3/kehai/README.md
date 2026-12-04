# KEHAI (気配): building a human sensor, step by step

*Kehai* is the Japanese word for the sense that someone is there before you see them. That is what we are building: a sensor head that knows whether someone is in the room, whether they're moving or still, how far away they are, and later where they are and whether they are breathing.

This guide assumes you have never wired a microcontroller to a sensor. Every part is explained the first time it appears.

## The plan

| step | adds | what it can tell you |
|---|---|---|
| **1 (this guide)** | ESP32-S3 + LD2410B radar | someone here? moving or still? how far? coming closer or going away? |
| 2 | VL53L0X laser rangers (×2) | an exact distance in a narrow beam (mm), to check the radar against |
| 3 | an SG90 servo turning the lasers | a sweep of the room: a map of where things are, and what changed |
| 4 | PAM8403 amp + speaker | sound: a tone that follows distance, a soft pulse that follows breathing |
| 5 | a 2.0" screen (borrowed from a C3) | KIKU's idea on real sensors: every place the person could be, drawn as a set |
| 6 | the LD1115H and the second LD2410B | more witnesses: where they agree, the set shrinks; where they can't agree, something is wrong |

Each step is a working thing on its own, tested before the next is added.

## The parts, in plain words

| part | what it is | in this build |
|---|---|---|
| **ESP32-S3-DevKitC-1** | the brain: a small computer on a board, two cores, 240 MHz, Wi-Fi and Bluetooth. Its pins (the two rows of metal legs) each have a number printed beside them | runs everything |
| **ESP32 (WROOM-32) board** | an older, cheaper brain, also two cores | spare for now; later a second node (e.g. a display in another room) |
| **HLK-LD2410B** | a 24 GHz radar the size of a stamp. It sends radio waves and listens for the tiny changes a body makes, even breathing, so it can tell a still person from an empty chair. It reports over a serial wire, and it also has one OUT pin that goes high when someone is there | step 1 |
| **HLK-LD1115H** | another 24 GHz presence radar, wider and older. It reports in plain text (`mov` and `occ` lines) | step 6 |
| **VL53L0X (GY-530 / GY-VL53L0XV2)** | a laser rangefinder: an invisible 940 nm beam and a timer that counts how long the light takes to come back. Good to about a metre or two, in a narrow cone | steps 2 and 3 |
| **SG90 servo** | a small motor that turns to an angle you ask for, 0° to 180° | step 3 |
| **XC4448** | an audio amplifier (PAM8403 chip, 2 × 3 W). It makes a weak signal loud enough for a speaker | step 4 |
| **AS3006 speaker** | a small 1 W speaker | step 4 |
| **XC4609** | a boost converter: it turns a lower voltage into a higher one (3.5 to 35 V, adjustable). It's not needed for this build, but useful later for running from a battery | later |
| **716 motors** | tiny coreless motors, the kind in small drones. They need a transistor to drive them, never a pin directly | not in this build |

## Three rules that keep parts from burning out

1. **The ESP32's pins speak 3.3 volts. Never put 5 V on a numbered pin.** The 5 V pin is only for powering things.
   - The radar's data pins already speak 3.3 V, so they are safe to connect.
2. **Every part must share ground (GND).** Without a shared ground, signals have nothing to be measured against.
3. **Unplug the USB cable while you wire.** Check every wire against the table twice, then plug in.

## What you need besides the parts

- A **USB-C cable that carries data**, not a charge-only cable. If the computer doesn't see the board, try another cable first.
- **Jumper wires**, female-to-female (sockets at both ends). These push straight onto the pins of both boards.
- The Arduino IDE with the ESP32 boards installed. You already have this from the C3 builds.

## Step 1: the radar

### 1. Find the pins

**On the S3 board:** the labels are printed on the board beside each pin. Find these five:
- `5V` (on some boards `5V0`)
- `GND` (there are several; any one works)
- `17`, `18` and `4`

**On the LD2410B:** turn it over. The five pins are labelled `VCC`, `GND`, `TX`, `RX` and `OUT`. Go by the printed labels, not by the order.
- If the pins are very fine (1.27 mm apart, half the usual spacing), use the small cable that came with the radar.

### 2. Wire it (USB unplugged)

| LD2410B pin | goes to S3 pin | why |
|---|---|---|
| VCC | 5V | power for the radar (it needs 5 V) |
| GND | GND | the shared ground |
| TX | 18 | the radar **talks** on its TX, so the S3 **listens** on 18 |
| RX | 17 | the S3 talks on 17, the radar listens on RX (only used for settings) |
| OUT | 4 | high when someone is there: the second witness |

TX goes to the S3's listening pin and RX to its talking pin. They cross over: one side's mouth goes to the other side's ear.

### 3. Upload

1. Open `kehai_1/kehai_1.ino` in the Arduino IDE.
2. **Tools → Board → ESP32 Arduino → ESP32S3 Dev Module.**
3. **Tools → USB CDC On Boot → Enabled.**
4. Plug the cable into the S3's USB-C port marked **USB**. The board has two ports; the other is marked UART or COM.
5. **Tools → Port:** choose the new port that appeared.
6. Press **Upload**. If it says it can't connect:
   - hold the **BOOT** button on the board;
   - press and release **RST**;
   - release BOOT;
   - press Upload again.

### 4. Watch

Open **Tools → Serial Monitor** and set it to **115200**. You should see lines like:

```
MOVING move  143 cm ( 72)  -12 | still  150 cm ( 40)   +0 | frames 845 bad 0 | OUT 1 disagree 3
```

| piece | means |
|---|---|
| `MOVING` / `STILL` / `BOTH` / `NOBODY` | what the radar sees |
| `move 143 cm (72)` | the moving target is 143 cm away, strength 72 out of 100 |
| `-12` | the **rate**: 12 cm closer than last frame. Negative means coming closer, positive means moving away |
| `still 150 cm (40)` | a still target (someone sitting, breathing) at 150 cm |
| `frames 845 bad 0` | frames read whole and checked, and frames refused |
| `OUT 1 disagree 3` | the OUT pin's level, and how many frames the two witnesses disagreed |

**The board's LED:** dim blue nobody, green moving, amber still, white both.

### 5. Try it

1. **Leave the room for a minute.** It should settle to `NOBODY`. The radar takes a little while to let go.
2. **Walk toward it slowly.** Watch `move` fall and the rate go negative.
3. **Sit still in front of it.** It should go `STILL`, amber. It sees you breathing.
4. **Hold a book or a sheet of cardboard in front of it.** It still sees you. 24 GHz goes through thin non-metal things, which is why these radars can hide inside a case.

A small `disagree` count is normal: the OUT pin can lag a frame or two behind the serial frames when someone arrives or leaves. A count that climbs steadily means OUT isn't wired to pin 4, or isn't connected at all.

### 6. Prove the self-check works (two minutes)

The project rule is that every check gets a planted fault beside it. This one you do with your own hands:

1. Near the top of the sketch, remove the `//` in front of `#define KEHAI_PLANT`. This makes the sketch read the OUT pin upside down.
2. Upload. `disagree` should now climb on almost every line.
3. Put the `//` back and upload again. It should stay small.

That's how you know the counter can catch a real fault.

### If something's wrong

| you see | try |
|---|---|
| no port appears | a different USB cable (most likely a charge-only one); the other USB-C port |
| `frames 0` and nothing changes | TX and RX are swapped: swap the wires on 17 and 18. Check VCC is on 5V, not 3V3 |
| `bad` keeps climbing | a loose jumper on 18; push the wires on firmly |
| the LED stays dark | your board may be version 1.1, whose LED is on pin 38: change `#define PIN_LED 48` to `38` |
| always `NOBODY` | wait 30 s after power-up; check GND; turn the radar to face the room the other way round (it sees out of one face, its antenna face) |

## What was checked before you build

- **On the desk** (`tools/ear_test.c`):
  - The frame reader reads a real LD2410 frame (logged by a Home Assistant user) right, even when it starts listening mid-stream.
  - It reads 1,000 frames in a row right.
  - It refuses five kinds of planted damage (tail, head byte, length, state, check byte) and picks up the next good frame each time.
  - The distance reading's rate reads −25 for 280 → 255 cm.
- **Compiled** for the ESP32-S3 (arduino-cli, esp32 core 4.0.0): 317,581 B flash.
- **Not run:** on a real radar or a real S3. Your board is the first test, and your report on the Serial Monitor outranks everything above.

## Files

- `kehai_1/kehai_1.ino`: step 1.
- `tools/ear_test.c`: the desk test (`gcc -DDESK -x c tools/ear_test.c -o ear_test && ./ear_test`).
