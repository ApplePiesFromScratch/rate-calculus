# assemble.py  hamon_1/hamon_1.ino: one file to paste. The header, the rule (font.h and tank.h, word for word), the board's body.
# It runs the desk test first and writes the desk's fingerprints into the sketch, so the board can say "SAME as desk".
import os, re, subprocess
D = os.path.dirname(os.path.abspath(__file__)); H = os.path.join(D, "..", "hamon_1"); os.makedirs(H, exist_ok=True)
subprocess.run(["gcc", "-O2", "-o", os.path.join(D, "tank_test"), os.path.join(D, "tank_test.c"), "-lm"], check=True)
out = subprocess.run([os.path.join(D, "tank_test")], capture_output=True, text=True, cwd=D).stdout
fps = re.findall(r"picture (\d): far fp ([0-9A-F]{8})", out); flo = re.findall(r"picture \d: .*float (\d+) cells off", out); assert len(fps) == 5 and "ALL PASS" in out, out
head = '''// HAMON 1 (波紋, ripples): two ripple tanks on a 2.8" touch screen. ESP32-S3 + a "2.8 TFT LCD Shield" (Jaycar XC4630 and its kin).
// Left tank: whole numbers. Right tank: floats. Same picture, same physics on paper. Both scramble the picture into noise.
// Then time runs backwards. The whole-number tank walks home cell for cell, every time. The float tank cannot.
// Draw your own picture with a finger (if your shield's touch is found). Tap BOOT to move on; hold BOOT ~2 s for the next view
// (if the words read backwards or upside down, or the water is orange). Wiring and build steps: README.md.
// Arduino IDE: board "ESP32S3 Dev Module", USB CDC On Boot: Enabled, the port marked "USB". Serial Monitor 115200. No libraries needed.
// Screen tables and the ID-reading recipe come from MCUFRIEND_kbv by David Prentice (BSD-style licence): thank you.
//#define HAMON_PLANT   // planted fault: the spring also looks at the step before. Try it once: the whole tank no longer comes home.
// ---- includes and shapes first (the IDE writes prototypes above everything else)
#include <Arduino.h>
#include <stdint.h>
#include <string.h>
#include "soc/gpio_reg.h"
#include <Preferences.h>     // part of the ESP32 board package: remembers the screen type, view and touch calibration
typedef void (*ColumnFn)(int sx, uint16_t *out);   // something that paints one column of the screen
'''
font = open(os.path.join(D, "font.h")).read()
tank = open(os.path.join(D, "tank.h")).read().replace('#include "font.h"\n', '')
tank = tank.replace("#define HAMON_TANK_H\n", "#define HAMON_TANK_H\n" + font, 1)
desk = "\nstatic const uint32_t DESK_FP[NPIC] = {%s};   // the desk's fingerprints at the far end, written by assemble.py\n" % ", ".join("0x%sUL" % f for _, f in fps)
desk += "static const int32_t DESK_FLOAT_OFF[NPIC] = {%s};   // the desk's float tank, cells off at home\n" % ", ".join(flo)
body = open(os.path.join(D, "body.txt")).read()
open(os.path.join(H, "hamon_1.ino"), "w").write(head + tank + desk + body)
print("wrote hamon_1.ino; desk fingerprints", [f for _, f in fps])
