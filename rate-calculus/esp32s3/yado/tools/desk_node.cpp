// desk_node.cpp  one YADO board as a shared object, for the swarm desk (swarm.cpp). Each board is the same code the board
// runs (yado_core.h, y_ren.h); the desk loads one copy of this object per board, so each has its own memory.
// Built twice: the home profile (as the S3) and the board profile (as an ESP32 or C3 without PSRAM).
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <deque>
static void serial_out(const char *s, int n);
static void serial_out_impl(const char *s, int n);
#include "yado_core.h"
#define API extern "C" __attribute__((visibility("default")))
static std::string OUT; static int in_esc;
static void serial_out(const char *s, int n) { for (int i = 0; i < n; i++) { char c = s[i];   // escapes dropped, \r dropped
    if (in_esc) { if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) in_esc = 0; continue; } if (c == 27) { in_esc = 1; continue; } if (c == '\r') continue; OUT += c; } }
static void serial_out_impl(const char *s, int n) { serial_out(s, n); }
static uint32_t tty_room(void) { return 1u << 30; }
struct TxF { uint8_t med; uint16_t to; std::vector<uint8_t> b; };
static std::deque<TxF> TXQ; static uint8_t has_wire;
static int ren_tx(uint8_t medium, uint16_t to, const uint8_t *b, int n) {
  if (medium == MED_WIRE && !has_wire) return -2;
  if (TXQ.size() >= 48) return -1;                          // the radio's queue is full: busy
  TxF f; f.med = medium; f.to = to; f.b.assign(b, b + n); TXQ.push_back(f); return 0;
}
static std::vector<uint8_t> FLASH;
static void fl_read(uint32_t off, void *buf, uint32_t n) { memcpy(buf, &FLASH[off], n); }
static void fl_write(uint32_t off, const void *buf, uint32_t n) { for (uint32_t i = 0; i < n; i++) FLASH[off + i] &= ((const uint8_t *)buf)[i]; }
static void fl_erase(uint32_t s) { memset(&FLASH[(size_t)s * FS_SECTOR], 0xFF, FS_SECTOR); }
static Unit units_mem[NUNIT]; static uint8_t heap_mem[HEAP_BYTES]; static uint8_t big_mem[BIG_BYTES]; static uint8_t tab_mem[HEAP_TABLE_BYTES];
static Place place_mem[NPLACE]; static uint8_t ren_mem[REN_BYTES];
API void node_salt(unsigned s) { ren_salt = s; }            // what a board's radio gives as randomness, from the swarm desk
API int node_boot(int home, int id, int chip, int flash_kb, int wire) {
  FLASH.assign((size_t)flash_kb * 1024, 0xFF); FL_SIZE = (uint32_t)FLASH.size(); has_wire = (uint8_t)wire;
  UNIT_MEM = units_mem; HEAP_MEM = heap_mem; BIG_MEM = big_mem; H_TABLES = tab_mem; PLACE_MEM = place_mem; REN_MEM = ren_mem;
  int r = yado_boot(); ren_start((uint16_t)id, (uint8_t)chip, home); return r;
}
API void node_latches(int n) { for (int i = 0; i < n; i++) yado_latch(); }
API void node_rx(int med, int from, const uint8_t *b, int n) { ren_rx((uint8_t)med, (uint16_t)from, b, n); }
API int node_tx_pop(int *med, int *to, uint8_t *buf) { if (TXQ.empty()) return 0; TxF &f = TXQ.front(); *med = f.med; *to = f.to; int n = (int)f.b.size(); memcpy(buf, f.b.data(), (size_t)n); TXQ.pop_front(); return n; }
API void node_tx_done(int to, int ok) { ren_tx_done((uint16_t)to, ok); }
API int node_idle(void) { return ed_active && !app_edit_busy(); }
API void node_type(const char *line) { tty_type_line(line); }
API const char *node_out(void) { return OUT.c_str(); }
API void node_out_clear(void) { OUT.clear(); }
API void node_books(char *b, int cap) { ren_books_line(b, cap); }
API int node_books_shut(void) { return k_books() && ren_books() && !h_books_bad && fs_books(); }
API unsigned node_done(void) { return ren_done_here; }
API unsigned node_steps(void) { return k_steps_all; }
API void node_rules(int key, int val) {                   // the swarm desk can change a rule, by number (RenRules order)
  uint16_t *r = (uint16_t *)&RR; if (key >= 0 && key < (int)(sizeof RR / 2)) r[key] = (uint16_t)val; }
API int node_cost(void) { return ren_cost(); }
API int node_neigh(void) { int n = 0; for (int i = 0; i < REN_NEIGH; i++) if (RN[i].used && rn_open(&RN[i])) n++; return n; }
API int node_put(const char *path, const char *text) { return fs_put(path, (const uint8_t *)text, (uint32_t)strlen(text)); }
