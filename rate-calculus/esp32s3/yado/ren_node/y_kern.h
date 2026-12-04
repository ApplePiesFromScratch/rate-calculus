// y_kern.h  YADO's kernel: places (processes) running KOTO in the flux, streams and pipes, commands, the shell.
// The flux (OS 4): the place whose due mark is least runs (OR = min); a step pushes its mark by weight × (C + L + drag)
// (AND = +) and carries the step's weight from the field into the place's history L. Giving the machine back vents a share
// of L; ending or a refusal vents all of it; past THETA a place reconfigures (keeps KAPPA/16, vents the rest).
// Books every latch: field + Σ L = G0. Pipes: written = read + held. No priorities, no time slices, no budgets.
#ifndef Y_KERN_H
#define Y_KERN_H
#include "koto.h"
#include "y_fs.h"

#ifndef NPLACE
#define NPLACE 10
#endif
#ifndef STACK
#define STACK 160
#endif
#define FRAMES 40
#ifndef NUNIT
#define NUNIT 6
#endif
#ifndef NSTREAM
#define NSTREAM 24
#endif
#define PIPE_CAP 512
enum { P_FREE = 0, P_RUN, P_WAIT, P_END };
enum { B_NONE = 0, B_CHILD, B_LINE, B_PIPE_R, B_PIPE_W, B_TICKS, B_MEM, B_APP, B_TTY_W, B_REMOTE, B_COLLECT };
static uint32_t tty_room(void);                           // the board (or desk): bytes the terminal can take now, as a tty's buffer
enum { S_NONE = 0, S_TTY, S_PIPE, S_BUF_OUT, S_BUF_IN, S_NULL };
enum { M_CODE = 0, M_FN, M_BUILTIN, M_REMOTE };                    // what a place starts as: compiled code, a call of a function, a builtin
typedef struct { uint16_t ret; uint16_t base; uint8_t fn, show; } Frame;
typedef struct { uint32_t when; uint32_t L, took; uint8_t out; } Flow;
typedef struct {
  uint8_t state, block, mode, is_shell, killed, emitting, pend_col, ending, show_result, detached, eof, pipe_gone; int id, parent; char name[24];
  Unit *u; uint16_t pc; int sp; Val st[STACK]; int fp; Frame fr[FRAMES]; uint16_t base;
  int fin, fout; Val args, pend, line, result; uint32_t pend_pos; int fnum, children[4], nchildren, run_flags, cap_stream;
  int64_t ticks_left; char cwd[FS_PATH]; uint16_t src_line; Flow fl; uint32_t steps;
  int ren_conv, ren_conv2; uint8_t ren_ready, ren_sent, ren_wake, ren_done; Val ren_ret;   // REN: a job's way (y_ren.h)
} Place;
typedef struct { uint8_t kind, used, refs, writers, readers, closed; char path[FS_PATH]; uint8_t append; Val buf; uint32_t rpos;   // closed: a pipe whose readers have all gone
  uint8_t ring[PIPE_CAP]; uint32_t head, wrote, read; } YStream;
typedef struct { uint32_t C, THETA, G0, S, KAPPA, VENT; } Rules;
static Place *PL; static Unit *UNITS; static YStream ST[NSTREAM];   // PL: NPLACE places, given at boot (on the S3 in PSRAM)
static uint8_t *STREAM_TMP;                                 // FS_MAXFILE bytes, given at boot: a file being written from a stream
static Rules RULES = {64, 12000, 60000, 4000, 8, 8};
static uint32_t field_beats, k_latches, k_recon, k_books_bad, k_pipe_books_bad, k_steps_all, k_roots_bad;
static int fg_place = -1;                                 // the place the keyboard's lines go to (and Ctrl-C stops)
static int next_id = 1;

// ---- what the board or the desk gives the kernel
static void tty_out(const char *s, int n, uint8_t colour);   // the screen and the serial port
static int tty_take_line(Val *line);                      // a finished line for the foreground reader? (1: yes)
static void tty_want_line(int place, const char *prompt);
static void app_edit_start(Place *p, const char *path);   // the editor (y_edit.h)
static int app_edit_busy(void);
static void tty_clear(void);
static void tty_colour(uint8_t c);
#define COL_TEXT 0
#define COL_REFUSE 1
#define COL_DIM 2
#define COL_PROMPT 3
#define COL_GOOD 4

