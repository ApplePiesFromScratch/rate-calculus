// MITSUMERU 1 (見つめる, to gaze): a head that turns to look at you. ESP32-S3-DevKitC-1.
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
// gaze.h  MITSUMERU's rule: where should the head turn? Whole numbers only; the same file on the desk and on the S3.
// The head's angle is a reading (value, rate), in quarter degrees (360 = straight ahead, 0 = 90 deg right, 720 = 90 deg left).
// Two laser eyes on the head, each turned 15 deg out: the left eye looks left of where the head points, the right eye right.
// Each eye sees a 25 deg cone, so their views overlap only a little in the middle: an eye alone seeing you means you're on its side.
// Each eye's reading counts as "you" only if the radar agrees: someone is there, and the eye's distance is inside the radar's
// bound (its distance, give or take one radar gate, 75 cm). Two witnesses, one bound.
// One latch:
//   - both eyes see you:  rate = (right - left) / 32 + 3/4 of the rate it had, held to +-6: it turns toward the nearer eye, and
//                         coasts on from the turn that brought it here, so it settles toward the middle of both eyes' view
//   - one eye sees you:   rate = +-6 toward that eye
//   - neither eye sees you: the sweep (a Minsky pair: two carried shears, each its own undoing; the sweep never drifts), which
//     looks for you when the radar hears someone the eyes can't see, and idles round the room when nobody is there
//   value += rate, held inside the servo's safe range.
#ifndef GAZE_H
#define GAZE_H
#include <stdint.h>
#ifndef GAZE_TYPES
#define GAZE_TYPES
typedef struct { int32_t value, rate; int32_t sx, sy; uint8_t mode; uint32_t seen_latches; } Gaze;   // mode: 0 sweep (nobody), 1 search (heard, not seen), 2 track
#endif
#define GAZE_MID 360
#define GAZE_MIN 80                                            // 20 deg: keep off the servo's end stops
#define GAZE_MAX 640                                           // 160 deg
#define GAZE_STEP 6                                            // the most it turns in a latch: 1.5 deg
#define RADAR_GATE_MM 750
static void gaze_begin(Gaze *g) { g->value = GAZE_MID; g->rate = 0; g->sx = 0; g->sy = 240 * 64; g->mode = 0; g->seen_latches = 0; }
static int32_t gaze_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
// is this eye's reading you? (the radar's state and distance are the other witness)
static int gaze_you(uint16_t eye_mm, uint8_t radar_state, uint16_t radar_cm) {
  if (!radar_state || eye_mm == 0 || eye_mm >= 2000) return 0;  // nobody heard, or the eye sees nothing it can range
  int32_t r = (int32_t)radar_cm * 10, d = (int32_t)eye_mm - r; if (d < 0) d = -d;
  return d <= RADAR_GATE_MM; }
#ifdef GAZE_PLANT
#define GAZE_SIGN (-1)                                         // planted fault (bench only): the head turns away from the nearer eye
#else
#define GAZE_SIGN 1
#endif
static void gaze_latch(Gaze *g, uint16_t left_mm, uint16_t right_mm, uint8_t radar_state, uint16_t radar_cm) {
  int l = gaze_you(left_mm, radar_state, radar_cm), r = gaze_you(right_mm, radar_state, radar_cm);
  if (l && r) { g->mode = 2; g->rate = gaze_clamp(GAZE_SIGN * ((int32_t)right_mm - (int32_t)left_mm) / 32 + g->rate * 3 / 4, -GAZE_STEP, GAZE_STEP); }
  else if (l) { g->mode = 2; g->rate = GAZE_SIGN * GAZE_STEP; }    // only the left eye: turn left (the angle grows to the left)
  else if (r) { g->mode = 2; g->rate = -GAZE_SIGN * GAZE_STEP; }
  else {                                                       // the sweep: the Minsky pair sets where to look; the head walks there
    g->mode = radar_state ? 1 : 0; g->sx -= g->sy >> 5; g->sy += g->sx >> 5;   // about 200 latches round: ~7 s at the eyes' 30 a second
    int32_t want = GAZE_MID + (g->sx >> 6), d = want - g->value; g->rate = gaze_clamp(d, -8, 8); }
  if (g->mode == 2) g->seen_latches++; else g->seen_latches = 0;
  g->value = gaze_clamp(g->value + g->rate, GAZE_MIN, GAZE_MAX); }
static uint32_t gaze_servo_us(const Gaze *g) { return 500 + (uint32_t)g->value * 2000 / 720; }   // 0 deg 500 us .. 180 deg 2500 us
#endif

