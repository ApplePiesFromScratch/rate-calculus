// y_heap.h  KOTO's values, and the arena they live in.
// A program never holds an address: it holds a handle (an index and a generation). Collection marks what any place can
// reach, frees the rest, and slides the live bytes down. A moved object keeps its handle, so nothing dangles. A handle whose
// generation no longer matches is refused STALE by name, never read. Books after every collection: used == Σ live sizes.
#ifndef Y_HEAP_H
#define Y_HEAP_H
#include <string.h>
#include "y_num.h"

#ifndef HEAP_BYTES
#define HEAP_BYTES (96 * 1024)
#endif
#ifndef HEAP_OBJS
#define HEAP_OBJS 3000
#endif
enum { V_NUM = 0, V_STR, V_LIST, V_RDG, V_REF };          // a number, a string, a list, a reading, a refusal
typedef struct { uint8_t k, rf; uint16_t gen; uint32_t h; Num x; } Val;   // h: handle (str, list, rdg); x: number (or a refusal's detail)
typedef struct { uint8_t kind, mark; uint16_t gen; uint32_t off, len, cap; } Obj;   // len, cap in bytes (a list: count × sizeof(Val))
#if HEAP_OBJS > 65535
#error HEAP_OBJS must fit the sort's 16-bit handles
#endif
// The object tables are given at boot (H_TABLES, HEAP_TABLE_BYTES): on the board they sit in PSRAM, so the object count is not
// held down by the 320 KB of internal RAM. A full table refuses a new object FULL; a list builder that meets it says so.
#define HEAP_TABLE_BYTES ((uint32_t)HEAP_OBJS * (uint32_t)(sizeof(Obj) + sizeof(int) + sizeof(uint16_t)))
static uint8_t *H_TABLES;
static uint8_t *H_MEM; static Obj *H_OBJ; static uint16_t *H_ORD; static uint32_t h_top, h_live_objs, h_collections, h_moved;
static uint32_t h_books_bad, h_stale;                    // books that ever failed; stale handles caught
static int *h_free_list; static int h_nfree;
static Val h_tmp[4];                                     // (kept empty; see the root stack)
static Val *H_ROOTS[64]; static int h_nroots;             // C locals that hold values across an allocation: marked at a collection
#define ROOT(v) (H_ROOTS[h_nroots++] = &(v))
#define UNROOT(n) (h_nroots -= (n))

static void heap_init(uint8_t *mem) {
  H_MEM = mem; h_top = 0; h_nfree = 0; h_live_objs = 0;
  H_OBJ = (Obj *)H_TABLES; h_free_list = (int *)(H_TABLES + (uint32_t)HEAP_OBJS * sizeof(Obj)); H_ORD = (uint16_t *)(H_TABLES + (uint32_t)HEAP_OBJS * (sizeof(Obj) + sizeof(int)));
  for (int i = HEAP_OBJS - 1; i >= 1; i--) { H_OBJ[i].kind = 255; H_OBJ[i].gen = 1; h_free_list[h_nfree++] = i; }   // handle 0 is never given
}
static Val v_num(Num x) { Val v; memset(&v, 0, sizeof v); v.k = V_NUM; v.x = x; return v; }
static Val v_int(int64_t i) { return v_num(n_int(i)); }
static Val v_ref(int code, int64_t detail) { Val v; memset(&v, 0, sizeof v); v.k = V_REF; v.rf = (uint8_t)code; v.x = n_int(detail); return v; }
static int h_ok(Val v) {                                 // is this handle still the object it was given for?
  if (v.k != V_STR && v.k != V_LIST && v.k != V_RDG) return 0;
  if (v.h == 0 || v.h >= HEAP_OBJS || H_OBJ[v.h].kind == 255 || H_OBJ[v.h].gen != v.gen) { h_stale++; return 0; }
  return 1;
}
static uint8_t *h_ptr(Val v) { return H_MEM + H_OBJ[v.h].off; }   // valid only until the next allocation (objects move)
static uint32_t h_len(Val v) { return H_OBJ[v.h].len; }

