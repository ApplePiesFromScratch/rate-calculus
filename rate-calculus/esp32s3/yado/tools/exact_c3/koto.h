// koto.h  KOTO (言, word): YADO's language, compiled on the deck to bytecode.
// One language for the shell and for programs. A line that starts with a word is a command, as in any Unix shell:
//   ls /home | grep notes > /tmp/list &
// Expressions follow let, if, while, for, return, and sit inside ( ) or start a line:
//   let x = 3/4 + 1.25        # exact: 2
//   let p = (3; 1)            # a reading (value; rate): the book's isolate
//   fn sq a { return a * a }  # * on readings is mix
// Words: a bare word is a string; $x is a value; $(cmd) is a command's output; "a $x ${expr}" interpolates; 'raw'.
#ifndef KOTO_H
#define KOTO_H
#include <string.h>
#include "y_heap.h"

#ifndef UNIT_CODE
#ifndef UNIT_CODE
#define UNIT_CODE 12288
#endif
#endif
#ifndef UNIT_FNS
#define UNIT_FNS 48
#endif
#ifndef UNIT_GLOBALS
#define UNIT_GLOBALS 96
#endif
#define FN_LOCALS 32
enum {
  OP_HALT = 0, OP_NUM, OP_STR, OP_LGET, OP_LSET, OP_GGET, OP_GSET, OP_POP, OP_DUP,
  OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD, OP_NEG, OP_NOT, OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE,
  OP_JMP, OP_JZ, OP_JZK, OP_JNZK, OP_LIST, OP_INDEX, OP_SETIDX, OP_RDG, OP_CALLN, OP_CALLF, OP_CALLB,
  OP_RET, OP_ITERPREP, OP_ITERNEXT, OP_INTERP, OP_GLOB, OP_RUN, OP_SHOW, OP_EMPTY, OP_LINE, OP_NOP, OP_COUNT
};
enum { RUN_CAPTURE = 1, RUN_BG = 2, RUN_OUT = 4, RUN_APPEND = 8, RUN_IN = 16, RUN_SHOW = 32 };
typedef struct { char name[24]; uint16_t entry; uint8_t nparams, nlocals; } Fn;
typedef struct {
  uint8_t used; uint8_t refs; char path[64];
  uint8_t code[UNIT_CODE]; uint16_t ncode;
  Fn fns[UNIT_FNS]; int nfns;
  char gname[UNIT_GLOBALS][16]; Val globals[UNIT_GLOBALS]; int nglobals;
} Unit;

typedef struct {
  const char *s; int pos, len, line; Unit *u; int err, err_line; char msg[72];
  int in_fn, fn_index; char lname[FN_LOCALS][16]; int nlocals;
  int loop; uint16_t brk[8][24]; int nbrk[8]; uint16_t cont[8]; uint8_t loop_is_for[8];
  int defined_fn;                                         // did this text define a function? (the shell keeps its code then)
  int interactive;                                        // typed at the shell: a bare call shows its value
} Comp;

static void c_err(Comp *c, const char *m) { if (!c->err) { c->err = 1; c->err_line = c->line; strncpy(c->msg, m, sizeof c->msg - 1); c->msg[sizeof c->msg - 1] = 0; } }
static void emit8(Comp *c, int b) { if (c->u->ncode >= UNIT_CODE - 1) { c_err(c, "program too long for its unit"); return; } c->u->code[c->u->ncode++] = (uint8_t)b; }
static void emit16(Comp *c, int v) { emit8(c, v & 255); emit8(c, (v >> 8) & 255); }
static void patch16(Comp *c, uint16_t at, int v) { c->u->code[at] = (uint8_t)(v & 255); c->u->code[at + 1] = (uint8_t)((v >> 8) & 255); }
static void emit_num(Comp *c, Num x) { emit8(c, OP_NUM); for (int i = 0; i < 8; i++) emit8(c, (int)((uint64_t)x.n >> (8 * i)) & 255); for (int i = 0; i < 8; i++) emit8(c, (int)((uint64_t)x.d >> (8 * i)) & 255); }
static void emit_str(Comp *c, const char *s, int n) { emit8(c, OP_STR); emit16(c, n); for (int i = 0; i < n; i++) emit8(c, (uint8_t)s[i]); }
static void emit_name(Comp *c, const char *s, int n) { emit16(c, n); for (int i = 0; i < n; i++) emit8(c, (uint8_t)s[i]); }   // a name after an op: length, bytes (no op of its own)

