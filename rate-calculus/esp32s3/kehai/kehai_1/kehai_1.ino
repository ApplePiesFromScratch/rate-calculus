// KEHAI 1 (気配, the sense that someone is there): an ESP32-S3 listens to an HLK-LD2410B 24 GHz presence radar.
// Step 1 of the human sensor. What it does:
//   - reads the radar's data frames over a serial wire (256000 baud), checks each one, and keeps what it says:
//     nobody / moving / still / both, the moving target's distance and strength, the still target's distance and strength;
//   - keeps each distance as a reading (value, rate): the rate is how far it changed since the last frame, so "coming closer"
//     and "moving away" are read straight off the rate's sign, with no clock;
//   - lights the board's own RGB LED: dim blue nobody, green moving, amber still, white both;
//   - asks two witnesses: the radar's OUT pin (high when someone is there) and its serial frames. It counts the frames where
//     they disagree, so a loose wire or a wrong pin shows up as a number, not a mystery;
//   - prints one line a frame-batch to the Serial Monitor (115200), never waiting on the port (Hiccup's lesson).
//
// Wiring (read the labels printed on the radar board, not the pin order):
//   radar VCC -> S3 "5V" (sometimes printed 5V0)      radar GND -> S3 "GND"
//   radar TX  -> S3 GPIO 18 (the S3 listens here)     radar RX  -> S3 GPIO 17 (the S3 talks here; only used for settings)
//   radar OUT -> S3 GPIO 4
// Arduino IDE: board "ESP32S3 Dev Module", USB CDC On Boot: Enabled, plug into the port marked "USB".
// If the LED stays dark: your board may be v1.1, whose LED is on GPIO 38. Change PIN_LED below.
#include <stdint.h>
#include <string.h>
#include <stdio.h>
// ---- the shapes first (the IDE writes prototypes above everything else)
typedef struct { uint8_t state, move_e, still_e; uint16_t move_cm, still_cm, detect_cm; } Sight;   // what one frame says
typedef struct { uint8_t buf[64]; uint8_t n; uint16_t need; uint32_t good, bad; } Ear;                 // the frame reader
typedef struct { int32_t value, rate; uint8_t seen; } Reading;                                          // a distance as a reading

#define PIN_RADAR_RX 18
#define PIN_RADAR_TX 17
#define PIN_RADAR_OUT 4
#define PIN_LED 48
//#define KEHAI_PLANT   // planted fault (bench only): the OUT pin read upside down. The two witnesses must start disagreeing.

// ---------------------------------------------------------------- the radar's words (HLK-LD2410B serial protocol, data frames)
// F4 F3 F2 F1 | length (2 bytes, low first) | 02 AA | state | move cm (2) | move energy | still cm (2) | still energy | detect cm (2) | 55 00 | F8 F7 F6 F5
static const uint8_t HEAD[4] = {0xF4, 0xF3, 0xF2, 0xF1}, TAIL[4] = {0xF8, 0xF7, 0xF6, 0xF5};
// one byte in; returns 1 when a whole, checked frame has been read into *s. Lengths: 13 (basic frame) to 35 (engineering frame).
static int ear_byte(Ear *e, uint8_t b, Sight *s) {
  if (e->n < 4) { if (b == HEAD[e->n]) e->buf[e->n++] = b; else e->n = (b == HEAD[0]) ? 1 : 0; return 0; }
  e->buf[e->n++] = b;
  if (e->n == 6) { e->need = (uint16_t)(e->buf[4] | (e->buf[5] << 8)); if (e->need < 13 || e->need > 40) { e->bad++; e->n = 0; return 0; } }
  if (e->n < 6 || e->n < 6 + e->need + 4) { if (e->n >= sizeof e->buf) { e->bad++; e->n = 0; } return 0; }
  const uint8_t *f = e->buf; int ok = memcmp(f + 6 + e->need, TAIL, 4) == 0;
  const uint8_t *d = f + 6;                                   // the frame's inside
  ok = ok && (d[0] == 0x02 || d[0] == 0x01) && d[1] == 0xAA && d[e->need - 2] == 0x55 && d[2] <= 3;
  e->n = 0;
  if (!ok) { e->bad++; return 0; }
  s->state = d[2]; s->move_cm = (uint16_t)(d[3] | (d[4] << 8)); s->move_e = d[5]; s->still_cm = (uint16_t)(d[6] | (d[7] << 8)); s->still_e = d[8]; s->detect_cm = (uint16_t)(d[9] | (d[10] << 8));
  e->good++; return 1; }

// a distance as a reading: value now, and its rate (the change since the last frame)
static void reading_step(Reading *r, int32_t v) { r->rate = r->seen ? v - r->value : 0; r->value = v; r->seen = 1; }

#ifndef DESK
// ================================================================ the board
#include <Arduino.h>
static Ear ear; static Sight sight; static Reading near_move, near_still;
static uint32_t frames, disagree, last_state = 255;
static void led_for(uint8_t st) {
  static const uint8_t C[4][3] = {{0, 0, 10}, {0, 40, 0}, {40, 18, 0}, {30, 30, 30}};
  rgbLedWrite(PIN_LED, C[st & 3][0], C[st & 3][1], C[st & 3][2]); }
static void say_line(void) {                                    // only when the port has room: a print never waits
  static char line[160];
  static const char *W[4] = {"NOBODY", "MOVING", "STILL ", "BOTH  "};
  int n = snprintf(line, sizeof line, "%-6s move %4d cm (%3d) %+4d | still %4d cm (%3d) %+4d | frames %lu bad %lu | OUT %d disagree %lu\n",
                   W[sight.state & 3], (int)near_move.value, sight.move_e, (int)near_move.rate, (int)near_still.value, sight.still_e, (int)near_still.rate,
                   (unsigned long)ear.good, (unsigned long)ear.bad, digitalRead(PIN_RADAR_OUT), (unsigned long)disagree);
  if (n > 0 && Serial.availableForWrite() >= n) Serial.write((const uint8_t *)line, n); }
void setup(void) {
  Serial.begin(115200); Serial.setTxTimeoutMs(0);
  Serial1.begin(256000, SERIAL_8N1, PIN_RADAR_RX, PIN_RADAR_TX);
  pinMode(PIN_RADAR_OUT, INPUT);
  led_for(0); }
void loop(void) {
  while (Serial1.available()) {
    if (!ear_byte(&ear, (uint8_t)Serial1.read(), &sight)) continue;
    frames++;
    reading_step(&near_move, sight.move_cm); reading_step(&near_still, sight.still_cm);
    int out = digitalRead(PIN_RADAR_OUT);
#ifdef KEHAI_PLANT
    out = !out;
#endif
    if ((sight.state != 0) != (out != 0)) disagree++;       // the two witnesses (the OUT pin can lag a frame or two at a change)
    if (sight.state != last_state) { led_for(sight.state); last_state = sight.state; }
    if (frames % 5 == 0) say_line(); }
  delay(1); }
#endif