// ---- roots: the heap asks the kernel to mark everything a place can reach (set by the kernel)
static void (*h_mark_roots)(void);
static Val h_stackmark[256]; static int h_nstackmark;     // an explicit stack, so deep lists don't use the C stack
static int h_markable(Val e) { return (e.k == V_STR || e.k == V_LIST || e.k == V_RDG) && e.h && e.h < HEAP_OBJS && H_OBJ[e.h].kind != 255 && H_OBJ[e.h].gen == e.gen; }
static void h_mark_val(Val v) {
  if (!h_markable(v) || H_OBJ[v.h].mark) return;
  H_OBJ[v.h].mark = 1;
  if (v.k != V_LIST) return;
  int base = h_nstackmark; h_stackmark[h_nstackmark++] = v;
  while (h_nstackmark > base) {
    Val l = h_stackmark[--h_nstackmark]; uint32_t n = H_OBJ[l.h].len / sizeof(Val);
    for (uint32_t i = 0; i < n; i++) { Val e; memcpy(&e, H_MEM + H_OBJ[l.h].off + i * sizeof(Val), sizeof e);
      if (!h_markable(e) || H_OBJ[e.h].mark) continue;
      H_OBJ[e.h].mark = 1;
      if (e.k == V_LIST) { if (h_nstackmark < 256) h_stackmark[h_nstackmark++] = e; else { H_OBJ[e.h].mark = 0; h_mark_val(e); } } }
  }
}
static uint32_t h_align(uint32_t n) { return (n + 7u) & ~7u; }
static void heap_collect(void) {
  for (int i = 1; i < HEAP_OBJS; i++) H_OBJ[i].mark = 0;
  for (int i = 0; i < 4; i++) h_mark_val(h_tmp[i]);
#ifndef YADO_ROOT_PLANT
  for (int i = 0; i < h_nroots; i++) h_mark_val(*H_ROOTS[i]);
#endif                                                    // planted fault: values held only by C roots are not marked
  if (h_mark_roots) h_mark_roots();
  // free the unreached (their generation moves on, so any copy of the handle reads STALE)
  for (int i = 1; i < HEAP_OBJS; i++) if (H_OBJ[i].kind != 255 && !H_OBJ[i].mark) {
    H_OBJ[i].kind = 255; H_OBJ[i].gen++; if (!H_OBJ[i].gen) H_OBJ[i].gen = 1; h_free_list[h_nfree++] = i; h_live_objs--; }
  // slide the live down, in order of where they sit (shell sort of handles by offset; no library sort)
  uint16_t *ord = H_ORD; int n = 0;
  for (int i = 1; i < HEAP_OBJS; i++) if (H_OBJ[i].kind != 255) ord[n++] = (uint16_t)i;
  for (int gap = n / 2; gap > 0; gap /= 2) for (int i = gap; i < n; i++) { uint16_t t = ord[i]; int j = i;
    while (j >= gap && H_OBJ[ord[j - gap]].off > H_OBJ[t].off) { ord[j] = ord[j - gap]; j -= gap; } ord[j] = t; }
  uint32_t top = 0, sum = 0;
  for (int i = 0; i < n; i++) { Obj *o = &H_OBJ[ord[i]]; uint32_t sz = h_align(o->len);
    if (o->off != top) { memmove(H_MEM + top, H_MEM + o->off, o->len); h_moved++; }
    o->off = top; o->cap = sz; top += sz; }
  for (int i = 1; i < HEAP_OBJS; i++) if (H_OBJ[i].kind != 255) sum += h_align(H_OBJ[i].len);
  h_top = top; h_collections++;
  if (top != sum || top > HEAP_BYTES || (uint32_t)n != h_live_objs) h_books_bad++;   // the books: used == Σ live sizes; live count agrees
}
static int h_room(uint32_t need) { return h_top + h_align(need) <= HEAP_BYTES && h_nfree > 0; }
static Val h_alloc(uint8_t kind, uint32_t len) {         // a new object, or the refusal FULL if collection can't make room
  if (!h_room(len)) heap_collect();
  if (!h_room(len)) return v_ref(RF_FULL, (int64_t)len);
  int i = h_free_list[--h_nfree]; Obj *o = &H_OBJ[i];
  o->kind = kind; o->mark = 0; o->off = h_top; o->len = len; o->cap = h_align(len); h_top += o->cap; h_live_objs++;
  Val v; memset(&v, 0, sizeof v); v.k = kind; v.h = (uint32_t)i; v.gen = o->gen; return v;
}
static Val v_str(const char *s, uint32_t n) { Val v = h_alloc(V_STR, n); if (v.k == V_STR && n) memcpy(h_ptr(v), s, n); return v; }
static Val v_cstr(const char *s) { return v_str(s, (uint32_t)strlen(s)); }
static Val v_rdg(Rdg r) { Val v = h_alloc(V_RDG, sizeof(Rdg)); if (v.k == V_RDG) memcpy(h_ptr(v), &r, sizeof r); return v; }
static Rdg v_rdg_get(Val v) { Rdg r; memcpy(&r, h_ptr(v), sizeof r); return r; }
static Val v_list(uint32_t n) { Val v = h_alloc(V_LIST, n * (uint32_t)sizeof(Val)); if (v.k == V_LIST && n) memset(h_ptr(v), 0, n * sizeof(Val)); return v; }
static uint32_t l_count(Val l) { return H_OBJ[l.h].len / (uint32_t)sizeof(Val); }
static Val l_get(Val l, uint32_t i) { Val e; memcpy(&e, H_MEM + H_OBJ[l.h].off + i * sizeof(Val), sizeof e); return e; }
static void l_set(Val l, uint32_t i, Val e) { memcpy(H_MEM + H_OBJ[l.h].off + i * sizeof(Val), &e, sizeof e); }
static int l_push(Val l, Val e);
static void l_add(Val *l, Val e) {                        // a list being built: if an element or the push fails, the whole list
  if (l->k != V_LIST) return;                             // becomes the refusal FULL. Never a list cut short without a word
#ifdef YADO_LIST_PLANT
  l_push(*l, e); return;                                  // planted fault: a failed push is ignored, the list comes back short
#endif
  if ((e.k == V_REF && e.rf == RF_FULL) || l_push(*l, e)) *l = v_ref(RF_FULL, 0);
}
static int l_push(Val l, Val e) {                        // grow in place if the slack allows, else move (the handle stays)
  Obj *o = &H_OBJ[l.h]; uint32_t need = o->len + (uint32_t)sizeof(Val);
  if (need <= o->cap) { memcpy(H_MEM + o->off + o->len, &e, sizeof e); o->len = need; return RF_OK; }
  uint32_t ncap = h_align(need + o->len / 2 + sizeof(Val));
  if (!h_room(ncap)) { ROOT(l); ROOT(e); heap_collect(); UNROOT(2); o = &H_OBJ[l.h]; }
  if (!h_room(ncap)) return RF_FULL;
  memcpy(H_MEM + h_top, H_MEM + o->off, o->len); o->off = h_top; o->cap = ncap; h_top += ncap;
  memcpy(H_MEM + o->off + o->len, &e, sizeof e); o->len = need; return RF_OK;
}
static Val v_substr(Val src, uint32_t off, uint32_t n) {  // bytes of a heap string into a new one: copied after the allocation, never before
  ROOT(src); Val v = h_alloc(V_STR, n); UNROOT(1); if (v.k == V_STR && n) memcpy(h_ptr(v), h_ptr(src) + off, n); return v;
}
#endif