// ================================================================ the board
#define PIN_RADAR_RX 18
#define PIN_RADAR_TX 17
#define PIN_SDA 8
#define PIN_SCL 9
#define PIN_XSHUT_L 5
#define PIN_XSHUT_R 6
#define PIN_SERVO 7
#define PIN_SPEAKER 15
#define PIN_LED 48                                             // v1.1 boards: 38
//#define QUIET                                                // no sound

// ---------------------------------------------------------------- the radar (KEHAI 1's reader: HLK-LD2410B data frames)
static const uint8_t HEAD[4] = {0xF4, 0xF3, 0xF2, 0xF1}, TAIL[4] = {0xF8, 0xF7, 0xF6, 0xF5};
static int ear_byte(Ear *e, uint8_t b, Sight *s) {
  if (e->n < 4) { if (b == HEAD[e->n]) e->buf[e->n++] = b; else e->n = (b == HEAD[0]) ? 1 : 0; return 0; }
  e->buf[e->n++] = b;
  if (e->n == 6) { e->need = (uint16_t)(e->buf[4] | (e->buf[5] << 8)); if (e->need < 13 || e->need > 40) { e->bad++; e->n = 0; return 0; } }
  if (e->n < 6 + e->need + 4) { if (e->n >= sizeof e->buf) { e->bad++; e->n = 0; } return 0; }
  const uint8_t *f = e->buf, *d = f + 6; int ok = memcmp(f + 6 + e->need, TAIL, 4) == 0 && (d[0] == 0x02 || d[0] == 0x01) && d[1] == 0xAA && d[e->need - 2] == 0x55 && d[2] <= 3;
  e->n = 0; if (!ok) { e->bad++; return 0; }
  s->state = d[2]; s->move_cm = (uint16_t)(d[3] | (d[4] << 8)); s->move_e = d[5]; s->still_cm = (uint16_t)(d[6] | (d[7] << 8)); s->still_e = d[8]; s->detect_cm = (uint16_t)(d[9] | (d[10] << 8));
  e->good++; return 1; }

// ---------------------------------------------------------------- the eyes (read without waiting: one look at "ready?" a pass)
static VL53L0X eyeL, eyeR; static uint8_t eyes_ok;
static uint16_t eye_mm[2] = {8190, 8190}; static uint8_t eye_new[2];
static void eye_poll(VL53L0X *e, int k) {
  if ((e->readReg(0x13) & 0x07) == 0) return;                 // RESULT_INTERRUPT_STATUS: no new range yet
  eye_mm[k] = e->readReg16Bit(0x14 + 10);                      // RESULT_RANGE_STATUS + 10: the range in mm
  e->writeReg(0x0B, 0x01);                                     // SYSTEM_INTERRUPT_CLEAR
  eye_new[k] = 1; }
static uint8_t eyes_begin(void) {                              // both eyes answer at 0x29: wake one, move it to 0x30, then wake the other
  pinMode(PIN_XSHUT_L, OUTPUT); pinMode(PIN_XSHUT_R, OUTPUT); digitalWrite(PIN_XSHUT_L, LOW); digitalWrite(PIN_XSHUT_R, LOW); delay(10);
  Wire.begin(PIN_SDA, PIN_SCL); Wire.setClock(400000);
  uint8_t ok = 0;
  pinMode(PIN_XSHUT_L, INPUT); delay(10); eyeL.setTimeout(100); if (eyeL.init()) { eyeL.setAddress(0x30); ok |= 1; }
  pinMode(PIN_XSHUT_R, INPUT); delay(10); eyeR.setTimeout(100); if (eyeR.init()) ok |= 2;
  if (ok & 1) eyeL.startContinuous(0); if (ok & 2) eyeR.startContinuous(0);
  return ok; }

// ---------------------------------------------------------------- the servo and the voice (the chip's own PWM; nothing waits)
static void servo_us(uint32_t us) { ledcWrite(PIN_SERVO, us * 16384 / 20000); }   // 50 Hz, 14 bits: 20,000 us is 16,384
static const Note NOTICE[] = {{880, 3}, {0, 1}, {1320, 4}, {0, 0}};   // "I see you"
static const Note *song; static uint8_t song_i, song_left;
#ifndef VOLUME
#define VOLUME 12                                              // out of 255: the pulse's width. 12 is a narrow pulse, a gentle voice; 128 is a full square (loud)
#endif
static void voice(uint16_t hz) {                               // a narrow pulse at the note's pitch: quieter than a square, so no resistor is needed
#ifndef QUIET
  if (hz) { ledcChangeFrequency(PIN_SPEAKER, hz, 8); ledcWrite(PIN_SPEAKER, VOLUME); } else ledcWrite(PIN_SPEAKER, 0);
#else
  (void)hz;
#endif
}
static void sing(const Note *s) { song = s; song_i = 0; song_left = s[0].latches; voice(s[0].hz); }
static void voice_latch(void) { if (!song) return; if (song_left) { song_left--; return; } song_i++; if (!song[song_i].latches) { voice(0); song = 0; return; } song_left = song[song_i].latches; voice(song[song_i].hz); }

