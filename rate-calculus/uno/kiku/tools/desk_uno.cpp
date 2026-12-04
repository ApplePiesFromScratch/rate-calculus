// desk_uno.cpp  Desk twin for the Uno sketches: the sketch compiled as a PC program (its __AVR__ parts drop out),
// setup() once and loop() N times; every glass_show() writes the 1,024-byte frame, page-major, the order the SH1106 is sent.
//   g++ -O2 -DSKETCH='"modosu_uno.ino"' desk_uno.cpp -o desk && ./desk frames out.bin
#include <stdio.h>
#define UNO_DESK 1
#include <stdlib.h>
static FILE *desk_out; static long desk_frames;
#include SKETCH
static void glass_show(void) { fwrite(G, 1, 1024, desk_out); desk_frames++; }
int main(int argc, char **argv) { long n = atol(argv[1]); desk_out = fopen(argv[2], "wb"); setup(); while (desk_frames < n) loop(); fclose(desk_out);
#ifdef DESK_REPORT
  DESK_REPORT();
#endif
  return 0; }