// ---- values as text
static int fmt_val(Val v, char *o, int cap);
static int fmt_val(Val v, char *o, int cap) {
  if (cap < 2) { if (cap) o[0] = 0; return 0; }
  if (v.k == V_NUM) return n_print(v.x, o, cap);
  if (v.k == V_REF) { int n = snprintf(o, cap, "%s", REFUSAL_NAME[v.rf < RF_NREF ? v.rf : 0]); if (v.rf == RF_WHEN || ((v.rf == RF_FULL || v.rf == RF_LOST) && v.x.n)) n += snprintf(o + n, cap - n, " %lld", (long long)v.x.n);
  if (v.k == V_REF && v.rf == RF_DISAGREE && v.x.n) n += snprintf(o + n, cap - n, ": board %lld and board %lld", (long long)(v.x.n >> 16), (long long)(v.x.n & 0xFFFF)); return n < cap ? n : cap - 1; }
  if (!h_ok(v)) return snprintf(o, cap, "stale handle");
  if (v.k == V_STR) { uint32_t n = h_len(v); if (n > (uint32_t)cap - 1) n = cap - 1; memcpy(o, h_ptr(v), n); o[n] = 0; return (int)n; }
  if (v.k == V_RDG) { Rdg r = v_rdg_get(v); int n = snprintf(o, cap, "("); n += n_print(r.v, o + n, cap - n); n += snprintf(o + n, cap - n, "; "); n += n_print(r.r, o + n, cap - n); n += snprintf(o + n, cap - n, ")"); return n < cap ? n : cap - 1; }
  int n = snprintf(o, cap, "["); uint32_t c = l_count(v);
  for (uint32_t i = 0; i < c && n < cap - 8; i++) { if (i) n += snprintf(o + n, cap - n, ", "); Val e = l_get(v, i); if (e.k == V_STR && h_ok(e)) { o[n++] = '"'; n += fmt_val(e, o + n, cap - n - 2); o[n++] = '"'; o[n] = 0; } else n += fmt_val(e, o + n, cap - n); }
  n += snprintf(o + n, cap - n, "]"); return n < cap ? n : cap - 1;
}
static int is_empty(Val v) { if (v.k == V_STR) return h_ok(v) && h_len(v) == 0; if (v.k == V_LIST) return h_ok(v) && l_count(v) == 0; return 0; }
static int truthy(Val v) { if (v.k == V_NUM) return v.x.n != 0; if (v.k == V_STR || v.k == V_LIST) return h_ok(v) && h_len(v) > 0; if (v.k == V_RDG) return h_ok(v) && v_rdg_get(v).v.n != 0; return 0; }
static Val str_of(Val v) { if (v.k == V_STR) return v; static char b[512]; int n = fmt_val(v, b, sizeof b); return v_str(b, (uint32_t)n); }

