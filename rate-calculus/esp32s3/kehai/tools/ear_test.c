// ear_test.c  KEHAI's frame reader on the desk: real frames in, what it reads out; and planted damage, which it must refuse.
//   gcc -DDESK -x c ear_test.c -o ear_test && ./ear_test
#include <stdio.h>
#include <stdlib.h>
#ifndef DESK
#define DESK
#endif
#include "../kehai_1/kehai_1.ino"
static int feed(Ear *e, const uint8_t *b, int n, Sight *s) { int got = 0; for (int i = 0; i < n; i++) got += ear_byte(e, b[i], s); return got; }
int main(void) {
  // a frame an LD2410 sent, as logged by a Home Assistant user: both targets, moving 79 cm (100), still 76 cm (100), detection 50 cm
  const uint8_t real[] = {0xf4, 0xf3, 0xf2, 0xf1, 0x0d, 0x00, 0x02, 0xaa, 0x03, 0x4f, 0x00, 0x64, 0x4c, 0x00, 0x64, 0x32, 0x00, 0x55, 0x00, 0xf8, 0xf7, 0xf6, 0xf5};
  int fails = 0; Ear e; memset(&e, 0, sizeof e); Sight s; memset(&s, 0, sizeof s);
  // 1: the real frame, with noise before it (a reader can start listening mid-frame)
  const uint8_t junk[] = {0x12, 0xf4, 0xf3, 0x00, 0xf4, 0xaa, 0x55};
  int got = feed(&e, junk, sizeof junk, &s) + feed(&e, real, sizeof real, &s);
  printf("real frame after junk: %d read; state %d, moving %d cm (%d), still %d cm (%d), detection %d cm\n", got, s.state, s.move_cm, s.move_e, s.still_cm, s.still_e, s.detect_cm);
  if (!(got == 1 && s.state == 3 && s.move_cm == 79 && s.move_e == 100 && s.still_cm == 76 && s.still_e == 100 && s.detect_cm == 50)) { printf("  FAIL\n"); fails++; }
  // 2: a thousand frames back to back, with changing distances (made the same way the radar makes them)
  int ok = 0;
  for (int k = 0; k < 1000; k++) { uint8_t f[sizeof real]; memcpy(f, real, sizeof real); int mv = 30 + (k * 7) % 600; f[9] = (uint8_t)mv; f[10] = (uint8_t)(mv >> 8); f[8] = (uint8_t)(k % 4);
    Sight t; if (feed(&e, f, sizeof f, &t) == 1 && t.move_cm == mv && t.state == k % 4) ok++; }
  printf("1000 frames in a row: %d read right\n", ok); if (ok != 1000) { printf("  FAIL\n"); fails++; }
  // 3: planted damage, each must be refused (and the reader must pick up the next good frame)
  const char *what[5] = {"tail byte changed", "head-of-data 0xAA changed", "length too long", "state 7", "check byte 0x55 changed"};
  const int at[5] = {21, 7, 4, 8, 17}; const uint8_t to[5] = {0x00, 0xAB, 0x30, 0x07, 0x54};
  for (int k = 0; k < 5; k++) { uint8_t f[sizeof real]; memcpy(f, real, sizeof real); f[at[k]] = to[k]; uint32_t bad0 = e.bad;
    int g1 = feed(&e, f, sizeof f, &s), g2 = feed(&e, real, sizeof real, &s);
    printf("planted: %-26s refused %s, next good frame read %s\n", what[k], g1 == 0 && e.bad > bad0 ? "yes" : "NO", g2 == 1 ? "yes" : "NO");
    if (!(g1 == 0 && e.bad > bad0 && g2 == 1)) fails++; }
  // 4: the reading's rate: coming closer reads negative
  Reading r; memset(&r, 0, sizeof r); reading_step(&r, 300); reading_step(&r, 280); reading_step(&r, 255);
  printf("distance 300 -> 280 -> 255: reading (%d, %d)\n", (int)r.value, (int)r.rate); if (!(r.value == 255 && r.rate == -25)) fails++;
  printf(fails ? "FAILED %d\n" : "ALL PASS\n", fails); return fails != 0; }