// ---- characters
static int c_peek(Comp *c) { return c->pos < c->len ? (uint8_t)c->s[c->pos] : 0; }
static int c_peek2(Comp *c) { return c->pos + 1 < c->len ? (uint8_t)c->s[c->pos + 1] : 0; }
static int is_alpha(int ch) { return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_'; }
static int is_digit(int ch) { return ch >= '0' && ch <= '9'; }
static int is_alnum(int ch) { return is_alpha(ch) || is_digit(ch); }
static void c_space(Comp *c) {                          // spaces, tabs, comments, and a backslash-newline (line continues)
  for (;;) { int ch = c_peek(c);
    if (ch == ' ' || ch == '\t' || ch == '\r') c->pos++;
    else if (ch == '\\' && c_peek2(c) == '\n') { c->pos += 2; c->line++; }
    else if (ch == '#') { while (c->pos < c->len && c->s[c->pos] != '\n') c->pos++; }
    else return; } }
static void c_newlines(Comp *c) { for (;;) { c_space(c); int ch = c_peek(c); if (ch == '\n' || ch == ';') { if (ch == '\n') c->line++; c->pos++; } else return; } }
static int c_word_is(Comp *c, const char *w) {          // is the next bare word exactly w? (doesn't consume)
  c_space(c); int n = (int)strlen(w); if (c->pos + n > c->len || strncmp(c->s + c->pos, w, n)) return 0;
  return !is_alnum(c->pos + n < c->len ? c->s[c->pos + n] : 0);
}
static int c_take_word(Comp *c, const char *w) { if (!c_word_is(c, w)) return 0; c->pos += (int)strlen(w); return 1; }
static int c_take(Comp *c, int ch) { c_space(c); if (c_peek(c) == ch) { c->pos++; return 1; } return 0; }
static int c_name(Comp *c, char *out, int cap) { c_space(c); int n = 0; if (!is_alpha(c_peek(c))) return 0; while (is_alnum(c_peek(c))) { if (n < cap - 1) out[n++] = (char)c->s[c->pos]; c->pos++; } out[n] = 0; return n; }

// ---- names: locals of the function being compiled, else the unit's globals
static int c_local(Comp *c, const char *n) { for (int i = 0; i < c->nlocals; i++) if (!strcmp(c->lname[i], n)) return i; return -1; }
static int c_global(Comp *c, const char *n, int make) {
  for (int i = 0; i < c->u->nglobals; i++) if (!strcmp(c->u->gname[i], n)) return i;
  if (!make) return -1; if (c->u->nglobals >= UNIT_GLOBALS) { c_err(c, "too many names"); return 0; }
  int i = c->u->nglobals++; strncpy(c->u->gname[i], n, 15); c->u->gname[i][15] = 0; c->u->globals[i] = v_ref(RF_NOSUCH, 0); return i;
}
static void c_get(Comp *c, const char *n) { int l = c->in_fn ? c_local(c, n) : -1; if (l >= 0) { emit8(c, OP_LGET); emit8(c, l); return; } emit8(c, OP_GGET); emit8(c, c_global(c, n, 1)); }
static void c_set(Comp *c, const char *n, int declare) {
  if (c->in_fn) { int l = c_local(c, n);
    if (l < 0 && (declare || c_global(c, n, 0) < 0)) { if (c->nlocals >= FN_LOCALS) { c_err(c, "too many local names"); return; } l = c->nlocals++; strncpy(c->lname[l], n, 15); c->lname[l][15] = 0; }
    if (l >= 0) { emit8(c, OP_LSET); emit8(c, l); return; } }
  emit8(c, OP_GSET); emit8(c, c_global(c, n, 1));
}

// ---- expressions
static void c_expr(Comp *c);
static void c_command_words(Comp *c, int *count);
static void c_run_tail(Comp *c, int flags_in);
static void c_capture(Comp *c) {                          // $( a | b > f ): the whole pipeline's output, as text
  int cnt = 0; c_command_words(c, &cnt); emit8(c, OP_LIST); emit8(c, cnt); c_run_tail(c, RUN_CAPTURE); if (!c_take(c, ')')) c_err(c, ") expected"); }
static void c_string(Comp *c, int quote) {                // after the opening quote; interpolates $name and ${expr} in "..."
  int parts = 0; char buf[256]; int n = 0;
  for (;;) {
    int ch = c_peek(c); if (!ch) { c_err(c, "a string is not closed"); return; }
    c->pos++;
    if (ch == quote) break;
    if (ch == '\n') c->line++;
    if (quote == '"' && ch == '\\') { int e = c_peek(c); c->pos++; ch = e == 'n' ? '\n' : e == 't' ? '\t' : e == 'e' ? 27 : e; }
    else if (quote == '"' && ch == '$' && (is_alpha(c_peek(c)) || c_peek(c) == '{' || c_peek(c) == '(')) {
      if (n) { emit_str(c, buf, n); parts++; n = 0; }
      if (c_peek(c) == '{') { c->pos++; c_expr(c); if (!c_take(c, '}')) c_err(c, "} expected"); }
      else if (c_peek(c) == '(') { c->pos++; c_capture(c); }
      else { char nm[24]; c_name(c, nm, sizeof nm); c_get(c, nm); }
      parts++; continue;
    }
    if (n < (int)sizeof buf) buf[n++] = (char)ch; else { emit_str(c, buf, n); parts++; n = 0; buf[n++] = (char)ch; }
  }
  if (n || !parts) { emit_str(c, buf, n); parts++; }
  if (parts > 1) { emit8(c, OP_INTERP); emit8(c, parts); }
}
static void c_number(Comp *c) {
  int st = c->pos; while (is_digit(c_peek(c))) c->pos++;
  if (c_peek(c) == '.' && is_digit(c_peek2(c))) { c->pos++; while (is_digit(c_peek(c))) c->pos++; }
  Num x; if (n_parse(c->s + st, c->pos - st, &x)) { c_err(c, "number too wide"); return; } emit_num(c, x);
}
static void c_args(Comp *c, int *argc) { *argc = 0; if (c_take(c, ')')) return; do { c_expr(c); (*argc)++; } while (c_take(c, ',')); if (!c_take(c, ')')) c_err(c, ") expected"); }
static void c_atom(Comp *c) {
  c_space(c); int ch = c_peek(c);
  if (is_digit(ch)) { c_number(c); return; }
  if (ch == '"' || ch == '\'') { c->pos++; c_string(c, ch); return; }
  if (ch == '(') { c->pos++; c_expr(c); if (c_take(c, ';')) { c_expr(c); emit8(c, OP_RDG); } if (!c_take(c, ')')) c_err(c, ") expected"); return; }
  if (ch == '[') { c->pos++; int n = 0; c_newlines(c); if (!c_take(c, ']')) { do { c_newlines(c); c_expr(c); n++; c_newlines(c); } while (c_take(c, ',')); if (!c_take(c, ']')) c_err(c, "] expected"); }
    emit8(c, OP_LIST); emit8(c, n); return; }
  if (ch == '$') { c->pos++;
    if (c_peek(c) == '(') { c->pos++; c_capture(c); return; }
    if (c_peek(c) == '{') { c->pos++; c_expr(c); if (!c_take(c, '}')) c_err(c, "} expected after ${"); return; }   // ${expr}, in a bare word as in a string
    if (is_digit(c_peek(c)) && c_peek(c) != '0') { int d = c_peek(c) - '0'; c->pos++; c_get(c, "args"); emit_num(c, n_int(d - 1)); emit8(c, OP_INDEX); return; }   // $1 is args[0]
    char nm[24]; if (!c_name(c, nm, sizeof nm)) { c_err(c, "a name after $"); return; } c_get(c, nm); return; }
  char nm[24];
  if (c_name(c, nm, sizeof nm)) {
    if (!strcmp(nm, "true")) { emit_num(c, n_int(1)); return; } if (!strcmp(nm, "false")) { emit_num(c, n_int(0)); return; }
    if (c_peek(c) == '(') { c->pos++; int argc; c_args(c, &argc); emit8(c, OP_CALLN); emit8(c, argc); emit_name(c, nm, (int)strlen(nm)); return; }
    c_get(c, nm); return; }
  c_err(c, "a value was expected here");
}
static void c_postfix(Comp *c) { c_atom(c); while (c->pos < c->len && c->s[c->pos] == '[') { c->pos++; c_expr(c); if (!c_take(c, ']')) c_err(c, "] expected"); emit8(c, OP_INDEX); } }
static void c_unary(Comp *c) { c_space(c); if (c_peek(c) == '-' && !is_digit(c_peek2(c))) { c->pos++; c_unary(c); emit8(c, OP_NEG); return; }
  if (c_peek(c) == '-') { c->pos++; c_unary(c); emit8(c, OP_NEG); return; } c_postfix(c); }
static void c_term(Comp *c) { c_unary(c); for (;;) { c_space(c); int ch = c_peek(c); if (ch == '*') { c->pos++; c_unary(c); emit8(c, OP_MUL); } else if (ch == '/') { c->pos++; c_unary(c); emit8(c, OP_DIV); } else if (ch == '%') { c->pos++; c_unary(c); emit8(c, OP_MOD); } else return; } }
static void c_sum(Comp *c) { c_term(c); for (;;) { c_space(c); int ch = c_peek(c); if (ch == '+') { c->pos++; c_term(c); emit8(c, OP_ADD); } else if (ch == '-') { c->pos++; c_term(c); emit8(c, OP_SUB); } else return; } }
static void c_cmp(Comp *c) {
  c_sum(c); c_space(c); int a = c_peek(c), b = c_peek2(c), op = -1, w = 1;
  if (a == '=' && b == '=') { op = OP_EQ; w = 2; } else if (a == '!' && b == '=') { op = OP_NE; w = 2; } else if (a == '<' && b == '=') { op = OP_LE; w = 2; }
  else if (a == '>' && b == '=') { op = OP_GE; w = 2; } else if (a == '<') op = OP_LT; else if (a == '>') op = OP_GT;
  if (op < 0) return; c->pos += w; c_sum(c); emit8(c, op);
}
static void c_not(Comp *c) { if (c_take_word(c, "not")) { c_not(c); emit8(c, OP_NOT); return; } c_cmp(c); }
static void c_and(Comp *c) { c_not(c); while (c_take_word(c, "and")) { emit8(c, OP_JZK); uint16_t at = c->u->ncode; emit16(c, 0); emit8(c, OP_POP); c_not(c); patch16(c, at, c->u->ncode); } }
static void c_expr(Comp *c) { c_and(c); while (c_take_word(c, "or")) { emit8(c, OP_JNZK); uint16_t at = c->u->ncode; emit16(c, 0); emit8(c, OP_POP); c_and(c); patch16(c, at, c->u->ncode); } }

// ---- command words: a word is one or more parts with no space between (bare text, $x, $(cmd), "str", 'raw', (expr))
static int is_word_end(int ch) { return !ch || ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == ';' || ch == '|' || ch == '&' || ch == '<' || ch == '>' || ch == ')' || ch == '{' || ch == '}'; }
static int c_word(Comp *c) {                              // emits one word's value; 0 if there was none
  c_space(c); int parts = 0, glob = 0;
  while (!is_word_end(c_peek(c))) {
    int ch = c_peek(c);
    if (ch == '"' || ch == '\'') { c->pos++; c_string(c, ch); parts++; continue; }
    if (ch == '$') { c_atom(c); parts++; continue; }
    if (ch == '(') { c->pos++; c_expr(c); if (c_take(c, ';')) { c_expr(c); emit8(c, OP_RDG); } if (!c_take(c, ')')) c_err(c, ") expected"); parts++; continue; }
    if (is_alpha(ch)) { int q = c->pos; while (q < c->len && is_alnum(c->s[q])) q++;      // name(...) in a word: a call
      if (q < c->len && c->s[q] == '(' && q - c->pos < 24) { char nm[24]; int L = q - c->pos; memcpy(nm, c->s + c->pos, L); nm[L] = 0; c->pos = q + 1; int argc; c_args(c, &argc);
        emit8(c, OP_CALLN); emit8(c, argc); emit_name(c, nm, L); parts++; continue; } }
    char buf[128]; int n = 0;
    if (ch == '~' && !parts && (c_peek2(c) == '/' || is_word_end(c_peek2(c)))) { c->pos++; strcpy(buf, "/home"); n = 5; }
    while (!is_word_end(c_peek(c)) && c_peek(c) != '"' && c_peek(c) != '\'' && c_peek(c) != '$' && c_peek(c) != '(') {
      int k = c_peek(c); if (k == '*' || k == '?') glob = 1;
      if (k == '\\' && c_peek2(c)) { c->pos++; k = c_peek(c); }
      if (n < (int)sizeof buf) buf[n++] = (char)k; c->pos++; }
    emit_str(c, buf, n); parts++;
  }
  if (parts > 1) { emit8(c, OP_INTERP); emit8(c, parts); }
  if (glob && parts) emit8(c, OP_GLOB);
  return parts > 0;
}
static void c_command_words(Comp *c, int *count) { *count = 0; while (c_word(c)) (*count)++; if (!*count) c_err(c, "a command was expected"); }
static void c_run_tail(Comp *c, int flags_in) {           // after the first stage's words: more stages, redirections, &
  int stages = 1, flags = flags_in;
  for (;;) { c_space(c);
    if (c_peek(c) == '|') { c->pos++; c_newlines(c); int cnt = 0; c_command_words(c, &cnt); emit8(c, OP_LIST); emit8(c, cnt); stages++; continue; }
    break; }
  c_space(c);
  if (c_peek(c) == '>' ) { c->pos++; if (c_peek(c) == '>') { c->pos++; flags |= RUN_APPEND; } flags |= RUN_OUT; if (!c_word(c)) c_err(c, "a file name after >"); }
  else if (c_peek(c) == '<') { c->pos++; flags |= RUN_IN; if (!c_word(c)) c_err(c, "a file name after <"); }
  c_space(c); if (c_peek(c) == '&' ) { c->pos++; flags |= RUN_BG; }
  emit8(c, OP_RUN); emit8(c, stages); emit8(c, flags);
}

// ---- statements
static void c_block(Comp *c);
static void c_statement(Comp *c);
static void c_loop_begin(Comp *c, uint16_t cont, int is_for) { if (c->loop >= 8) { c_err(c, "loops nested too deep"); return; } c->cont[c->loop] = cont; c->nbrk[c->loop] = 0; c->loop_is_for[c->loop] = (uint8_t)is_for; c->loop++; }
static void c_loop_end(Comp *c, uint16_t brk_to) { c->loop--; for (int i = 0; i < c->nbrk[c->loop]; i++) patch16(c, c->brk[c->loop][i], brk_to); }
static int c_line_starts_expr(Comp *c) { c_space(c); int ch = c_peek(c); return is_digit(ch) || ch == '(' || ch == '[' || (ch == '-' && (is_digit(c_peek2(c)) || c_peek2(c) == '(')) || ch == '=' || ch == '"' || ch == '\''; }
static void c_statement(Comp *c) {
  c_space(c); int ch = c_peek(c); if (!ch || ch == '\n' || ch == ';' || ch == '}') return;
  emit8(c, OP_LINE); emit16(c, c->line);
  if (c_take_word(c, "let")) { char nm[24]; if (!c_name(c, nm, sizeof nm)) { c_err(c, "a name after let"); return; } if (!c_take(c, '=')) { c_err(c, "= expected"); return; } c_expr(c); c_set(c, nm, 1); return; }
  if (c_take_word(c, "if")) {
    uint16_t ends[16]; int ne = 0;
    c_expr(c); emit8(c, OP_JZ); uint16_t jz = c->u->ncode; emit16(c, 0); c_block(c);
    for (;;) { int save = c->pos, sl = c->line; c_newlines(c);
      if (c_take_word(c, "elif")) { emit8(c, OP_JMP); if (ne < 16) ends[ne++] = c->u->ncode; emit16(c, 0); patch16(c, jz, c->u->ncode); c_expr(c); emit8(c, OP_JZ); jz = c->u->ncode; emit16(c, 0); c_block(c); continue; }
      if (c_take_word(c, "else")) { emit8(c, OP_JMP); if (ne < 16) ends[ne++] = c->u->ncode; emit16(c, 0); patch16(c, jz, c->u->ncode); jz = 0; c_block(c); break; }
      c->pos = save; c->line = sl; break; }
    if (jz) patch16(c, jz, c->u->ncode);
    for (int i = 0; i < ne; i++) patch16(c, ends[i], c->u->ncode);
    return; }
  if (c_take_word(c, "while")) { uint16_t top = c->u->ncode; c_expr(c); emit8(c, OP_JZ); uint16_t jz = c->u->ncode; emit16(c, 0);
    c_loop_begin(c, top, 0); c_block(c); emit8(c, OP_JMP); emit16(c, top); patch16(c, jz, c->u->ncode); c_loop_end(c, c->u->ncode); return; }
  if (c_take_word(c, "for")) { char nm[24]; if (!c_name(c, nm, sizeof nm)) { c_err(c, "a name after for"); return; } if (!c_take_word(c, "in")) { c_err(c, "in expected"); return; }
    c_expr(c); emit8(c, OP_ITERPREP);
    int l = -1, g = -1; if (c->in_fn) { l = c_local(c, nm); if (l < 0 && c->nlocals < FN_LOCALS) { l = c->nlocals++; strncpy(c->lname[l], nm, 15); c->lname[l][15] = 0; } } else g = c_global(c, nm, 1);
    uint16_t top = c->u->ncode; emit8(c, OP_ITERNEXT); emit8(c, l >= 0 ? 1 : 0); emit8(c, l >= 0 ? l : g); uint16_t ex = c->u->ncode; emit16(c, 0);
    c_loop_begin(c, top, 1); c_block(c); emit8(c, OP_JMP); emit16(c, top);
    uint16_t brk = c->u->ncode; emit8(c, OP_POP); emit8(c, OP_POP); patch16(c, ex, c->u->ncode); c_loop_end(c, brk); return; }
  if (c_take_word(c, "fn")) {
    if (c->in_fn) { c_err(c, "a function inside a function"); return; }
    char nm[24]; if (!c_name(c, nm, sizeof nm)) { c_err(c, "a name after fn"); return; }
    int fi = -1; for (int i = 0; i < c->u->nfns; i++) if (!strcmp(c->u->fns[i].name, nm)) fi = i;
    if (fi < 0) { if (c->u->nfns >= UNIT_FNS) { c_err(c, "too many functions"); return; } fi = c->u->nfns++; }
    emit8(c, OP_JMP); uint16_t over = c->u->ncode; emit16(c, 0);
    Fn *f = &c->u->fns[fi]; strncpy(f->name, nm, 23); f->name[23] = 0; f->entry = c->u->ncode;
    c->in_fn = 1; c->fn_index = fi; c->nlocals = 0; int np = 0; char pn[24];
    while (c_name(c, pn, sizeof pn)) { if (c->nlocals < FN_LOCALS) { strncpy(c->lname[c->nlocals], pn, 15); c->lname[c->nlocals][15] = 0; c->nlocals++; np++; } }
    f->nparams = (uint8_t)np; c_block(c); emit8(c, OP_EMPTY); emit8(c, OP_RET);
    f->nlocals = (uint8_t)c->nlocals; c->in_fn = 0; patch16(c, over, c->u->ncode); c->defined_fn = 1; return; }
  if (c_take_word(c, "return")) { c_space(c); int k = c_peek(c); if (!k || k == '\n' || k == ';' || k == '}') emit8(c, OP_EMPTY); else c_expr(c); emit8(c, OP_RET); return; }
  if (c_take_word(c, "break")) { if (!c->loop) { c_err(c, "break outside a loop"); return; } emit8(c, OP_JMP); int L = c->loop - 1; if (c->nbrk[L] < 24) c->brk[L][c->nbrk[L]++] = c->u->ncode; emit16(c, 0); return; }
  if (c_take_word(c, "next")) { if (!c->loop) { c_err(c, "next outside a loop"); return; } emit8(c, OP_JMP); emit16(c, c->cont[c->loop - 1]); return; }
  // name = expr   (an assignment), unless it is "==": checked by looking past the name
  { int save = c->pos; char nm[24];
    if (c_name(c, nm, sizeof nm)) { c_space(c);
      if (c_peek(c) == '=' && c_peek2(c) != '=') { c->pos++; c_expr(c); c_set(c, nm, 0); return; }
      if (c_peek(c) == '[') { int s2 = c->pos; int depth = 0; while (c->pos < c->len) { int k = c->s[c->pos++]; if (k == '[') depth++; else if (k == ']' && --depth == 0) break; }
        c_space(c); int isset = c_peek(c) == '=' && c_peek2(c) != '='; c->pos = s2;
        if (isset) { c_get(c, nm); c->pos++; c_expr(c); if (!c_take(c, ']')) c_err(c, "] expected"); if (!c_take(c, '=')) c_err(c, "= expected"); c_expr(c); emit8(c, OP_SETIDX); return; } } }
    c->pos = save; }
  if (c_line_starts_expr(c)) { c_take(c, '='); c_expr(c); emit8(c, OP_SHOW); return; }
  { int save = c->pos; char nm[24];                       // a known name followed by an operator (or nothing): an expression
    if (c_name(c, nm, sizeof nm)) { int known = (c->in_fn && c_local(c, nm) >= 0) || c_global(c, nm, 0) >= 0; c_space(c); int ch = c_peek(c);
      int op = ch && strchr("+-*/%<>!=[", ch) != 0, end = !ch || ch == '\n' || ch == ';' || ch == '}';
      c->pos = save; if (known && (op || end)) { c_expr(c); emit8(c, c->interactive ? OP_SHOW : OP_POP); return; } }
    c->pos = save; }
  { int q = c->pos; while (q < c->len && is_alnum(c->s[q])) q++;
    if (q > c->pos && q < c->len && c->s[q] == '(' && is_alpha(c->s[c->pos])) { c_expr(c); emit8(c, c->interactive ? OP_SHOW : OP_POP); return; } }
  int cnt = 0; c_command_words(c, &cnt); emit8(c, OP_LIST); emit8(c, cnt); c_run_tail(c, RUN_SHOW);
}
static void c_block(Comp *c) {
  c_space(c); if (!c_take(c, '{')) { c_err(c, "{ expected"); return; }
  for (;;) { c_newlines(c); if (c->err) return; if (c_take(c, '}')) return; if (!c_peek(c)) { c_err(c, "} expected"); return; } c_statement(c);
    c_space(c); int ch = c_peek(c); if (ch != '\n' && ch != ';' && ch != '}' && ch) { c_err(c, "one statement per line (or ;)"); return; } }
}
// compile text into unit u, appending. Returns the entry point, or -1 with c->msg set.
static int koto_compile_i(Unit *u, const char *src, int len, Comp *c, int interactive);
static int koto_compile(Unit *u, const char *src, int len, Comp *c) { return koto_compile_i(u, src, len, c, 0); }
static int koto_compile_i(Unit *u, const char *src, int len, Comp *c, int interactive) {
  memset(c, 0, sizeof *c); c->interactive = interactive; c->s = src; c->len = len; c->u = u; c->line = 1;
  int entry = u->ncode;
  for (;;) { c_newlines(c); if (c->err || !c_peek(c)) break; c_statement(c); if (c->err) break;
    c_space(c); int ch = c_peek(c); if (ch && ch != '\n' && ch != ';') { if (ch == '}') c_err(c, "} without {"); else c_err(c, "one statement per line (or ;)"); break; } }
  emit8(c, OP_HALT);
  return c->err ? -1 : entry;
}
#endif
