// core_test.cpp  the heap and the scheduler, by themselves and through the desk's whole system.
// Heap: 20000 random allocations, lists and strings, some held, some dropped, collections forced throughout. After each
//   collection the books must shut (top == sum of live sizes, live count agrees); every held value must keep its contents;
//   a dropped handle must read STALE, never someone else's bytes. Plant -DYADO_ROOT_PLANT (C roots not marked) must FAIL.
// g++ -O2 -w -I../yado core_test.cpp -o core_test && ./core_test
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#define HEAP_BYTES (64 * 1024)
#include "y_num.h"
#include "y_heap.h"
static uint8_t mem[HEAP_BYTES]; static uint8_t tables[HEAP_TABLE_BYTES];
static int fails;
static void check(int ok, const char *what) { printf("  %s  %s\n", ok ? "pass" : "FAIL", what); if (!ok) fails++; }
static uint32_t rs = 12345; static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
int main() {
  printf("YADO core: the heap\n");
  H_TABLES = tables; heap_init(mem);
  enum { KEEP = 40 }; static Val keep[KEEP]; static char want[KEEP][48]; static int wlen[KEEP];
  for (int i = 0; i < KEEP; i++) { keep[i] = v_str("", 0); want[i][0] = 0; wlen[i] = 0; ROOT(keep[i]); }
  Val dropped[64]; int ndrop = 0; long wrong = 0, stale_read_ok = 0, stale_misses = 0;
  for (int step = 0; step < 20000; step++) {
    int k = (int)(rnd() % KEEP); int L = (int)(rnd() % 40);
    char b[48]; for (int j = 0; j < L; j++) b[j] = (char)('a' + rnd() % 26); b[L] = 0;
    if (ndrop < 64 && rnd() % 4 == 0) dropped[ndrop++] = keep[k];          // the old value's handle, kept in plain C memory (not a root)
    keep[k] = v_str(b, (uint32_t)L); memcpy(want[k], b, L + 1); wlen[k] = L;
    Val junk = v_list(0); ROOT(junk); for (int j = 0; j < (int)(rnd() % 6); j++) l_push(junk, v_str(b, (uint32_t)L)); UNROOT(1);   // garbage
    if (step % 97 == 0) heap_collect();
    if (step % 251 == 0) {
      for (int i = 0; i < KEEP; i++) { if (!h_ok(keep[i]) || h_len(keep[i]) != (uint32_t)wlen[i] || memcmp(h_ptr(keep[i]), want[i], wlen[i])) wrong++; }
      heap_collect();
      for (int d = 0; d < ndrop; d++) { int still_held = 0; for (int i = 0; i < KEEP; i++) if (keep[i].h == dropped[d].h && keep[i].gen == dropped[d].gen) still_held = 1;
        if (still_held) continue; uint32_t s0 = h_stale; if (!h_ok(dropped[d])) { if (h_stale > s0) stale_read_ok++; else stale_misses++; } else stale_misses++; }
      ndrop = 0; }
  }
  UNROOT(KEEP);
  printf("   %lu collections, %lu moves; %ld held values wrong; %ld dropped handles read STALE, %ld read as live\n",
         (unsigned long)h_collections, (unsigned long)h_moved, wrong, stale_read_ok, stale_misses);
  check(h_books_bad == 0, "after every collection the books shut: space used is the sum of live sizes, the live count agrees");
  check(wrong == 0, "every value held by a root keeps its contents through collections and moves");
  check(stale_misses == 0 && stale_read_ok > 0, "a dropped handle reads STALE (its generation moved on), never another value's bytes");
  printf("%s (%d failing)\n", fails ? "SOME FAIL" : "ALL PASS", fails);
  return fails ? 1 : 0;
}