// ---- streams
static int stream_new(uint8_t kind) { for (int i = 1; i < NSTREAM; i++) if (!ST[i].used) { memset(&ST[i], 0, sizeof(YStream)); ST[i].used = 1; ST[i].kind = kind; ST[i].refs = 1; return i; } return -1; }
static void stream_ref(int s) { if (s > 0) ST[s].refs++; }
static void stream_unref(int s) {
  if (s <= 0 || !ST[s].used) return;
  if (--ST[s].refs) return;
  if (ST[s].kind == S_BUF_OUT && ST[s].path[0] && ST[s].buf.k == V_STR && h_ok(ST[s].buf)) {   // a redirect lands in one atomic write
    uint32_t n = h_len(ST[s].buf); uint8_t *tmp = STREAM_TMP; if (n > FS_MAXFILE) n = FS_MAXFILE; memcpy(tmp, h_ptr(ST[s].buf), n);
    int r = ST[s].append ? fs_append(ST[s].path, tmp, n) : fs_put(ST[s].path, tmp, n);
    if (r) { char m[FS_PATH + 48]; int k = snprintf(m, sizeof m, "%s: not written (%s)\n", ST[s].path, REFUSAL_NAME[r]); tty_out(m, k, COL_REFUSE); } }   // never silent
  ST[s].used = 0;
}
static uint32_t pipe_held(int s) { return ST[s].wrote - ST[s].read; }
static Val buf_append(Val b, const char *s, uint32_t n, int *ok) {   // a growing string; s must be C memory, never the heap
  *ok = 1; if (b.k != V_STR || !h_ok(b)) { b = v_str(s, n); if (b.k != V_STR) *ok = 0; return b; }
  Obj *o = &H_OBJ[b.h]; if (o->len + n <= o->cap) { memcpy(H_MEM + o->off + o->len, s, n); o->len += n; return b; }
  uint32_t ncap = h_align(o->len + n + o->len / 2 + 32); if (!h_room(ncap)) { ROOT(b); heap_collect(); UNROOT(1); } o = &H_OBJ[b.h];
  if (!h_room(ncap)) { *ok = 0; return b; }
  memcpy(H_MEM + h_top, H_MEM + o->off, o->len); o->off = h_top; o->cap = ncap; h_top += ncap; memcpy(H_MEM + o->off + o->len, s, n); o->len += n; return b;
}
static Val buf_append_val(Val b, Val src, uint32_t off, uint32_t n, int *ok) {   // bytes of another heap string
  *ok = 1; ROOT(b); ROOT(src);
  if (b.k != V_STR || !h_ok(b)) { b = h_alloc(V_STR, n); if (b.k == V_STR) { if (n) memcpy(h_ptr(b), h_ptr(src) + off, n); } else *ok = 0; UNROOT(2); return b; }
  Obj *o = &H_OBJ[b.h];
  if (o->len + n > o->cap) { uint32_t ncap = h_align(o->len + n + o->len / 2 + 32); if (!h_room(ncap)) heap_collect(); o = &H_OBJ[b.h];
    if (!h_room(ncap)) { *ok = 0; UNROOT(2); return b; } memcpy(H_MEM + h_top, H_MEM + o->off, o->len); o->off = h_top; o->cap = ncap; h_top += ncap; }
  memcpy(H_MEM + o->off + o->len, h_ptr(src) + off, n); o->len += n; UNROOT(2); return b;
}
static int stream_write(int s, const char *b, uint32_t n, uint8_t colour) {   // bytes taken (a pipe may take fewer)
  if (s <= 0 || !ST[s].used) { if (s == 0) tty_out(b, (int)n, colour); return (int)n; }
  YStream *t = &ST[s];
  if (t->kind == S_TTY) { tty_out(b, (int)n, colour); return (int)n; }
  if (t->kind == S_NULL) return (int)n;
  if (t->kind == S_BUF_OUT) { int ok; t->buf = buf_append(t->buf, b, n, &ok); return ok ? (int)n : 0; }
  if (t->kind == S_PIPE) { if (t->closed) return (int)n; uint32_t room = PIPE_CAP - pipe_held(s), m = n < room ? n : room;
    for (uint32_t i = 0; i < m; i++) t->ring[(t->head + i) % PIPE_CAP] = (uint8_t)b[i]; t->head = (t->head + m) % PIPE_CAP; t->wrote += m; return (int)m; }
  return (int)n;
}
// ---- places
static Place *pl_of(int id) { for (int i = 0; i < NPLACE; i++) if (PL[i].state != P_FREE && PL[i].id == id) return &PL[i]; return 0; }
static Unit *unit_new(const char *path) { for (int i = 0; i < NUNIT; i++) if (!UNITS[i].used) { Unit *u = &UNITS[i]; u->used = 1; u->refs = 1; u->ncode = 0; u->nfns = 0; u->nglobals = 0; strncpy(u->path, path, 63); u->path[63] = 0; return u; } return 0; }
static void unit_unref(Unit *u) { if (u && !--u->refs) u->used = 0; }
static Place *pl_new(const char *name, Place *parent) {
  for (int i = 0; i < NPLACE; i++) if (PL[i].state == P_FREE) { Place *p = &PL[i]; memset(p, 0, sizeof *p);
    p->id = next_id++; p->parent = parent ? parent->id : 0; strncpy(p->name, name, 23); strcpy(p->cwd, parent ? parent->cwd : "/home"); p->state = P_RUN;
    p->fin = parent ? parent->fin : 0; p->fout = parent ? parent->fout : 0; stream_ref(p->fin); stream_ref(p->fout);
    p->args = v_ref(RF_NOSUCH, 0); p->pend = v_ref(RF_NOSUCH, 0); p->line = v_ref(RF_NOSUCH, 0); p->result = v_str("", 0); p->cap_stream = -1; p->fl.when = 0;
    p->ren_ret = v_str("", 0); p->ren_conv = parent && parent->mode != M_REMOTE ? parent->ren_conv : 0; return p; }
  return 0;
}
static int ren_say_stream(Place *p);
static const char *ren_shown_path(Place *p, const char *path);   // a job's cached file, named as the home knows it
static void place_say(Place *p, const char *s, uint8_t colour) { stream_write(p ? ren_say_stream(p) : 0, s, (uint32_t)strlen(s), colour); }   // the screen: for a job sent from the home, the home's screen (its output)
static void ren_place_ended(Place *p, Val result);
static void place_end(Place *p, Val result) {             // a place is done: its outputs close, its history goes back to the field
  ren_place_ended(p, result);
  p->result = result; p->state = P_END; p->block = B_NONE;
  field_beats += p->fl.L; p->fl.L = 0;
  if (p->fout > 0 && ST[p->fout].used && ST[p->fout].kind == S_PIPE && ST[p->fout].writers) ST[p->fout].writers--;   // every ending counts, a kill too
  if (p->fin > 0 && ST[p->fin].used && ST[p->fin].kind == S_PIPE && ST[p->fin].readers && !--ST[p->fin].readers) ST[p->fin].closed = 1;   // no one left to read
  stream_unref(p->fin); stream_unref(p->fout); p->fin = p->fout = -1;
  if (fg_place == p->id) fg_place = p->parent ? p->parent : -1;
  if (p->u) { unit_unref(p->u); p->u = 0; }
  if (!pl_of(p->parent) || p->parent == 0) p->state = P_FREE;   // nobody waits for it: gone at once
}

