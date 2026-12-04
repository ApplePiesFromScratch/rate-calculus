# MODOSU for the Uno R3: the same break, the same bits

Arduino Uno R3 + Jaycar XC3728 1.3" SH1106 OLED (SPI: SCK D13, MOSI D11, CS D10, DC D9, RST D8) + KY-023 stick (VRx A0, VRy A1, SW D2).
Open `modosu_uno/modosu_uno.ino` in the Arduino IDE, choose "Arduino Uno" and upload. It's one file, with no library but the core.

![MODOSU on the Uno](pics/modosu_uno.gif)

## What it shows

The rule is the ESP32-C3's [`modosu_core.h`](../../esp32c3/modosu/tools/modosu_core.h), word for word. The show:

1. **WHOLE NUMBERS.** The shot runs 3,000 latches out. The glass holds and prints `LATCH 3,000 / PRINT 9DB32692`, then runs back to the rack: `BACK, EXACTLY / DD4C1CEC`.
2. **FLOAT 32-BIT.** The same law in float, the same shot, 3,000 out and back. It holds at `FLOAT PRINT 6B85FCB6`, then comes home `0/16`.

Put it beside the ESP32-C3 running MODOSU. At latch 3,000 both glasses print the same two fingerprints: an 8-bit AVR at 16 MHz and a 32-bit RISC-V at 160 MHz, holding the same state bit for bit. The float table matches across the two as well; it just can't come home.

**Hands:**
- Stick left/right turns the aim; up/down sets the power.
- Press: shoot. Press again while it runs: run back. Press at home: rack again.
- After about 13 seconds alone, the show returns.

**Fixes:** `FLIP_X` and `FLIP_Y` if the stick runs the wrong way; `FLIP` if the picture is upside down.

## How it fits in 2 KB

- The two scenes share one 256-byte table through a union. The float scene converts the rack in place.
- The rack is kept (128 bytes) to measure the float homecoming.
- Balls are drawn 5 dots across inside their 6-dot size, so a racked triangle shows its gaps on a 1-bit glass.

## Checked

| check | how | result |
|---|---|---|
| real AVR image vs desk twin | upstream simavr, SH1106 stream decoded to frames | **1,900 of 1,900 frames byte-identical**, float scene included |
| fingerprints | desk twin log and the frames | whole: 9DB32692 at 3,000, DD4C1CEC home (exact 1, 16/16). Float: 6B85FCB6 at 3,000, 0/16 home |
| same as the C3 | QEMU uart of the C3 build | same three numbers |
| planted fault BOOKS | desk twin | caught (BOOKS! on the glass); still exactly home |
| planted fault RATE | desk twin | caught: `MISSED`, 1/16 home |
| build | avr-gcc, ArduinoCore-avr, -Os -flto | flash 12,344 B, RAM 1,612 B |
| frame cost, unpaced, in simavr | timer cycles | whole-number scene 19.7 ms median, 26.8 ms worst; float scene 32.0 ms median, 52.7 ms worst (some float frames run past the 33 ms pace) |

**Not run:** on a real Uno.

## Files

- `modosu_uno/modosu_uno.ino`: assembled by `tools/assemble.py` from `head_uno.txt`, the C3's `modosu_core.h` and font, and `body_uno.txt`.
- `tools/desk_uno.cpp`: the desk twin, which dumps every frame the sketch sends.
- `tools/check_modosu_uno.sh`: every step above.
- `pics/`: frames from the AVR image's own SPI stream in simavr.
