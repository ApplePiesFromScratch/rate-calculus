// exact_c3.ino  the same KOTO lines on a C3 (RISC-V) as on the desk (x86): the output's print must be the same.
// Exact arithmetic means a job gives the same bytes on any chip; this run checks it. Built by tools/make_exact.sh for QEMU.
#define HEAP_BYTES (32 * 1024)
#define HEAP_OBJS 1000
#define NUNIT 4
#define UNIT_CODE 4096
#define UNIT_GLOBALS 64
#define NPLACE 5
#define STACK 96
#define NSTREAM 16
#define FS_MAXFILE (4u * 1024u)
#define FS_FILES 96
#define FS_EXTS 768
#define FS_MAXSECT 26
#define HIST 4
#include <Arduino.h>
static void serial_out(const char *s, int n);
#include "yado_core.h"
#include "exact_lines.h"
static uint32_t PRINT = 0x811c9dc5u; static unsigned long BYTES;
static void serial_out(const char *s, int n) { for (int i = 0; i < n; i++) { PRINT = (PRINT ^ (uint8_t)s[i]) * 0x01000193u; BYTES++; } Serial0.write((const uint8_t *)s, (size_t)n); }
static uint32_t tty_room(void) { return 1u << 30; }
static int ren_tx(uint8_t medium, uint16_t to, const uint8_t *b, int n) { (void)medium; (void)to; (void)b; (void)n; return -2; }
static uint8_t *SECT[FS_MAXSECT];                          // the pretend flash, a sector at a time (the C3's heap is in pieces)
static void fl_read(uint32_t off, void *buf, uint32_t n) { for (uint32_t i = 0; i < n; i++) ((uint8_t *)buf)[i] = SECT[(off + i) >> 12][(off + i) & 4095]; }
static void fl_write(uint32_t off, const void *buf, uint32_t n) { for (uint32_t i = 0; i < n; i++) SECT[(off + i) >> 12][(off + i) & 4095] &= ((const uint8_t *)buf)[i]; }
static void fl_erase(uint32_t s) { memset(SECT[s], 0xFF, 4096); }
void setup() {
  Serial0.begin(921600);
    UNIT_MEM = (Unit *)malloc(sizeof(Unit) * NUNIT); HEAP_MEM = (uint8_t *)malloc(HEAP_BYTES); BIG_MEM = (uint8_t *)malloc(BIG_BYTES);
  H_TABLES = (uint8_t *)malloc(HEAP_TABLE_BYTES); PLACE_MEM = (Place *)malloc(PLACE_BYTES);
  for (int i = 0; i < FS_MAXSECT; i++) { SECT[i] = (uint8_t *)malloc(4096); if (!SECT[i]) { Serial0.printf("NO MEMORY for sector %d\nDONE\n", i); return; } memset(SECT[i], 0xFF, 4096); } FL_SIZE = FS_MAXSECT * 4096;
  if (!UNIT_MEM || !HEAP_MEM || !BIG_MEM || !H_TABLES || !PLACE_MEM) { Serial0.printf("NO MEMORY: units %d heap %d big %d tables %d places %d (%u %u %u %u %u); free %u, largest %u\nDONE\n",
    !!UNIT_MEM, !!HEAP_MEM, !!BIG_MEM, !!H_TABLES, !!PLACE_MEM, (unsigned)(sizeof(Unit) * NUNIT), (unsigned)HEAP_BYTES, (unsigned)BIG_BYTES, (unsigned)HEAP_TABLE_BYTES, (unsigned)PLACE_BYTES, (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap()); return; }
  yado_boot();
  int next = 0, idle = 0;
  for (long l = 0; l < 2000000; l++) { yado_latch();
    if (ed_active && !app_edit_busy()) { if (EXACT_LINES[next]) { tty_type_line(EXACT_LINES[next++]); idle = 0; } else if (++idle > 2000) break; } }
  Serial0.printf("\nPRINT %08lx BYTES %lu\nDONE\n", (unsigned long)PRINT, BYTES);
}
void loop() { delay(1000); }