// ---- output from a running place: whole texts, resumable (a full pipe blocks the place until the reader takes some)
static int emit_text(Place *p, Val text, uint8_t colour) {  // 1 when all of text has gone out; 0: blocked, call again
  if (text.k != V_STR || !h_ok(text)) return 1;
  if (p->fout > 0 && ST[p->fout].used && ST[p->fout].kind == S_PIPE && ST[p->fout].closed) { p->pipe_gone = 1; return 1; }   // the reader has gone (as SIGPIPE)
  uint32_t n = h_len(text);
  while (p->pend_pos < n) { uint32_t m = n - p->pend_pos; if (m > 256) m = 256; char chunk[256]; memcpy(chunk, h_ptr(text) + p->pend_pos, m);
#ifdef YADO_TTY_PLANT
    if (0) {                                                 // planted fault: writers never wait for the terminal
#else
    if (p->fout == 0 || (p->fout > 0 && ST[p->fout].used && ST[p->fout].kind == S_TTY)) {   // the terminal: a writer waits for it, as on a tty
#endif
      uint32_t room = tty_room(); if (room == 0) { p->block = B_TTY_W; return 0; } if (m > room) m = room; }
    int took = stream_write(p->fout, chunk, m, colour); if (took <= 0) { p->block = B_PIPE_W; return 0; } p->pend_pos += (uint32_t)took; }
  p->pend_pos = 0; return 1;
}
static Val show_text(Val v) {                             // how a command's result is shown: a list one item per line
  int ok = 1;
  if (v.k == V_STR) { if (!h_ok(v) || !h_len(v)) return v_str("", 0); uint32_t n = h_len(v); if (h_ptr(v)[n - 1] == '\n') return v;
    Val c = v_substr(v, 0, n); if (c.k != V_STR) return c; return buf_append(c, "\n", 1, &ok); }
  if (v.k == V_LIST && h_ok(v)) { Val out = v_str("", 0); ROOT(v); ROOT(out); uint32_t c = l_count(v);
    for (uint32_t i = 0; i < c && ok; i++) { char b[512]; int n = fmt_val(l_get(v, i), b, sizeof b - 1); b[n++] = '\n'; out = buf_append(out, b, (uint32_t)n, &ok); }
    UNROOT(2); return out; }
  char b[512]; int n = fmt_val(v, b, sizeof b - 1); b[n++] = '\n'; return v_str(b, (uint32_t)n);
}

static int k_books(void);
static int ren_proxy_step(Place *p); static int ren_file_call(Place *p, int bi, Val *a, int n, Val *out); static int ren_map_path(Place *p, const char *path, char *out);
static void ren_latch(void);
#include "y_vm.h"

// ---- the flux
static uint32_t op_weight(uint8_t op) {
  switch (op) { case OP_NUM: case OP_STR: case OP_LGET: case OP_LSET: case OP_GGET: case OP_GSET: case OP_POP: case OP_DUP: case OP_JMP: case OP_JZ: case OP_JZK: case OP_JNZK: case OP_LINE: case OP_NOP: case OP_EMPTY: return 1;
    case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV: case OP_MOD: case OP_NEG: case OP_EQ: case OP_NE: case OP_LT: case OP_LE: case OP_GT: case OP_GE: case OP_NOT: return 3;
    case OP_RUN: return 40; case OP_CALLN: case OP_CALLB: return 12; case OP_GLOB: return 30; default: return 4; }
}
static int k_books(void) { uint32_t s = field_beats; for (int i = 0; i < NPLACE; i++) if (PL[i].state == P_RUN || PL[i].state == P_WAIT) s += PL[i].fl.L; return s == RULES.G0; }
static void k_vent(Place *p, uint32_t share16) { uint32_t v = p->fl.L * share16 / 16; p->fl.L -= v; field_beats += v; }
static void k_unblock(void) {                              // waits that have ended
  for (int i = 0; i < NPLACE; i++) { Place *p = &PL[i]; if (p->state != P_WAIT) continue;
    int go = 0;
    if (p->block == B_CHILD) { go = 1; for (int c = 0; c < p->nchildren; c++) { Place *ch = pl_of(p->children[c]); if (ch && ch->state != P_END) go = 0; } }
    else if (p->block == B_LINE) go = p->line.k == V_STR || p->eof;
    else if (p->block == B_PIPE_R) { YStream *t = &ST[p->fin]; go = !t->used || pipe_held(p->fin) > 0 || t->writers == 0 || t->kind != S_PIPE; }
    else if (p->block == B_PIPE_W) { YStream *t = &ST[p->fout]; go = !t->used || t->kind != S_PIPE || pipe_held(p->fout) < PIPE_CAP || t->closed; }
    else if (p->block == B_TICKS) go = p->ticks_left <= 0;
    else if (p->block == B_MEM) go = 1;                    // try again: the field may have room now
    else if (p->block == B_APP) go = !app_edit_busy();
    else if (p->block == B_TTY_W) go = tty_room() >= 256;
    else if (p->block == B_REMOTE) { go = p->ren_wake; p->ren_wake = 0; }
    else if (p->block == B_COLLECT) { Place *q = pl_of((int)p->ticks_left); go = !q || q->state == P_END; }
    if (go) { p->state = P_RUN; p->block = B_NONE; } }
}
static void k_latch(void) {
  k_latches++;
  k_unblock();
  for (int i = 0; i < NPLACE; i++) { PL[i].fl.took = 0; PL[i].fl.out = PL[i].state != P_RUN; }
  uint32_t beats = 0;
  while (beats < RULES.S) {
    int s = -1; uint32_t best = 0xFFFFFFFFu;
    for (int j = 0; j < NPLACE; j++) if (!PL[j].fl.out && PL[j].state == P_RUN && PL[j].fl.when < best) { best = PL[j].fl.when; s = j; }   // OR = min
    if (s < 0) break;
    Place *p = &PL[s]; uint32_t w = op_weight(p->u && p->pc < UNIT_CODE ? p->u->code[p->pc] : OP_NOP);   // the shell's pc 0xFFFE marks 'between lines': no code there to weigh
#ifdef YADO_FLUX_PLANT
    if (field_beats < w) break;                              // planted fault: past the field, wait instead of reconfiguring
#endif
    if (field_beats < w) { if (!p->fl.L) break; uint32_t keep = p->fl.L * RULES.KAPPA / 16; field_beats += p->fl.L - keep; p->fl.L = keep; k_recon++; continue; }   // past the field: reconfigure, don't wait
    field_beats -= w; p->fl.L += w;
    int gave_back = vm_step(p);
    if (h_nroots) { k_roots_bad++; h_nroots = 0; }       // every C root is let go by the end of a step: if not, it is counted, never carried
    beats += w; p->fl.took += w; k_steps_all++; p->steps++;
    p->fl.when += w * (RULES.C + p->fl.L);                  // AND = +
    if (p->state == P_END || p->state == P_FREE) { field_beats += p->fl.L; p->fl.L = 0; p->fl.out = 1; }
    else if (p->state == P_WAIT || gave_back) { p->fl.out = 1; k_vent(p, RULES.VENT); }
#ifndef YADO_FLUX_PLANT
    if (p->fl.L > RULES.THETA) { uint32_t keep = p->fl.L * RULES.KAPPA / 16; field_beats += p->fl.L - keep; p->fl.L = keep; k_recon++; p->fl.when = best; }
#endif
  }
  uint32_t m = 0xFFFFFFFFu; for (int j = 0; j < NPLACE; j++) if (PL[j].state == P_RUN && PL[j].fl.when < m) m = PL[j].fl.when;
  if (m == 0xFFFFFFFFu) m = 0;
  for (int j = 0; j < NPLACE; j++) PL[j].fl.when = PL[j].fl.when > m ? PL[j].fl.when - m : 0;   // no banked credit
  for (int j = 0; j < NPLACE; j++) if (PL[j].state == P_FREE && PL[j].fl.L) { field_beats += PL[j].fl.L; PL[j].fl.L = 0; }
  for (int j = 0; j < NPLACE; j++) if (PL[j].state == P_WAIT && PL[j].block == B_TICKS) PL[j].ticks_left -= 1;
  ren_latch();
  if (!k_books()) k_books_bad++;
  for (int s2 = 1; s2 < NSTREAM; s2++) if (ST[s2].used && ST[s2].kind == S_PIPE && ST[s2].wrote - ST[s2].read > PIPE_CAP) k_pipe_books_bad++;
}
// ---- roots for the heap: everything any place, stream or unit holds
static void k_mark_roots(void) {
  for (int i = 0; i < NPLACE; i++) { Place *p = &PL[i]; if (p->state == P_FREE) continue;
    for (int k = 0; k < p->sp; k++) h_mark_val(p->st[k]);
    h_mark_val(p->args); h_mark_val(p->pend); h_mark_val(p->line); h_mark_val(p->result); h_mark_val(p->ren_ret); }
  for (int i = 0; i < NUNIT; i++) if (UNITS[i].used) for (int g = 0; g < UNITS[i].nglobals; g++) h_mark_val(UNITS[i].globals[g]);
  for (int s = 1; s < NSTREAM; s++) if (ST[s].used) h_mark_val(ST[s].buf);
}
static void k_init(uint8_t *heap_mem, Unit *units) {
  heap_init(heap_mem); h_mark_roots = k_mark_roots; UNITS = units; memset(UNITS, 0, sizeof(Unit) * NUNIT);
  memset(PL, 0, sizeof(Place) * NPLACE); memset(ST, 0, sizeof ST); field_beats = RULES.G0;
}
#endif
