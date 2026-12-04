# Four demonstrations for the robotics faculty

Two ESP32-C3 boards and two Uno R3 boards, each showing in a minute something the usual tools make hard. Every one is whole-number arithmetic stepped a latch at a time, with no independent variable. Each one checks itself on the glass.

| board | sketch | in one line | for |
|---|---|---|---|
| ESP32-C3 + 2.0" ST7789 | [MODOSU](../esp32c3/modosu) | a 16-ball break run back to the rack, bit for bit; the float table beside it can't | Prof. Gourab Sen Gupta: robot soccer, dynamic collaborative environments, instrumentation |
| ESP32-C3 + 2.0" ST7789 | [SUGATA](../esp32c3/sugata) | every pose of a 3-RPR parallel robot, live; an assembly-mode change with no singularity | Dr Claire Flemmer: industrial robotics and automation, mechanical and aerospace engineering |
| Uno R3 + 1.3" SH1106 | [MODOSU (Uno)](../uno/modosu) | the same break on an 8-bit chip, with the same fingerprint as the C3 at every latch | the C3 and the Uno side by side |
| Uno R3 + 1.3" SH1106 | [KIKU](../uno/kiku) | the screen is every place the robot could be; it docks only when all of them are in the dock | Dr Moi Tin Chew: visible-light and ultrasound positioning, test and measurement |

All four play by themselves when left alone, so they can sit on a table and run.

## Wiring and upload

- **ESP32-C3 (both):**
  - Wiring: SCK 4, MOSI 6, RST 10, DC 5, CS 7, BL to 3V3. Stick VRx 0, VRy 1, press 2. Buttons A 3, B 20, C 21 (to ground).
  - Arduino IDE board settings: "ESP32C3 Dev Module", core 3.x, USB CDC On Boot: Enabled.
  - If colours or orientation are off, uncomment `RGB_ORDER`, `NO_INVERT` or `ROT180` at the top of the sketch.
- **Uno (both):**
  - Wiring: OLED SCK D13, MOSI D11, CS D10, DC D9, RST D8. Stick VRx A0, VRy A1, SW D2.
  - Board: "Arduino Uno".
  - If the picture is upside down, uncomment `FLIP`. If the stick runs the wrong way, uncomment `FLIP_X` or `FLIP_Y`.

Each sketch is one file. Paste it into the IDE and upload.

## The run of show (about five minutes)

### 1. MODOSU on the C3, then the Uno beside it (Gourab)

- **Say:** "Two tables, the same break. The top one is in whole numbers; the bottom one is 32-bit float. Watch them run back."
- **Point at:**
  - After 1,000 latches, both come home.
  - After 3,000: the top rack lands in its rings, **BACK, EXACTLY**; the bottom shows **0 OF 16 HOME**.
  - The PRINT line, the table's fingerprint, comes back to what it was.
- **Then the Uno.** It runs the same show. At LATCH 3,000 both screens print **9DB32692**, and when home both print **DD4C1CEC**. An 8-bit AVR and a 32-bit RISC-V, the same bits.
- **The point for a roboticist:** two robots with the same rule and the same inputs hold the same world, bit for bit, without sending it.
- **If they ask "what about double?"** 64-bit float holds the rack through 3,000 latches and loses it by 4,000. Each touch multiplies what was lost, so 29 more bits buy about a thousand more latches.
- **Let them:** aim with the stick, press A to shoot and B to run it back whenever they like. It comes home from anywhere.

### 2. SUGATA (Claire)

- **Say:** "A 3-RPR parallel robot. Set three leg lengths, and the platform can sit in up to six poses. The chip finds all of them, every frame, by reading signs."
- **Point at:**
  - The gold pose and the blue ghosts.
  - Joint space painting itself in on the right: blue 2, teal 4, gold 6. The sharp tip of the gold region is a cusp.
- **The tour:** the legs go once round that cusp. The banner reads **ANOTHER POSE**, with **NO SINGULARITY**.
  - Same three leg lengths, different pose, and it never met another pose on the way.
  - Then round again following a different pose: **SINGULARITY**.
- **If they ask how:**
  - The turn is a heading pair (P : Q), so there is no angle.
  - Only the sign of a whole number up to 255 bits is read, all round the turn. It's carried with its rate, so two poses closer together than a step still show.
  - The robot is Wenger and Chablat's, and the map is the same slice as their published figure.
- **Let them:** move the legs with the stick and press A to follow another pose. They can try to change pose without a singularity themselves.

### 3. KIKU (Moi Tin)

- **Say:** "Every lit dot is a place the robot could be. Nothing else is stored."
- **Point at:**
  - Anywhere. One ping: a ring. Two: two places. Three: one blob.
  - It drives to the dock, and **DOCKED** lights only when every place it could be is inside.
  - Then it's picked up and put down elsewhere. The next ping fits nowhere, and the set is empty: **NO PLACE FITS: LOST**. An empty set is a proof that a bound was broken.
- **Let them:** drive it with the stick, and press to pick it up and drop it anywhere.

## What has been run, and what has not

| | desk twin | emulated chip | real board |
|---|---|---|---|
| MODOSU C3 | yes | Espressif QEMU: glass equal on 1,420 of 1,420 frames | **not yet** |
| SUGATA | yes | Espressif QEMU: glass equal on 1,200 of 1,200 frames | **not yet** |
| MODOSU Uno | yes | simavr: SH1106 stream equal on 1,900 of 1,900 frames | **not yet** |
| KIKU | yes | simavr: SH1106 stream equal on 3,000 of 3,000 frames | **not yet** |

- **Planted faults:** every self-check has one beside it, and each was caught.
- **Board timing:** frame times on the real boards are not known until run. The C3 sketches print them on the Serial Monitor (115200).
- **SUGATA's speed:** the emulator counts about 13 M cycles a frame, so roughly 12 frames a second if the board runs as counted.

## Afterwards

[DEREIFIED_ROBOTICS.md](DEREIFIED_ROBOTICS.md) sets out, for each of the three fields, what the usual map takes for a thing, the relation underneath, and what these demonstrations use instead. That's the bridge to the math, the logic and the rigor behind them.