// ---------------------------------------------------------------- the loop
static Ear ear; static Sight sight; static Gaze g; static uint32_t latches; static uint8_t last_mode = 255;
static void led_for(uint8_t mode) { static const uint8_t C[3][3] = {{0, 0, 12}, {40, 18, 0}, {0, 40, 0}}; rgbLedWrite(PIN_LED, C[mode][0], C[mode][1], C[mode][2]); }
static uint16_t radar_cm(void) { if (sight.state == 1) return sight.move_cm; if (sight.state == 2) return sight.still_cm; if (sight.state == 3) return sight.move_cm < sight.still_cm ? sight.move_cm : sight.still_cm; return 0; }
static void say_line(void) {
  static char line[170]; static const char *M[3] = {"SWEEP ", "SEARCH", "TRACK "};
  int n = snprintf(line, sizeof line, "%s head %4ld.%02ld deg | eyes L %4u R %4u mm | radar %d at %4u cm | frames %lu bad %lu | eyes %s\n", M[g.mode], (long)(g.value / 4), (long)(g.value % 4) * 25,
                   eye_mm[0], eye_mm[1], sight.state, radar_cm(), (unsigned long)ear.good, (unsigned long)ear.bad, eyes_ok == 3 ? "both" : eyes_ok == 1 ? "LEFT ONLY" : eyes_ok == 2 ? "RIGHT ONLY" : "NONE");
  if (n > 0 && Serial.availableForWrite() >= n) Serial.write((const uint8_t *)line, n); }
void setup(void) {
  Serial.begin(115200); Serial.setTxTimeoutMs(0);
  Serial1.begin(256000, SERIAL_8N1, PIN_RADAR_RX, PIN_RADAR_TX);
  ledcAttach(PIN_SERVO, 50, 14); gaze_begin(&g); servo_us(gaze_servo_us(&g));
#ifndef QUIET
  ledcAttach(PIN_SPEAKER, 2000, 8); voice(0);
#endif
  eyes_ok = eyes_begin();
  led_for(0); }
void loop(void) {
  while (Serial1.available()) ear_byte(&ear, (uint8_t)Serial1.read(), &sight);
  if (eyes_ok & 1) eye_poll(&eyeL, 0); if (eyes_ok & 2) eye_poll(&eyeR, 1);
  uint8_t ready = (eye_new[0] || !(eyes_ok & 1)) && (eye_new[1] || !(eyes_ok & 2));
  if (millis() < 3000) { delay(1); return; }                   // the first 3 s: the servo holds its middle, so the arm can be fitted pointing ahead
  if (eyes_ok && ready) {                                      // one latch per fresh pair of eye readings (about 30 a second)
    eye_new[0] = eye_new[1] = 0; latches++;
    gaze_latch(&g, (eyes_ok & 1) ? eye_mm[0] : 8190, (eyes_ok & 2) ? eye_mm[1] : 8190, sight.state, radar_cm());
    servo_us(gaze_servo_us(&g));
    if (g.mode != last_mode) { if (g.mode == 2 && last_mode != 2) sing(NOTICE); led_for(g.mode); last_mode = g.mode; }
    else if (g.mode == 2 && !song && latches % 24 == 0) {     // while it watches you: a short blip, higher when you're nearer
      uint16_t d = eye_mm[0] < eye_mm[1] ? eye_mm[0] : eye_mm[1]; static Note blip[3] = {{0, 2}, {0, 0}, {0, 0}};
      blip[0].hz = (uint16_t)(300 + (d < 2000 ? (2000 - d) / 2 : 0)); sing(blip); }
    voice_latch();
    if (latches % 10 == 0) say_line(); }
  if (!eyes_ok && millis() % 2000 < 2) { static char m[] = "no eyes answered: check SDA 8, SCL 9, VIN 3V3, GND, XSHUT 5 and 6\n"; if (Serial.availableForWrite() >= (int)sizeof m) Serial.write((const uint8_t *)m, sizeof m - 1); }
  delay(1); }
