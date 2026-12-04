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
