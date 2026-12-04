# KIKU (聞く, listen): the glass is every place the robot could be

Arduino Uno R3 + Jaycar XC3728 1.3" SH1106 OLED (SPI: SCK D13, MOSI D11, CS D10, DC D9, RST D8) + KY-023 stick (VRx A0, VRy A1, SW D2).
Open `kiku/kiku.ino` in the Arduino IDE, choose "Arduino Uno" and upload. It's one file, no floats, and no library but the core.

![KIKU](pics/kiku.gif)

## What it shows

**The setup.** A room, three beacons on its walls (the crosses) and a dock (the dotted box). The beacons range the robot one at a time, as an ultrasound or visible-light positioning system would. Every range comes with its bound: the true distance is within E of the reading.

**The glass is the belief.** Every lit dot below the top line is a place the robot could be, given every range so far. There is no estimate and no covariance: the 896 bytes of the room are the whole answer.

1. **WHERE AM I? ANYWHERE.** The room is all lit.
2. **1 PING: A RING.** The first beacon's reading leaves a ring as wide as the bound.
3. **2 PINGS.** Two rings cross in two places.
4. **Then one place.** A third ping leaves one blob of about 20 dots.
5. **TO THE DOCK.** The robot drives itself, steering by the blob's middle. Each move shifts the set by the move asked for and widens it by one dot, the most a wheel can slip. Each ping cuts it back.
6. **DOCKED: ALL 25 IN.** It lights only when *every* place the robot could be is inside the dock: a guarantee, not an estimate.
7. **Picked up and moved.** It is put down somewhere else (the blinking cross is where it really is). The next ping fits no place at all, and the set is empty: **NO PLACE FITS: LOST**. An empty set proves something went past the bounds. It starts again from anywhere.

**Hands:**
- The stick drives the robot.
- Press: pick it up and put it somewhere else.
- After about 18 seconds alone, the show returns.

**Fixes:** `FLIP_X` and `FLIP_Y` if the stick runs the wrong way; `FLIP` if the picture is upside down.

## The rule

- **A ping** keeps exactly the dots whose distance fits the reading m (in quarter dots): `(m − E)² ≤ 16 d² ≤ (m + E)²`.
  - The squared distance d² is walked along each row as a reading (value, rate): `d² += rate; rate += 2`.
  - There is no root, and only the set's bounding box is walked.
- **A move** asked for (each axis −1, 0 or +1):
  - Shift the set by the move asked for, then widen it by one dot every way (the slip bound).
  - A move into a wall the set touches is refused, and the refusal is known to the set.
- **The sensor (the world side):** the beacon hears the robot's true distance in quarter dots, floored, plus noise inside ±(E − 1). So the true distance is always within E of the reading.

That is why the true place is in the set at every latch, by construction. The chip checks it anyway: if the true place is ever outside the set inside the bounds, the top line says `GUARANTEE BROKEN!`.

## Checked

| check | how | result |
|---|---|---|
| the guarantee | desk twin, 3,000 frames, 866 latches | the true place was in the set at every latch inside the bounds |
| moves by hand | same | all 8 ended in an empty set; each started again and docked |
| docked | same | 720 frames docked, with 15 to 35 places, all inside the dock |
| real AVR image vs desk twin | upstream simavr, SH1106 stream decoded | **3,000 of 3,000 frames byte-identical** |
| planted fault (bound claimed 2 quarter-dots tighter than the noise) | desk twin | caught: true place outside the set on 194 latches |
| build | avr-gcc, ArduinoCore-avr, -Os -flto | flash 6,694 B, RAM 1,247 B (the room is the 1,024-byte glass) |
| frame cost, unpaced, in simavr | timer cycles | driving 15.2 ms worst, docked 11.7 ms worst, against a 40 ms frame. The first ping over the whole lit room costs 116 ms, once per find |
| overlays leave the belief alone | the beacons, dock, ring and true place are XORed on, sent, and XORed off | the belief is never written by the drawing |

**Not run:** on a real Uno.

## Tiers

- **FORCED:** inside the bounds, the true place is in the set. Each cut keeps every place within the bound; each move keeps every place within one dot of the move asked for. Checked every latch.
- **FORCED:** an empty set proves a bound was broken. It does not say which one.
- **STIPULATED:** the bounds (E = 7 quarter dots; slip ≤ 1 dot a latch, about one latch in eight). A real system gets them by measuring its sensors and wheels.
- **UNPAID:** real ultrasound has echoes, which give readings past the bound. One echo empties the set here and forces a fresh start. A real system would keep the last few sets, or allow k readings out of n to be wrong.

## Files

- `kiku/kiku.ino`: assembled by `tools/assemble.py` from `head_kiku.txt` (the SH1106 and the letters) and `body_kiku.txt`.
- `tools/desk_uno.cpp`: the desk twin (the same file as MODOSU's).
- `tools/check_kiku.sh`: every step above.
- `pics/`: frames from the AVR image's own SPI stream in simavr.
