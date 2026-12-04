// yado_desk.cpp  YADO on the desk: the same layers as the board, a RAM flash (optionally kept in a file, to test a
// reboot), the serial port as stdout. Lines on stdin are typed into whatever is reading the terminal.
//   g++ -O2 -I../yado yado_desk.cpp -o yado_desk && echo 'ls /bin' | ./yado_desk [--flash image] [--grid]
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#define HEAP_BYTES (1024 * 1024)                          // as the board
#define HEAP_OBJS 32768
static std::vector<uint8_t> FLASH; static bool plain = false;
static void serial_out_impl(const char *s, int n);
#include "yado_core.h"
static void fl_read(uint32_t off, void *buf, uint32_t n) { memcpy(buf, &FLASH[off], n); }
static void fl_write(uint32_t off, const void *buf, uint32_t n) { const uint8_t *b = (const uint8_t *)buf; for (uint32_t i = 0; i < n; i++) FLASH[off + i] &= b[i]; }
static void fl_erase(uint32_t s) { memset(&FLASH[s * FS_SECTOR], 0xFF, FS_SECTOR); }
static int in_esc = 0;
static std::string plain_line; static size_t plain_col; static std::string esc_seq;   // --plain: a one-line terminal (\r, CSI n D, CSI K, colours dropped)
static uint32_t RAW_PRINT = 0x811c9dc5u; static unsigned long RAW_BYTES;   // the print of every byte sent to the serial port
static void serial_out(const char *s, int n) { for (int i = 0; i < n; i++) { char c = s[i]; RAW_PRINT = (RAW_PRINT ^ (uint8_t)c) * 0x01000193u; RAW_BYTES++;
    if (!plain) { putchar(c); continue; }
    if (in_esc) { esc_seq += c; if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) { in_esc = 0;
        if (c == 'D') { int k = atoi(esc_seq.c_str() + 1); if (k < 1) k = 1; plain_col = plain_col > (size_t)k ? plain_col - k : 0; }
        else if (c == 'K') plain_line.resize(plain_col < plain_line.size() ? plain_col : plain_line.size());
        else if (c == 'J') { plain_line.clear(); plain_col = 0; } } continue; }
    if (c == 27) { in_esc = 1; esc_seq.clear(); continue; }
    if (c == '\r') { plain_col = 0; continue; }
    if (c == '\n') { fputs(plain_line.c_str(), stdout); putchar('\n'); plain_line.clear(); plain_col = 0; continue; }
    if (plain_col < plain_line.size()) plain_line[plain_col] = c; else plain_line += c; plain_col++; } }
