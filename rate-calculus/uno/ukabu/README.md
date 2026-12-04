# UKABU (浮かぶ, to float): the Earth, turning, under a clear cube

Arduino Uno R3 + Jaycar XC3728 1.3" SH1106 OLED (SPI: SCK D13, MOSI D11, CS D10, DC D9, RST D8). Nothing else: no stick, no buttons.
It uses the same wiring as the other Uno builds, so a stick can stay plugged in; it is simply not read.

![UKABU](pics/ukabu.gif)

## What it shows

The Earth, 55 dots across, turning in the middle of the glass, with:
- the sun fixed on its left, so the day side fades across the terminator into night;
- the sun's glint on the ocean;
- ice at the poles and on Greenland;
- clouds drifting over the ground (they slip against the spin);
- city lights on the night side, twinkling now and then;
- a thin glow of air on the day-side edge;
- a moon that passes behind the Earth, hidden, and in front, covering it.

The globe rises and falls a dot or two, slowly. Stars sit off to the sides, outside the cube.

## The cube

1. Upload `ukabu/ukabu.ino` (board "Arduino Uno").
2. Lay the 1.5 cm clear cube flat on the middle of the glass, over the globe. At this glass's dot spacing (0.23 mm), the cube covers about 65 dots, the whole height of the screen.
3. Dim the room. Look in from the side, at about 30° above the table: the globe shows inside the cube, lifted off the glass. It also shows in the side faces, reflected off the inside of the top face.
4. Try both ways up, and turn the cube 45° on the glass. A cube with a bevelled or frosted face looks different on each.

## How an 8-bit chip turns a lit globe about 31 times a second

It never takes an angle:
- **The globe's dots.** Every dot of the globe already knows which place on Earth it shows at spin 0 (`tools/make_tables.py`, run once on the desk). The **spin is a whole-number count** added to that place's longitude: one more place west every two frames.
- **The sunlight.** The sunlight on each dot never moves, because the sun doesn't. The Earth turns under the terminator, as it does.
- **The lookup.** The chip only adds, looks up and compares:
  - the land texel comes from two bit planes, with one row base for all three lookups;
  - the cloud bit comes from the same row;
  - a 4 × 4 ordered dither turns sunlight into dots.
- **The moon** rides a Minsky circle: two carried shears, `x −= y >> 6; y += x >> 6`. Each shear is its own undoing, so the orbit closes exactly and never drifts. A second, slower Minsky pair makes the globe rise and fall.

**The usual way, measured on the same simulated chip:** the same globe's places worked out per dot with float `sqrtf`, `asinf` and `atan2f` takes **1,364 ms a frame** (0.7 frames a second), and that's the arithmetic alone, with no drawing. UKABU draws the whole picture in **31 ms**, about 44 times faster.

## Checked

| check | how | result |
|---|---|---|
| real AVR image vs desk twin | upstream simavr, SH1106 stream decoded | **1,300 of 1,300 frames byte-identical** |
| tables checked at boot | CRC-32 over every table, against the one make_tables wrote | OK |
| planted fault: one bit of the land flipped (CRC left as it was) | desk twin | caught at boot; `TABLE!` on the glass |
| frame cost | simavr, unpaced | 31 ms (paced at 32 ms: about 31 frames a second) |
| the float-trig way, for comparison | simavr | 1,364 ms a frame, arithmetic only |
| build | avr-gcc, ArduinoCore-avr, -Os -flto | flash 23,898 B (tables 20,371 B), RAM 1,146 B |

**Not run:** on a real Uno, or under a real cube.

## Tiers

- **STIPULATED:** the look. Axis tipped 23° sideways and 20° toward you; sun up and to the left; globe radius 27 dots. The cloud cover (14 %) is smoothed noise from a fixed seed, not real weather. City lights are 182 large cities, placed to within a texel (1.4°).
- **EMPIRICAL:** the land comes from NOAA's GLOBE land mask (through the `global-land-mask` package), sampled at 256 × 128. About 35 % of texels read as land, against Earth's 29 %, because a texel counts as land when at least half its four samples are land.
- **UNPAID:** no seasons (the terminator doesn't tilt through the year), no real moon phases, no sea ice.

## Files

- `ukabu/ukabu.ino`: assembled by `tools/assemble.py` from `head_ukabu.txt`, `tables.h` and `body_ukabu.txt`.
- `tools/make_tables.py`: every table, made once on the desk (needs `pip install global-land-mask`).
- `tools/check_ukabu.sh`: every step above (`desk` for the desk steps only).
- `pics/`: frames from the AVR image's own SPI stream in simavr.
