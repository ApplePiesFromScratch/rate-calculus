# assemble.py  mitsumeru_1/mitsumeru_1.ino: one file to paste. The header, the rule (gaze.h, word for word), the board's body.
import os
D = os.path.dirname(os.path.abspath(__file__)); H = os.path.join(D, "..", "mitsumeru_1")
head = '''// MITSUMERU 1 (見つめる, to gaze): a head that turns to look at you. ESP32-S3-DevKitC-1.
// Parts: an HLK-LD2410B radar (is someone there, and how far), two VL53L0X laser rangers on an SG90 servo's arm (the eyes),
// and, if you like, an XC4448 amplifier with a small speaker (its voice).
// The radar hears someone; the head sweeps until an eye sees a body at the radar's distance; then it turns toward whichever eye
// sees you, and keeps you between them. It chirps when it first sees you, and blips while it watches, higher when you're nearer.
// The rule (gaze.h, below) is whole numbers only, and was run against a simulated room on the desk before this file existed.
// Wiring and build steps: README.md (KEHAI step-by-step style). Library: "VL53L0X" by Pololu (Sketch > Include Library > Manage Libraries).
// Arduino IDE: board "ESP32S3 Dev Module", USB CDC On Boot: Enabled, the port marked "USB". Serial Monitor 115200.
//#define GAZE_PLANT   // planted fault: the head turns AWAY from the nearer eye. Try it once: it should flee you, not follow.
// ---- includes and shapes first (the IDE writes prototypes above everything else)
#include <Arduino.h>
#include <Wire.h>
#include <VL53L0X.h>   // Pololu's library (Library Manager: "VL53L0X" by Pololu): used to wake the eyes and set an address
#include <stdint.h>
typedef struct { uint8_t state, move_e, still_e; uint16_t move_cm, still_cm, detect_cm; } Sight;   // what one radar frame says
typedef struct { uint8_t buf[64]; uint8_t n; uint16_t need; uint32_t good, bad; } Ear;                 // the radar frame reader
typedef struct { uint16_t hz, latches; } Note;                                                          // one note of the voice
'''
gaze = open(os.path.join(D, "gaze.h")).read()
body = open(os.path.join(D, "body.txt")).read()
open(os.path.join(H, "mitsumeru_1.ino"), "w").write(head + gaze + "\n" + body)