static void plain_flush(void) { if (plain && !plain_line.empty()) { fputs(plain_line.c_str(), stdout); plain_line.clear(); } }
static void serial_out_impl(const char *s, int n) { serial_out(s, n); }
static Unit units_mem[NUNIT]; static uint8_t heap_mem[HEAP_BYTES]; static uint8_t big_mem[BIG_BYTES]; static uint8_t tab_mem[HEAP_TABLE_BYTES]; static Place place_mem[NPLACE];
static uint32_t tty_room(void) { return 1u << 30; }    // the desk's stdout always takes everything
static int ren_tx(uint8_t medium, uint16_t to, const uint8_t *b, int n) { (void)medium; (void)to; (void)b; (void)n; return -2; }   // this desk has no other boards
static int idle_reader(void) { return ed_active && !app_edit_busy(); }
int main(int argc, char **argv) {
  const char *puts_[16][2]; int nputs = 0; const char *img = 0, *pic = 0; bool grid = false, keys = false, waits = false; uint32_t size = 512 * 1024;
  for (int i = 1; i < argc; i++) { if (!strcmp(argv[i], "--flash") && i + 1 < argc) img = argv[++i]; else if (!strcmp(argv[i], "--grid")) grid = true; else if (!strcmp(argv[i], "--plain")) plain = true; else if (!strcmp(argv[i], "--pic") && i + 1 < argc) pic = argv[++i]; else if (!strcmp(argv[i], "--keys")) keys = true; else if (!strcmp(argv[i], "--waits")) waits = true; else if (!strcmp(argv[i], "--put") && i + 2 < argc) { puts_[nputs][0] = argv[i + 1]; puts_[nputs][1] = argv[i + 2]; nputs++; i += 2; } }
  FLASH.assign(size, 0xFF); FL_SIZE = size;
  if (img) { FILE *f = fopen(img, "rb"); if (f) { size_t got = fread(FLASH.data(), 1, size, f); (void)got; fclose(f); } }
  UNIT_MEM = units_mem; HEAP_MEM = heap_mem; BIG_MEM = big_mem; H_TABLES = tab_mem; PLACE_MEM = place_mem;
  yado_boot();
  for (int k = 0; k < nputs; k++) {                       // --put /path hostfile: a file copied into YADO's files before the first line
    FILE *f = fopen(puts_[k][1], "rb"); if (!f) { fprintf(stderr, "desk: cannot open %s\n", puts_[k][1]); return 2; }
    static uint8_t b[FS_MAXFILE]; size_t n = fread(b, 1, sizeof b, f); fclose(f); int r = fs_put(puts_[k][0], b, (uint32_t)n); if (r) { fprintf(stderr, "desk: put %s refused (%s)\n", puts_[k][0], REFUSAL_NAME[r]); return 2; } }
  char line[8192]; long latches = 0, worst = 0;
  for (;;) {
    long n = 0; while (!idle_reader() && n < 400000) { yado_latch(); n++; } latches += n; if (n > worst) worst = n; if (waits) fprintf(stderr, "[wait %ld]\n", n);
    if (n >= 400000) { printf("\n[desk: still busy after 400000 latches]\n"); break; }
    if (!fgets(line, sizeof line, stdin)) break;
    size_t L = strlen(line); while (L && (line[L - 1] == '\n' || line[L - 1] == '\r')) line[--L] = 0;
    if (!strcmp(line, "^C")) { tty_key(3); continue; }
    if (!strcmp(line, "^D")) { tty_key(4); continue; }
    if (!strncmp(line, "^K", 2)) { kb_toggle(); continue; }                // the on-screen keyboard, as the status bar tap does
    if (!strncmp(line, "^T ", 3)) { int x, y; if (sscanf(line + 3, "%d %d", &x, &y) == 2) { kb_press(x, y); kb_release(); } continue; }   // a tap at (x, y)
    tty_type_line(line);
  }
  for (int i = 0; i < 2000; i++) yado_latch();
  plain_flush();
  if (keys && !kb_shown) kb_toggle();
  if (pic) { view_follow(); FILE *f = fopen(pic, "wb"); fprintf(f, "P6\n%d %d\n255\n", SW, SH);       // the glass, pixel for pixel, as the board draws it
    for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) { uint16_t c = scene_px(x, y); uint8_t rgb[3] = {(uint8_t)((c >> 11) << 3), (uint8_t)(((c >> 5) & 63) << 2), (uint8_t)((c & 31) << 3)}; fwrite(rgb, 1, 3, f); }
    fclose(f); }
  if (grid) { fprintf(stderr, "---- the glass ----\n"); for (int y = 0; y < TROWS; y++) { fprintf(stderr, "%.*s\n", TCOLS, SHOWN->ch[y]); } }
  fprintf(stderr, "\n[desk: %lu latches, worst wait %ld; books: flux %s (open %lu), heap open %lu, files %s, pipes open %lu; stale %lu; collections %lu]\n",
          (unsigned long)k_latches, worst, k_books() ? "shut" : "OPEN", (unsigned long)k_books_bad, (unsigned long)h_books_bad, fs_books() ? "shut" : "OPEN", (unsigned long)k_pipe_books_bad, (unsigned long)h_stale, (unsigned long)h_collections);
  if (img) { FILE *f = fopen(img, "wb"); fwrite(FLASH.data(), 1, size, f); fclose(f); }
  fprintf(stderr, "[print %08lx bytes %lu]\n", (unsigned long)RAW_PRINT, RAW_BYTES);
  return 0;
}
