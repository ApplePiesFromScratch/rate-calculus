// y_vm.h  the KOTO machine: one op per step, and the builtins. Included by y_kern.h.
// A refusal is a value: it flows through arithmetic and prints by name. Only where a decision must be made on it
// (if, while, an index) does it stop the program, with its line, because there is nothing to decide on.
#ifndef Y_VM_H
#define Y_VM_H

// ---- paths: absolute, with . and .. resolved, ~ meaning /home
static void abs_path(Place *p, const char *in, char *out) {
  char tmp[2 * FS_PATH]; if (in[0] == '/') strncpy(tmp, in, sizeof tmp - 1); else if (in[0] == '~') { strcpy(tmp, "/home"); strncat(tmp, in + 1, sizeof tmp - 7); }
  else { strncpy(tmp, p->cwd, sizeof tmp - 1); strncat(tmp, "/", sizeof tmp - strlen(tmp) - 1); strncat(tmp, in, sizeof tmp - strlen(tmp) - 1); }
  tmp[sizeof tmp - 1] = 0;
  char *parts[32]; int np = 0; char *save = tmp;
  for (char *t = save; *t;) { while (*t == '/') *t++ = 0; if (!*t) break; char *st = t; while (*t && *t != '/') t++; if (*t) *t++ = 0;   // cut the part off before naming it
    if (!strcmp(st, ".")) continue; if (!strcmp(st, "..")) { if (np) np--; continue; } if (np < 32) parts[np++] = st; }
  int n = 0; out[0] = 0;
  for (int i = 0; i < np && n < FS_PATH - 2; i++) { out[n++] = '/'; int L = (int)strlen(parts[i]); if (n + L >= FS_PATH - 1) L = FS_PATH - 2 - n; memcpy(out + n, parts[i], L); n += L; }
  if (!n) out[n++] = '/'; out[n] = 0;
}
static int targ(Val v, char *o, int cap) { return fmt_val(v, o, cap); }
static Val num_or_ref(int r, Num x) { return r ? v_ref(r, 0) : v_num(x); }
static Rdg as_rdg(Val v) { Rdg r; if (v.k == V_RDG) return v_rdg_get(v); r.v = v.x; r.r = n_int(0); return r; }   // a plain number is (c; 0)
static Val vm_arith(int op, Val a, Val b) {
  if (a.k == V_REF) return a; if (b.k == V_REF) return b;
  if ((a.k == V_STR || b.k == V_STR) && op == OP_ADD) { ROOT(a); ROOT(b); Val sa = str_of(a); ROOT(sa); Val sb = str_of(b); ROOT(sb); int ok = 1;
    Val c = sa.k == V_STR ? v_substr(sa, 0, h_len(sa)) : sa; if (c.k == V_STR && sb.k == V_STR) c = buf_append_val(c, sb, 0, h_len(sb), &ok); UNROOT(4); return c; }
  if (a.k == V_LIST && b.k == V_LIST && op == OP_ADD) { ROOT(a); ROOT(b); uint32_t na = l_count(a), nb = l_count(b); Val l = v_list(na + nb);
    if (l.k == V_LIST) { for (uint32_t i = 0; i < na; i++) l_set(l, i, l_get(a, i)); for (uint32_t i = 0; i < nb; i++) l_set(l, na + i, l_get(b, i)); } UNROOT(2); return l; }
  if (a.k == V_NUM && b.k == V_NUM) { Num o; int r = RF_TYPE;
    if (op == OP_ADD) r = n_add(a.x, b.x, &o); else if (op == OP_SUB) r = n_sub(a.x, b.x, &o); else if (op == OP_MUL) r = n_mul(a.x, b.x, &o); else if (op == OP_DIV) r = n_div(a.x, b.x, &o); else if (op == OP_MOD) r = n_mod(a.x, b.x, &o);
    return num_or_ref(r, o); }
  if ((a.k == V_NUM || a.k == V_RDG) && (b.k == V_NUM || b.k == V_RDG) && h_ok(a.k == V_RDG ? a : b)) {
    Rdg x = as_rdg(a), y = as_rdg(b), o; int r = RF_TYPE;
    if (op == OP_ADD) r = r_add(x, y, &o); else if (op == OP_SUB) r = r_sub(x, y, &o); else if (op == OP_MUL) r = r_mix(x, y, &o); else if (op == OP_DIV) r = r_div(x, y, &o);
    return r ? v_ref(r, 0) : v_rdg(o); }
  return v_ref(RF_TYPE, 0);
}
static int vm_equal(Val a, Val b) {
  if (a.k != b.k) { if ((a.k == V_NUM && b.k == V_RDG) || (a.k == V_RDG && b.k == V_NUM)) { Rdg x = as_rdg(a), y = as_rdg(b); return !n_cmp(x.v, y.v) && !n_cmp(x.r, y.r); } return 0; }
  if (a.k == V_NUM) return !n_cmp(a.x, b.x);
  if (a.k == V_REF) return a.rf == b.rf;
  if (!h_ok(a) || !h_ok(b)) return 0;
  if (a.k == V_STR) return h_len(a) == h_len(b) && !memcmp(h_ptr(a), h_ptr(b), h_len(a));
  if (a.k == V_RDG) { Rdg x = v_rdg_get(a), y = v_rdg_get(b); return !n_cmp(x.v, y.v) && !n_cmp(x.r, y.r); }
  uint32_t n = l_count(a); if (n != l_count(b)) return 0; for (uint32_t i = 0; i < n; i++) if (!vm_equal(l_get(a, i), l_get(b, i))) return 0; return 1;
}
static Val vm_compare(int op, Val a, Val b) {
  if (a.k == V_REF) return a; if (b.k == V_REF) return b;
  if (op == OP_EQ) return v_int(vm_equal(a, b)); if (op == OP_NE) return v_int(!vm_equal(a, b));
  int c;
  if (a.k == V_NUM && b.k == V_NUM) c = n_cmp(a.x, b.x);
  else if (a.k == V_STR && b.k == V_STR && h_ok(a) && h_ok(b)) { uint32_t na = h_len(a), nb = h_len(b), m = na < nb ? na : nb; c = memcmp(h_ptr(a), h_ptr(b), m); if (!c) c = na < nb ? -1 : na > nb; c = c < 0 ? -1 : c > 0; }
  else return v_ref(RF_TYPE, 0);                          // a reading has no order: its two slots can disagree
  return v_int(op == OP_LT ? c < 0 : op == OP_LE ? c <= 0 : op == OP_GT ? c > 0 : c >= 0);
}

// ---- the builtins: 0 when done (*out set), 1 when blocked (the op runs again later, its arguments still on the stack)
typedef int (*BiFn)(Place *p, Val *a, int n, Val *out);
#define BI(name) static int name(Place *p, Val *a, int n, Val *out)
#define NOARG (void)p; (void)a; (void)n
static Val text_val(const char *s) { return v_cstr(s); }
static Val word_val(Val v) {                              // a function called as a command: a word that reads as a number is that number
  Num x; if (v.k == V_STR && h_ok(v) && h_len(v) > 0 && h_len(v) < 40 && !n_parse((const char *)h_ptr(v), (int)h_len(v), &x)) { Val r; memset(&r, 0, sizeof r); r.k = V_NUM; r.x = x; return r; }
  return v; }
static int need_num(Val v, Num *x) { if (v.k == V_NUM) { *x = v.x; return 1; } if (v.k == V_STR && h_ok(v)) return !n_parse((const char *)h_ptr(v), (int)h_len(v), x); return 0; }
static int need_int(Val v, int64_t *i) { Num x; if (!need_num(v, &x) || x.d != 1) return 0; *i = x.n; return 1; }
static Val join_args(Val *a, int n, const char *sep) { Val acc = v_str("", 0); ROOT(acc); int ok = 1;   // a[] is on the place's stack
  for (int i = 0; i < n && ok; i++) { if (i) acc = buf_append(acc, sep, (uint32_t)strlen(sep), &ok);
    if (a[i].k == V_STR && h_ok(a[i])) acc = buf_append_val(acc, a[i], 0, h_len(a[i]), &ok); else { char b[1024]; int m = targ(a[i], b, sizeof b); acc = buf_append(acc, b, (uint32_t)m, &ok); } }
  UNROOT(1); return acc; }
static int start_emit(Place *p, Val text, uint8_t colour) { p->pend = text; p->pend_pos = 0; p->pend_col = colour; p->emitting = 1; return 0; }
BI(bi_echo) { Val t = join_args(a, n, " "); int ok; t = buf_append(t, "\n", 1, &ok); start_emit(p, t, COL_TEXT); *out = v_str("", 0); return 0; }
BI(bi_printn) { start_emit(p, join_args(a, n, ""), COL_TEXT); *out = v_str("", 0); return 0; }
static int read_line_from(Place *p, Val *out, int all) {   // a line (or all lines, as a list) from the place's input
  int s = p->fin;
  if (s == 0 || (s > 0 && ST[s].kind == S_TTY)) {
    if (all) { *out = v_ref(RF_TYPE, 0); return 0; }
    if (p->line.k == V_STR) { *out = p->line; p->line = v_ref(RF_NOSUCH, 0); return 0; }
    if (p->eof) { p->eof = 0; *out = v_ref(RF_NOSUCH, 0); return 0; }   // Ctrl-D: the end of input, a refusal the program can test with ok()
    fg_place = p->id; tty_want_line(p->id, ""); p->block = B_LINE; return 1; }
  if (s < 0 || !ST[s].used || ST[s].kind == S_NULL) { *out = v_ref(RF_NOSUCH, 0); return 0; }
  YStream *t = &ST[s];
  if (t->kind == S_BUF_IN) {
    if (!h_ok(t->buf)) { *out = v_ref(RF_NOSUCH, 0); return 0; }
    uint32_t L = h_len(t->buf);
    if (all) { Val l = v_list(0); if (l.k != V_LIST) { *out = l; return 0; } p->st[p->sp++] = l;
      while (t->rpos < L) { uint32_t e = t->rpos; while (e < L && h_ptr(t->buf)[e] != '\n') e++; Val ln = v_substr(t->buf, t->rpos, e - t->rpos); t->rpos = e < L ? e + 1 : e; l_add(&p->st[p->sp - 1], ln); }
      *out = p->st[--p->sp]; return 0; }
    if (t->rpos >= L) { *out = v_ref(RF_NOSUCH, 0); return 0; }
    uint32_t e = t->rpos; while (e < L && h_ptr(t->buf)[e] != '\n') e++; *out = v_substr(t->buf, t->rpos, e - t->rpos); t->rpos = e < L ? e + 1 : e; return 0; }
  if (t->kind == S_PIPE) {                                 // a pipe: take what is held; a line ends at \n or at the writer's end
    for (;;) {
      uint32_t held = pipe_held(s), k; int nl = -1;
      for (k = 0; k < held; k++) if (t->ring[(t->head + PIPE_CAP - held + k) % PIPE_CAP] == '\n') { nl = (int)k; break; }
      if ((nl < 0 || all) && t->writers > 0) { if (held >= PIPE_CAP - 1 && !all) nl = (int)held - 1; else {
          if (all && held) { char b[PIPE_CAP]; for (k = 0; k < held; k++) b[k] = (char)t->ring[(t->head + PIPE_CAP - held + k) % PIPE_CAP]; int ok; p->line = buf_append(p->line, b, held, &ok); t->read += held; }
          p->block = B_PIPE_R; return 1; } }
      if (!all) { if (nl < 0 && held == 0) { *out = v_ref(RF_NOSUCH, 0); return 0; }
        uint32_t m = nl < 0 ? held : (uint32_t)nl; char b[PIPE_CAP]; for (k = 0; k < m; k++) b[k] = (char)t->ring[(t->head + PIPE_CAP - held + k) % PIPE_CAP];
        t->read += m + (nl >= 0 ? 1 : 0); *out = v_str(b, m); return 0; }
      char b[PIPE_CAP]; for (k = 0; k < held; k++) b[k] = (char)t->ring[(t->head + PIPE_CAP - held + k) % PIPE_CAP]; int ok; Val acc = p->line.k == V_STR ? p->line : v_str("", 0);
      acc = buf_append(acc, b, held, &ok); t->read += held; p->line = v_ref(RF_NOSUCH, 0);
      p->st[p->sp++] = acc; Val l = v_list(0); p->st[p->sp++] = l; uint32_t L = h_len(p->st[p->sp - 2]), st0 = 0;
      for (uint32_t e = 0; e <= L; e++) if (e == L || h_ptr(p->st[p->sp - 2])[e] == '\n') { if (e == L && e == st0) break; Val ln = v_substr(p->st[p->sp - 2], st0, e - st0); l_add(&p->st[p->sp - 1], ln); st0 = e + 1; }
      *out = p->st[p->sp - 1]; p->sp -= 2; return 0; } }
  *out = v_ref(RF_NOSUCH, 0); return 0;
}
BI(bi_input) { NOARG; return read_line_from(p, out, 0); }
static Val split_by(Val s, const char *sep, int words) {   // s is rooted first: the list's allocation may collect
  ROOT(s); Val l = v_list(0); if (l.k != V_LIST) { UNROOT(1); return l; } ROOT(l); uint32_t L = h_len(s), st = 0, sl = (uint32_t)strlen(sep);
  for (uint32_t e = 0; e <= L;) {
    const uint8_t *b = h_ptr(s); int cut = e == L || (words ? (b[e] == ' ' || b[e] == '\t' || b[e] == '\n') : (sl && e + sl <= L && !memcmp(b + e, sep, sl)));
    if (cut) { if (!words || e > st) { Val w = v_substr(s, st, e - st); l_add(&l, w); if (l.k != V_LIST) break; } if (e == L) break; e += words ? 1 : sl; st = e; } else e++; }
  UNROOT(2); return l;
}
BI(bi_lines) { if (n == 0) return read_line_from(p, out, 1); Val s = str_of(a[0]); if (s.k != V_STR) { *out = s; return 0; }
  Val l = split_by(s, "\n", 0); if (l.k == V_LIST && l_count(l) && is_empty(l_get(l, l_count(l) - 1))) H_OBJ[l.h].len -= sizeof(Val); *out = l; return 0; }
BI(bi_words) { NOARG; Val s = str_of(a[0]); *out = s.k == V_STR ? split_by(s, "", 1) : s; return 0; }
BI(bi_split) { NOARG; Val s = str_of(a[0]); char sep[32]; targ(a[1], sep, sizeof sep); *out = s.k == V_STR ? split_by(s, sep, 0) : s; return 0; }
BI(bi_join) { NOARG; if (a[0].k != V_LIST || !h_ok(a[0])) { *out = v_ref(RF_TYPE, 0); return 0; } char sep[32] = " "; if (n > 1) targ(a[1], sep, sizeof sep);
  uint32_t c = l_count(a[0]); Val acc = v_str("", 0); ROOT(acc); int ok = 1;
  for (uint32_t i = 0; i < c && ok; i++) { Val e = l_get(a[0], i); if (i) acc = buf_append(acc, sep, (uint32_t)strlen(sep), &ok);
    if (e.k == V_STR && h_ok(e)) acc = buf_append_val(acc, e, 0, h_len(e), &ok); else { char b[1024]; int m = targ(e, b, sizeof b); acc = buf_append(acc, b, (uint32_t)m, &ok); } }
  UNROOT(1); *out = acc; return 0; }
BI(bi_len) { NOARG; if (a[0].k == V_STR && h_ok(a[0])) *out = v_int(h_len(a[0])); else if (a[0].k == V_LIST && h_ok(a[0])) *out = v_int(l_count(a[0])); else *out = v_ref(RF_TYPE, 0); return 0; }
BI(bi_str) { NOARG; *out = str_of(a[0]); return 0; }
BI(bi_num) { NOARG; Num x; if (a[0].k == V_NUM) *out = a[0]; else if (a[0].k == V_STR && h_ok(a[0])) { int r = n_parse((const char *)h_ptr(a[0]), (int)h_len(a[0]), &x); *out = r ? v_ref(r, 0) : v_num(x); } else *out = v_ref(RF_TYPE, 0); return 0; }
BI(bi_upper) { NOARG; Val s = str_of(a[0]); if (s.k != V_STR) { *out = s; return 0; } Val c = v_substr(s, 0, h_len(s)); if (c.k == V_STR) for (uint32_t i = 0; i < h_len(c); i++) { uint8_t *b = h_ptr(c) + i; if (*b >= 'a' && *b <= 'z') *b -= 32; } *out = c; return 0; }
BI(bi_lower) { NOARG; Val s = str_of(a[0]); if (s.k != V_STR) { *out = s; return 0; } Val c = v_substr(s, 0, h_len(s)); if (c.k == V_STR) for (uint32_t i = 0; i < h_len(c); i++) { uint8_t *b = h_ptr(c) + i; if (*b >= 'A' && *b <= 'Z') *b += 32; } *out = c; return 0; }
BI(bi_trim) { NOARG; Val s = str_of(a[0]); if (s.k != V_STR) { *out = s; return 0; } uint32_t L = h_len(s), i = 0, j = L; const uint8_t *b = h_ptr(s); while (i < L && (b[i] == ' ' || b[i] == '\t' || b[i] == '\n' || b[i] == '\r')) i++; while (j > i && (b[j - 1] == ' ' || b[j - 1] == '\t' || b[j - 1] == '\n' || b[j - 1] == '\r')) j--; *out = v_substr(s, i, j - i); return 0; }
BI(bi_find) { NOARG; if (a[0].k == V_LIST && h_ok(a[0])) { uint32_t c = l_count(a[0]); for (uint32_t i = 0; i < c; i++) if (vm_equal(l_get(a[0], i), a[1])) { *out = v_int(i); return 0; } *out = v_int(-1); return 0; }
  Val s = str_of(a[0]); ROOT(s); Val t = str_of(a[1]); UNROOT(1); if (s.k != V_STR || t.k != V_STR) { *out = v_ref(RF_TYPE, 0); return 0; }
  uint32_t L = h_len(s), m = h_len(t); for (uint32_t i = 0; i + m <= L; i++) if (!memcmp(h_ptr(s) + i, h_ptr(t), m)) { *out = v_int(i); return 0; } *out = v_int(-1); return 0; }
BI(bi_slice) { NOARG; int64_t from = 0, to = -1; if (!need_int(a[1], &from) || (n > 2 && !need_int(a[2], &to))) { *out = v_ref(RF_TYPE, 0); return 0; }
  int isl = a[0].k == V_LIST; Val s = isl ? a[0] : str_of(a[0]); if (!h_ok(s)) { *out = v_ref(RF_TYPE, 0); return 0; } int64_t L = isl ? l_count(s) : h_len(s);
  if (from < 0) from += L; if (n <= 2) to = L; else if (to < 0) to += L; if (from < 0) from = 0; if (to > L) to = L; if (to < from) to = from;
  if (!isl) { *out = v_substr(s, (uint32_t)from, (uint32_t)(to - from)); return 0; }
  ROOT(s); Val l = v_list((uint32_t)(to - from)); UNROOT(1); if (l.k == V_LIST) for (int64_t i = from; i < to; i++) l_set(l, (uint32_t)(i - from), l_get(s, (uint32_t)i)); *out = l; return 0; }
BI(bi_range) { NOARG; int64_t a0 = 0, b0 = 0; if (!need_int(a[0], &a0) || (n > 1 && !need_int(a[1], &b0))) { *out = v_ref(RF_TYPE, 0); return 0; } if (n == 1) { b0 = a0; a0 = 0; }
  if (b0 - a0 > 5000) { *out = v_ref(RF_WIDE, 0); return 0; } int64_t c = b0 > a0 ? b0 - a0 : 0; Val l = v_list((uint32_t)c); if (l.k == V_LIST) for (int64_t i = 0; i < c; i++) l_set(l, (uint32_t)i, v_int(a0 + i)); *out = l; return 0; }
BI(bi_push) { NOARG; if (a[0].k != V_LIST || !h_ok(a[0])) { *out = v_ref(RF_TYPE, 0); return 0; } int r = l_push(a[0], a[1]); *out = r ? v_ref(r, 0) : v_str("", 0); return 0; }   // changes the list, says nothing (a refusal if it could not)
BI(bi_pop) { NOARG; if (a[0].k != V_LIST || !h_ok(a[0]) || !l_count(a[0])) { *out = v_ref(RF_NOSUCH, 0); return 0; } *out = l_get(a[0], l_count(a[0]) - 1); H_OBJ[a[0].h].len -= sizeof(Val); return 0; }
BI(bi_sort) { NOARG; if (a[0].k != V_LIST || !h_ok(a[0])) { *out = v_ref(RF_TYPE, 0); return 0; } uint32_t c = l_count(a[0]);   // insertion sort, numbers before strings
  Val l = v_list(c); if (l.k != V_LIST) { *out = l; return 0; } for (uint32_t i = 0; i < c; i++) l_set(l, i, l_get(a[0], i));   // a[0] is on the stack
  for (uint32_t i = 1; i < c; i++) { Val t = l_get(l, i); uint32_t j = i;
    while (j > 0) { Val q = l_get(l, j - 1); int gt; if (q.k == V_NUM && t.k == V_NUM) gt = n_cmp(q.x, t.x) > 0; else if (q.k == V_STR && t.k == V_STR) { Val r = vm_compare(OP_GT, q, t); gt = r.k == V_NUM && r.x.n; } else gt = q.k > t.k; if (!gt) break; l_set(l, j, q); j--; }
    l_set(l, j, t); }
  *out = l; return 0; }
BI(bi_rev) { NOARG; if (a[0].k == V_LIST && h_ok(a[0])) { uint32_t c = l_count(a[0]); Val l = v_list(c); if (l.k == V_LIST) for (uint32_t i = 0; i < c; i++) l_set(l, i, l_get(a[0], c - 1 - i)); *out = l; return 0; }
  Val s = str_of(a[0]); if (s.k != V_STR) { *out = s; return 0; } Val c2 = v_substr(s, 0, h_len(s)); if (c2.k == V_STR) { uint8_t *b = h_ptr(c2); for (uint32_t i = 0, j = h_len(c2); i + 1 < j; i++, j--) { uint8_t t = b[i]; b[i] = b[j - 1]; b[j - 1] = t; } } *out = c2; return 0; }
BI(bi_kind) { NOARG; static const char *K[] = {"number", "text", "list", "reading", "refusal"}; *out = text_val(K[a[0].k]); return 0; }
BI(bi_ok) { NOARG; *out = v_int(a[0].k != V_REF); return 0; }
BI(bi_land) { NOARG; Num x; if (!need_num(a[0], &x)) { *out = v_ref(RF_TYPE, 0); return 0; } *out = v_int(n_mouth(x)); return 0; }
BI(bi_floor) { NOARG; Num x; if (!need_num(a[0], &x)) { *out = v_ref(RF_TYPE, 0); return 0; } *out = v_int(n_floor_div(x.n, x.d)); return 0; }
BI(bi_top) { NOARG; Num x; if (!need_num(a[0], &x)) { *out = v_ref(RF_TYPE, 0); return 0; } *out = v_int(x.n); return 0; }
BI(bi_bot) { NOARG; Num x; if (!need_num(a[0], &x)) { *out = v_ref(RF_TYPE, 0); return 0; } *out = v_int(x.d); return 0; }
BI(bi_abs) { NOARG; Num x; if (!need_num(a[0], &x)) { *out = v_ref(RF_TYPE, 0); return 0; } if (x.n < 0) { int r = n_neg(x, &x); if (r) { *out = v_ref(r, 0); return 0; } } *out = v_num(x); return 0; }
BI(bi_dec) { NOARG; Num x; int64_t pl = 6; if (!need_num(a[0], &x) || (n > 1 && !need_int(a[1], &pl)) || pl < 0 || pl > 18) { *out = v_ref(RF_TYPE, 0); return 0; } char b[64]; int m = n_dec(x, (int)pl, b, sizeof b); *out = m < 0 ? v_ref(RF_WIDE, 0) : v_str(b, (uint32_t)m); return 0; }
BI(bi_root) { NOARG; Num x, pr = {1, 1000000}; if (!need_num(a[0], &x) || (n > 1 && !need_num(a[1], &pr))) { *out = v_ref(RF_TYPE, 0); return 0; } Num o; int r = n_root(x, pr, &o); *out = r ? v_ref(r, 0) : v_num(o); return 0; }
BI(bi_min) { NOARG; Val best = a[0]; for (int i = 1; i < n; i++) { Val c = vm_compare(OP_LT, a[i], best); if (c.k == V_REF) { *out = c; return 0; } if (c.x.n) best = a[i]; } *out = best; return 0; }
BI(bi_max) { NOARG; Val best = a[0]; for (int i = 1; i < n; i++) { Val c = vm_compare(OP_GT, a[i], best); if (c.k == V_REF) { *out = c; return 0; } if (c.x.n) best = a[i]; } *out = best; return 0; }
BI(bi_iso) { NOARG; Num v, r = n_int(1); if (!need_num(a[0], &v) || (n > 1 && !need_num(a[1], &r))) { *out = v_ref(RF_TYPE, 0); return 0; } Rdg x; x.v = v; x.r = r; *out = v_rdg(x); return 0; }
BI(bi_val) { NOARG; if (a[0].k == V_NUM) { *out = a[0]; return 0; } if (a[0].k != V_RDG || !h_ok(a[0])) { *out = v_ref(RF_TYPE, 0); return 0; } *out = v_num(v_rdg_get(a[0]).v); return 0; }
BI(bi_rt) { NOARG; if (a[0].k == V_NUM) { *out = v_int(0); return 0; } if (a[0].k != V_RDG || !h_ok(a[0])) { *out = v_ref(RF_TYPE, 0); return 0; } *out = v_num(v_rdg_get(a[0]).r); return 0; }
BI(bi_rate) { NOARG; if ((a[0].k != V_RDG && a[0].k != V_NUM) || (a[1].k != V_RDG && a[1].k != V_NUM)) { *out = v_ref(RF_TYPE, 0); return 0; } Num o; int r = r_rate(as_rdg(a[0]), as_rdg(a[1]), &o); *out = num_or_ref(r, o); return 0; }
BI(bi_when) { NOARG; if (a[0].k != V_RDG && a[0].k != V_NUM) { *out = v_ref(RF_TYPE, 0); return 0; } Num o; int r = r_when(as_rdg(a[0]), &o); *out = num_or_ref(r, o); return 0; }
// files
static uint8_t *FILE_TMP;                                  // FS_MAXFILE bytes, given at boot (yado_core.h)
BI(bi_read) { char path[FS_PATH], in[256]; targ(a[0], in, sizeof in); abs_path(p, in, path); (void)n; int i = fs_find(path); if (i < 0) { *out = v_ref(RF_NOSUCH, 0); return 0; } if (FS_F[i].isdir) { *out = v_ref(RF_TYPE, 0); return 0; }
  uint32_t m = fs_read(path, 0, FILE_TMP, FS_F[i].size); *out = v_str((const char *)FILE_TMP, m); return 0; }
static int write_common(Place *p, Val *a, int app, Val *out) { char path[FS_PATH], in[256]; targ(a[0], in, sizeof in); abs_path(p, in, path);
  Val s = str_of(a[1]); if (s.k != V_STR) { *out = s; return 0; } uint32_t m = h_len(s); if (m > FS_MAXFILE) { *out = v_ref(RF_FULL, 0); return 0; } memcpy(FILE_TMP, h_ptr(s), m);
  int r = app ? fs_append(path, FILE_TMP, m) : fs_put(path, FILE_TMP, m); *out = r ? v_ref(r, 0) : v_str("", 0); return 0; }
BI(bi_write) { (void)n; return write_common(p, a, 0, out); }
BI(bi_append) { (void)n; return write_common(p, a, 1, out); }
BI(bi_dir) { char path[FS_PATH], in[256] = "."; if (n) targ(a[0], in, sizeof in); abs_path(p, in, path); if (!fs_isdir(path)) { *out = v_ref(fs_find(path) < 0 ? RF_NOSUCH : RF_TYPE, 0); return 0; }
  static int idx[FS_FILES]; int c = 0; for (int i = 0; i < FS_FILES; i++) if (FS_F[i].used && fs_under(FS_F[i].path, path) && !strchr(FS_F[i].path + strlen(path) + (strcmp(path, "/") ? 1 : 0), '/')) idx[c++] = i;
  for (int i = 1; i < c; i++) { int t = idx[i], j = i; while (j > 0 && strcmp(FS_F[idx[j - 1]].path, FS_F[t].path) > 0) { idx[j] = idx[j - 1]; j--; } idx[j] = t; }
  Val l = v_list((uint32_t)c); if (l.k != V_LIST) { *out = l; return 0; } p->st[p->sp++] = l;
  for (int i = 0; i < c; i++) { const char *nm = strrchr(FS_F[idx[i]].path, '/') + 1; char b[FS_PATH + 2]; strcpy(b, nm); if (FS_F[idx[i]].isdir) strcat(b, "/"); Val s = v_cstr(b); l_set(p->st[p->sp - 1], (uint32_t)i, s); }
  *out = p->st[--p->sp]; return 0; }
BI(bi_exists) { char path[FS_PATH], in[256]; targ(a[0], in, sizeof in); abs_path(p, in, path); (void)n; *out = v_int(fs_isdir(path) || fs_find(path) >= 0); return 0; }
BI(bi_isdir) { char path[FS_PATH], in[256]; targ(a[0], in, sizeof in); abs_path(p, in, path); (void)n; *out = v_int(fs_isdir(path)); return 0; }
BI(bi_size) { char path[FS_PATH], in[256]; targ(a[0], in, sizeof in); abs_path(p, in, path); (void)n; int i = fs_find(path); *out = i < 0 ? v_ref(RF_NOSUCH, 0) : v_int(FS_F[i].size); return 0; }
static int path_op(Place *p, Val *a, int which, Val *out) { char x[FS_PATH], y[FS_PATH], in[256]; targ(a[0], in, sizeof in); abs_path(p, in, x); int r;
  if (which == 0) r = fs_mkdir(x); else if (which == 1) r = fs_rm(x); else if (which == 4) r = fs_undo(x);
  else { targ(a[1], in, sizeof in); abs_path(p, in, y); if (fs_isdir(y)) { const char *b = strrchr(x, '/') + 1; if (strlen(y) + strlen(b) + 2 < FS_PATH) { if (strcmp(y, "/")) strcat(y, "/"); strcat(y, b); } }
    if (which == 2) r = fs_move(x, y); else { int i = fs_find(x); if (i < 0 || FS_F[i].isdir) r = i < 0 ? RF_NOSUCH : RF_TYPE; else { uint32_t m = fs_read(x, 0, FILE_TMP, FS_F[i].size); r = fs_put(y, FILE_TMP, m); } } }
  *out = r ? v_ref(r, 0) : v_str("", 0); return 0; }
BI(bi_mkdir) { (void)n; return path_op(p, a, 0, out); }
BI(bi_rm) { (void)n; return path_op(p, a, 1, out); }
BI(bi_mv) { (void)n; return path_op(p, a, 2, out); }
BI(bi_cp) { (void)n; return path_op(p, a, 3, out); }
BI(bi_undo) { (void)n; return path_op(p, a, 4, out); }
BI(bi_cd) { char path[FS_PATH], in[256] = "/home"; if (n) targ(a[0], in, sizeof in); abs_path(p, in, path); if (!fs_isdir(path)) { *out = v_ref(RF_NOSUCH, 0); return 0; } strcpy(p->cwd, path);
  if (p->parent) { Place *q = pl_of(p->parent); if (q && q->is_shell && p->mode == M_BUILTIN) strcpy(q->cwd, path); } *out = v_str("", 0); return 0; }
BI(bi_pwd) { NOARG; *out = v_cstr(p->cwd); return 0; }
// the system
static const char *STATE_NAME[] = {"free", "run", "wait", "end"};
static const char *BLOCK_NAME[] = {"", "child", "line", "pipe in", "pipe out", "wait", "memory", "editor", "terminal", "away", "collect"};
BI(bi_ps) { NOARG; Val l = v_list(0); if (l.k != V_LIST) { *out = l; return 0; } p->st[p->sp++] = l;
  l_push(p->st[p->sp - 1], v_cstr("  ID  NAME          STATE      HISTORY  STEPS"));
  for (int i = 0; i < NPLACE; i++) if (PL[i].state != P_FREE) { char b[96]; snprintf(b, sizeof b, "%4d  %-12s  %-9s  %7lu  %lu", PL[i].id, PL[i].name, PL[i].state == P_WAIT ? BLOCK_NAME[PL[i].block] : STATE_NAME[PL[i].state], (unsigned long)PL[i].fl.L, (unsigned long)PL[i].steps); Val s = v_cstr(b); l_push(p->st[p->sp - 1], s); }
  *out = p->st[--p->sp]; return 0; }
static void kill_tree(int id) { Place *q = pl_of(id); if (!q || q->is_shell) return; for (int i = 0; i < NPLACE; i++) if (PL[i].state != P_FREE && PL[i].parent == id) kill_tree(PL[i].id); q->killed = 1; q->emitting = 0; q->sp = 0; place_end(q, v_ref(RF_STOP, 0)); }
BI(bi_kill) { NOARG; int64_t id; if (!need_int(a[0], &id)) { *out = v_ref(RF_TYPE, 0); return 0; } Place *q = pl_of((int)id); if (!q) { *out = v_ref(RF_NOSUCH, 0); return 0; } if (q->is_shell) { *out = v_ref(RF_TYPE, 0); return 0; } kill_tree((int)id); *out = v_str("", 0); return 0; }
BI(bi_free) { NOARG; char b[160]; snprintf(b, sizeof b, "memory: %lu of %lu bytes held by %lu values; %lu collections, %lu moves; field %lu of %lu beats", (unsigned long)h_top, (unsigned long)HEAP_BYTES, (unsigned long)h_live_objs, (unsigned long)h_collections, (unsigned long)h_moved, (unsigned long)field_beats, (unsigned long)RULES.G0); *out = v_cstr(b); return 0; }
BI(bi_df) { NOARG; uint32_t t, l, w, f; fs_df(&t, &l, &w, &f); char b[180]; int files = 0; for (int i = 0; i < FS_FILES; i++) if (FS_F[i].used) files++;
  snprintf(b, sizeof b, "flash: %lu bytes; live %lu, written %lu (old versions and spent records %lu), free %lu; %d names; %lu compactions", (unsigned long)t, (unsigned long)l, (unsigned long)w, (unsigned long)(w - l), (unsigned long)f, files, (unsigned long)fs_compactions); *out = v_cstr(b); return 0; }
static uint32_t hist_sum(void) { uint32_t s2 = 0; for (int i = 0; i < NPLACE; i++) if (PL[i].state == P_RUN || PL[i].state == P_WAIT) s2 += PL[i].fl.L; return s2; }
BI(bi_books) { NOARG; char b[360]; int fb = fs_books(); int kb = k_books();
  snprintf(b, sizeof b, "flux: field + histories = %lu (G0 %lu) %s, open on %lu latches\nmemory: open on %lu collections, %lu stale handles refused\nfiles: %s, open %lu times\npipes: open on %lu latches\nroots: left held after %lu steps",
           (unsigned long)(field_beats + hist_sum()), (unsigned long)RULES.G0, kb ? "shut" : "OPEN", (unsigned long)k_books_bad, (unsigned long)h_books_bad, (unsigned long)h_stale, fb ? "shut" : "OPEN", (unsigned long)fs_books_bad, (unsigned long)k_pipe_books_bad, (unsigned long)k_roots_bad); *out = v_cstr(b); return 0; }
BI(bi_latches) { NOARG; *out = v_int((int64_t)k_latches); return 0; }
BI(bi_wait) { NOARG; if (p->block == B_TICKS || p->ticks_left < 0) { p->ticks_left = 0; *out = v_str("", 0); return 0; }
  int64_t t; if (!need_int(a[0], &t)) { *out = v_ref(RF_TYPE, 0); return 0; } if (t <= 0) { *out = v_str("", 0); return 0; }
  if (p->ticks_left == 0) { p->ticks_left = t; p->block = B_TICKS; return 1; } p->ticks_left = 0; *out = v_str("", 0); return 0; }
BI(bi_clear) { NOARG; tty_clear(); *out = v_str("", 0); return 0; }
BI(bi_edit) { char path[FS_PATH], in[256]; if (!n) { *out = v_ref(RF_TYPE, 0); return 0; } targ(a[0], in, sizeof in); abs_path(p, in, path);
  if (p->block == B_APP || p->ticks_left == -2) { p->ticks_left = 0; *out = v_str("", 0); return 0; }
  app_edit_start(p, path); p->ticks_left = -2; p->block = B_APP; return 1; }
static int run_use(Place *p, const char *path, Val *out);
BI(bi_use) { char path[FS_PATH], in[256]; targ(a[0], in, sizeof in); abs_path(p, in, path); (void)n; return run_use(p, path, out); }
BI(bi_exit) { NOARG; *out = n ? a[0] : v_str("", 0); if (p->is_shell) return 0; p->sp = 0; p->fp = 0; p->pc = 0; p->killed = 2; p->result = *out; return 0; }
BI(bi_rules) { NOARG; char b[200]; snprintf(b, sizeof b, "C %lu  THETA %lu  G0 %lu  S %lu  KAPPA %lu/16  VENT %lu/16", (unsigned long)RULES.C, (unsigned long)RULES.THETA, (unsigned long)RULES.G0, (unsigned long)RULES.S, (unsigned long)RULES.KAPPA, (unsigned long)RULES.VENT); *out = v_cstr(b); return 0; }
static int bi_spread(Place *, Val *, int, Val *); static int bi_collect(Place *, Val *, int, Val *); static int bi_nodes(Place *, Val *, int, Val *); static int bi_ren(Place *, Val *, int, Val *);
typedef struct { const char *name; BiFn fn; uint8_t lo, hi; } Builtin;
static const Builtin BUILTINS[] = {
  {"echo", bi_echo, 0, 255}, {"print", bi_echo, 0, 255}, {"printn", bi_printn, 0, 255}, {"input", bi_input, 0, 0}, {"lines", bi_lines, 0, 1}, {"words", bi_words, 1, 1},
  {"split", bi_split, 2, 2}, {"join", bi_join, 1, 2}, {"len", bi_len, 1, 1}, {"str", bi_str, 1, 1}, {"num", bi_num, 1, 1}, {"upper", bi_upper, 1, 1}, {"lower", bi_lower, 1, 1},
  {"trim", bi_trim, 1, 1}, {"find", bi_find, 2, 2}, {"slice", bi_slice, 2, 3}, {"range", bi_range, 1, 2}, {"push", bi_push, 2, 2}, {"pop", bi_pop, 1, 1}, {"sort", bi_sort, 1, 1},
  {"rev", bi_rev, 1, 1}, {"kind", bi_kind, 1, 1}, {"ok", bi_ok, 1, 1}, {"land", bi_land, 1, 1}, {"floor", bi_floor, 1, 1}, {"top", bi_top, 1, 1}, {"bot", bi_bot, 1, 1},
  {"abs", bi_abs, 1, 1}, {"dec", bi_dec, 1, 2}, {"root", bi_root, 1, 2}, {"min", bi_min, 1, 255}, {"max", bi_max, 1, 255}, {"iso", bi_iso, 1, 2}, {"val", bi_val, 1, 1},
  {"rt", bi_rt, 1, 1}, {"rate", bi_rate, 2, 2}, {"when", bi_when, 1, 1}, {"read", bi_read, 1, 1}, {"write", bi_write, 2, 2}, {"append", bi_append, 2, 2}, {"dir", bi_dir, 0, 1},
  {"exists", bi_exists, 1, 1}, {"isdir", bi_isdir, 1, 1}, {"size", bi_size, 1, 1}, {"mkdir", bi_mkdir, 1, 1}, {"rm", bi_rm, 1, 1}, {"mv", bi_mv, 2, 2}, {"cp", bi_cp, 2, 2},
  {"undo", bi_undo, 1, 1}, {"cd", bi_cd, 0, 1}, {"pwd", bi_pwd, 0, 0}, {"ps", bi_ps, 0, 0}, {"kill", bi_kill, 1, 1}, {"free", bi_free, 0, 0}, {"df", bi_df, 0, 0},
  {"books", bi_books, 0, 0}, {"latches", bi_latches, 0, 0}, {"wait", bi_wait, 1, 1}, {"clear", bi_clear, 0, 0}, {"edit", bi_edit, 1, 1}, {"use", bi_use, 1, 1}, {"exit", bi_exit, 0, 1},
  {"rules", bi_rules, 0, 0}, {"spread", bi_spread, 1, 2}, {"collect", bi_collect, 1, 1}, {"nodes", bi_nodes, 0, 0}, {"ren", bi_ren, 0, 1},
};
static int ren_is_job_place(Place *p); static int ren_bg_spread(Place *p, int base);
static int bi_run(int bi, Place *p, Val *a, int n, Val *out) {   // a refusal given to a builtin comes back as itself, never renamed
  BiFn f = BUILTINS[bi].fn;                               // (only these look at refusals: they print them, name them, or keep them)
  if (f != bi_echo && f != bi_printn && f != bi_str && f != bi_ok && f != bi_kind && f != bi_push && f != bi_exit)
    for (int k = 0; k < n; k++) if (a[k].k == V_REF) { *out = a[k]; return 0; }
  if (p->ren_conv && ren_is_job_place(p) && (f == bi_read || f == bi_write || f == bi_append || f == bi_exists || f == bi_isdir || f == bi_size || f == bi_dir
      || f == bi_mkdir || f == bi_rm || f == bi_mv || f == bi_cp || f == bi_undo)) return ren_file_call(p, bi, a, n, out);   // a job on a board: the home's files
  return f(p, a, n, out);
}
#define NBUILTIN ((int)(sizeof BUILTINS / sizeof BUILTINS[0]))
static int find_builtin(const char *nm) { for (int i = 0; i < NBUILTIN; i++) if (!strcmp(BUILTINS[i].name, nm)) return i; return -1; }
static int find_fn(Unit *u, const char *nm) { if (!u) return -1; for (int i = 0; i < u->nfns; i++) if (!strcmp(u->fns[i].name, nm)) return i; return -1; }

// ---- stopping a program: say why, with its line
static void vm_fail(Place *p, const char *what) {
  char b[160]; snprintf(b, sizeof b, "%s:%u: %s\n", p->u && p->u->path[0] ? p->u->path : p->name, p->src_line, what); place_say(p, b, COL_REFUSE);
  if (p->is_shell) { p->sp = 0; p->fp = 0; p->pc = 0; p->emitting = 0; p->killed = 2; return; }
  place_end(p, v_ref(RF_STOP, 0));
}
static void vm_fail_ref(Place *p, const char *where, Val r) { char b[96], m[120]; fmt_val(r, b, sizeof b); snprintf(m, sizeof m, "%s: %s", where, b); vm_fail(p, m); }
static int vm_call(Place *p, int fi, int argc, int show) {
  Fn *f = &p->u->fns[fi];
  if (argc > f->nparams) { p->sp -= argc - f->nparams; argc = f->nparams; }
  while (argc < f->nparams) { p->st[p->sp++] = v_ref(RF_NOSUCH, 0); argc++; }
  if (p->fp >= FRAMES || p->sp + f->nlocals + 8 >= STACK) { vm_fail(p, "too deep (a function calls itself without end?)"); return 0; }
  Frame *fr = &p->fr[p->fp++]; fr->ret = p->pc; fr->base = p->base; fr->fn = (uint8_t)fi; fr->show = (uint8_t)show;
  p->base = (uint16_t)(p->sp - argc); for (int i = argc; i < f->nlocals; i++) p->st[p->sp++] = v_ref(RF_NOSUCH, 0);
  p->pc = f->entry; return 1;
}
static Val glob_expand(Place *p, Val pat) {                 // "*.k" -> the names that match, spread into the command's words
  char in[FS_PATH * 2], dirp[FS_PATH], pre[FS_PATH] = ""; targ(pat, in, sizeof in); const char *slash = strrchr(in, '/'); const char *pt = in;
  if (slash) { size_t k = (size_t)(slash - in); memcpy(pre, in, k + 1); pre[k + 1] = 0; pt = slash + 1; char t2[FS_PATH]; memcpy(t2, in, k); t2[k] = 0; abs_path(p, k ? t2 : "/", dirp); } else abs_path(p, ".", dirp);
  ROOT(pat); Val l = v_list(0); if (l.k != V_LIST) { UNROOT(1); return pat; } ROOT(l);
  for (int i = 0; i < FS_FILES; i++) { if (!FS_F[i].used || !fs_under(FS_F[i].path, dirp)) continue; const char *nm = FS_F[i].path + strlen(dirp) + (strcmp(dirp, "/") ? 1 : 0); if (strchr(nm, '/')) continue;
    const char *s = nm, *q = pt, *star = 0, *ss = 0;       // * and ? matching, no recursion
    while (*s) { if (*q == '?' || *q == *s) { s++; q++; } else if (*q == '*') { star = q++; ss = s; } else if (star) { q = star + 1; s = ++ss; } else break; }
    while (*q == '*') q++;
    if (!*s && !*q && nm[0] != '.') { char b[2 * FS_PATH]; snprintf(b, sizeof b, "%s%s", pre, nm); Val sv = v_cstr(b); l_add(&l, sv); if (l.k != V_LIST) break; } }
  UNROOT(2); Val r = l; Val orig = pat;
  if (r.k != V_LIST) return r; if (!l_count(r)) return orig; r.rf = 1; return r;           // rf = 1 on a list: spread it into the words
}

// ---- running commands
static int spawn_stage(Place *p, Val stage, int fin, int fout, int show, Place **made) {
  char nm[64]; Val name = l_get(stage, 0); targ(name, nm, sizeof nm); *made = 0;
  char binp[FS_PATH]; snprintf(binp, sizeof binp, "/bin/%s", nm); char mb_[FS_PATH]; int in_bin = !strchr(nm, '/') && (fs_find(binp) >= 0 || ren_map_path(p, binp, mb_));
  int fi = find_fn(p->u, nm), bi = (fi < 0 && !in_bin) ? find_builtin(nm) : -1;
  Place *c = 0;
  if (fi >= 0 || bi >= 0) { c = pl_new(nm, p); if (!c) return RF_FULL; c->u = p->u; p->u->refs++; c->mode = fi >= 0 ? M_FN : M_BUILTIN; c->fnum = fi >= 0 ? fi : bi; }
  else {
    char path[FS_PATH]; if (strchr(nm, '/')) abs_path(p, nm, path); else { strcpy(path, "/bin/"); strncat(path, nm, FS_PATH - 6); }
    char mapped[FS_PATH]; if (ren_map_path(p, path, mapped)) strcpy(path, mapped);   // a job on a board: its shipped copy
    int i = fs_find(path); if (i < 0 || FS_F[i].isdir) return RF_NOSUCH;
    Unit *u = unit_new(path); if (!u) return RF_FULL;
    uint32_t m = fs_read(path, 0, FILE_TMP, FS_F[i].size);
    static Comp comp; int entry = koto_compile(u, (const char *)FILE_TMP, (int)m, &comp);
    if (entry < 0) { char b[160]; snprintf(b, sizeof b, "%s:%d: %s\n", ren_shown_path(p, path), comp.err_line, comp.msg); place_say(p, b, COL_REFUSE); unit_unref(u); return RF_STOP; }
    c = pl_new(nm, p); if (!c) { unit_unref(u); return RF_FULL; } c->u = u; c->mode = M_CODE; c->pc = (uint16_t)entry;
  }
  stream_unref(c->fin); stream_unref(c->fout); c->fin = fin; c->fout = fout; stream_ref(fin); stream_ref(fout);
  if (fout > 0 && ST[fout].kind == S_PIPE) ST[fout].writers++;
  if (fin > 0 && ST[fin].kind == S_PIPE) ST[fin].readers++;
  c->show_result = (uint8_t)(show && c->mode != M_CODE);
  uint32_t na = l_count(stage); Val args = v_list(na ? na - 1 : 0);
  if (args.k == V_LIST) for (uint32_t k = 1; k < na; k++) l_set(args, k - 1, l_get(stage, k));
  c->args = args;
  if (c->mode == M_CODE) { int g = -1; for (int k = 0; k < c->u->nglobals; k++) if (!strcmp(c->u->gname[k], "args")) g = k; if (g < 0 && c->u->nglobals < UNIT_GLOBALS) { g = c->u->nglobals++; strcpy(c->u->gname[g], "args"); } if (g >= 0) c->u->globals[g] = args; }
  *made = c; return RF_OK;
}
static int op_run(Place *p, int nst, int flags) {           // 1: done (pc moves on); 0: blocked
  int extra = (flags & (RUN_OUT | RUN_IN)) ? 1 : 0, base = p->sp - nst - extra;
  if (p->nchildren) {                                     // coming back: are they all done?
    for (int c = 0; c < p->nchildren; c++) { Place *ch = pl_of(p->children[c]); if (ch && ch->state != P_END) { p->block = B_CHILD; return 0; } }
    Val res = v_str("", 0);
    if (flags & RUN_CAPTURE) { int s = p->cap_stream; if (s > 0 && ST[s].used && ST[s].buf.k == V_STR && h_ok(ST[s].buf)) { uint32_t L = h_len(ST[s].buf); while (L && h_ptr(ST[s].buf)[L - 1] == '\n') L--; res = v_substr(ST[s].buf, 0, L); } stream_unref(s); p->cap_stream = -1; }
    for (int c = 0; c < p->nchildren; c++) { Place *ch = pl_of(p->children[c]); if (ch) ch->state = P_FREE; }
    p->nchildren = 0; p->sp = base;
    if (flags & RUN_CAPTURE) p->st[p->sp++] = res;
    return 1; }
  // the fast road: one foreground command that is a function or a builtin runs right here
  Val first = l_get(p->st[base], 0); char nm[64]; targ(first, nm, sizeof nm);
  if (nst == 1 && !(flags & (RUN_BG | RUN_OUT | RUN_IN | RUN_CAPTURE))) {
    int fi = find_fn(p->u, nm); char binp[FS_PATH]; snprintf(binp, sizeof binp, "/bin/%s", nm); char mb_[FS_PATH]; int in_bin = !strchr(nm, '/') && (fs_find(binp) >= 0 || ren_map_path(p, binp, mb_));
    if (fi >= 0) { Val st = p->st[base]; uint32_t na = l_count(st); p->sp = base; for (uint32_t k = 1; k < na && p->sp < STACK - 8; k++) p->st[p->sp++] = word_val(l_get(st, k)); p->pc += 3; vm_call(p, fi, (int)(na - 1), flags & RUN_SHOW); return 2; }
    int bi = in_bin ? -1 : find_builtin(nm);             // a command in /bin comes before a builtin of the same name
    if (bi >= 0) { Val st = p->st[base]; uint32_t na = l_count(st); int argc = (int)na - 1;
      if (argc < BUILTINS[bi].lo || argc > BUILTINS[bi].hi) { char m[96]; snprintf(m, sizeof m, "%s takes %d to %d words", nm, BUILTINS[bi].lo, BUILTINS[bi].hi); vm_fail(p, m); return 2; }
      Val args[16]; if (argc > 16) argc = 16; for (int k = 0; k < argc; k++) args[k] = l_get(st, (uint32_t)k + 1);
      int keep = p->sp; for (int k = 0; k < argc; k++) p->st[p->sp++] = args[k];   // the words stay rooted while the builtin runs
      Val out; int blocked = bi_run(bi, p, p->st + keep, argc, &out); p->sp = keep;
      if (blocked) return 0;
      if (p->killed == 2) return 2;
      p->sp = base;
      if (out.k == V_REF) { char b[96], m[140]; fmt_val(out, b, sizeof b); snprintf(m, sizeof m, "%s: %s\n", nm, b); place_say(p, m, COL_REFUSE); }
      else if ((flags & RUN_SHOW) && !is_empty(out) && !p->emitting) start_emit(p, show_text(out), COL_TEXT);
      return 1; } }
  // children: one place per stage, joined by pipes
  int fin = p->fin, fout = p->fout, cap = -1;
  if (flags & RUN_IN) { char in[256], path[FS_PATH]; targ(p->st[p->sp - 1], in, sizeof in); abs_path(p, in, path); int i = fs_find(path); if (i < 0) { vm_fail_ref(p, in, v_ref(RF_NOSUCH, 0)); return 2; }
    fin = stream_new(S_BUF_IN); if (fin < 0) { vm_fail(p, "no stream free"); return 2; } uint32_t m = fs_read(path, 0, FILE_TMP, FS_F[i].size); ST[fin].buf = v_str((const char *)FILE_TMP, m); }
  if (flags & RUN_OUT) { char in[256]; targ(p->st[p->sp - 1], in, sizeof in); fout = stream_new(S_BUF_OUT); if (fout < 0) { vm_fail(p, "no stream free"); return 2; } abs_path(p, in, ST[fout].path); ST[fout].append = (flags & RUN_APPEND) ? 1 : 0; ST[fout].buf = v_str("", 0);
    char par[FS_PATH]; fs_parent(ST[fout].path, par); const char *why = !fs_isdir(par) ? "no such folder" : fs_isdir(ST[fout].path) ? "is a folder" : 0;   // refused before anything runs, as a shell does
    if (why) { char m[160]; snprintf(m, sizeof m, "%s: %s", ST[fout].path, why); ST[fout].path[0] = 0; stream_unref(fout); vm_fail(p, m); return 2; } }
  if (flags & RUN_CAPTURE) { cap = stream_new(S_BUF_OUT); if (cap < 0) { vm_fail(p, "no stream free"); return 2; } ST[cap].buf = v_str("", 0); fout = cap; p->cap_stream = cap; ST[cap].refs++; }
  if (flags == RUN_BG && nst == 1) { int id = ren_bg_spread(p, base); if (id > 0) { char b[48]; snprintf(b, sizeof b, "[%d] offered to the boards\n", id); place_say(p, b, COL_DIM); p->sp = base; return 1; } }
  int prev_in = fin; Place *made[8]; int nm2 = 0, err = 0;
  for (int i = 0; i < nst && i < 8; i++) {
    int out_s = fout; if (i < nst - 1) { out_s = stream_new(S_PIPE); if (out_s < 0) { err = RF_FULL; break; } }
    Place *c; int r = spawn_stage(p, p->st[base + i], prev_in, out_s, 1, &c);
    if (i < nst - 1) stream_unref(out_s);                // the pipe is held by its writer and its reader now
    if (r) { err = r; char b[120]; Val nmv = l_get(p->st[base + i], 0); targ(nmv, nm, sizeof nm);   // every refusal said, by name: never a pipeline that just gives nothing
      if (r == RF_NOSUCH) snprintf(b, sizeof b, "%s: no such command\n", nm); else if (r == RF_FULL) snprintf(b, sizeof b, "%s: full: no place free for it (this board holds %d)\n", nm, NPLACE); else snprintf(b, sizeof b, "%s: %s\n", nm, REFUSAL_NAME[r < RF_NREF ? r : 0]);
      if (r != RF_STOP) place_say(p, b, COL_REFUSE); break; }
    made[nm2++] = c; prev_in = out_s; }
  if ((flags & RUN_IN) && fin > 0) stream_unref(fin);
  if ((flags & RUN_OUT) && fout > 0) stream_unref(fout);
  if (err) { for (int i = 0; i < nm2; i++) kill_tree(made[i]->id); for (int i = 0; i < nm2; i++) made[i]->state = P_FREE; if (cap > 0) { stream_unref(cap); stream_unref(cap); p->cap_stream = -1; }
    p->sp = base; if (flags & RUN_CAPTURE) p->st[p->sp++] = v_ref(err == RF_STOP ? RF_STOP : RF_NOSUCH, 0); return 1; }
  if (flags & RUN_BG) { char b[48]; snprintf(b, sizeof b, "[%d]\n", made[nm2 - 1]->id); place_say(p, b, COL_DIM); for (int i = 0; i < nm2; i++) { made[i]->parent = 0; made[i]->detached = 1; } p->sp = base; return 1; }
  p->nchildren = nm2; for (int i = 0; i < nm2; i++) p->children[i < 4 ? i : 3] = made[i]->id; if (nm2 > 4) p->nchildren = 4;
  if (!(flags & RUN_CAPTURE)) fg_place = made[nm2 - 1]->id;
  p->block = B_CHILD; return 0;
}
static int run_use(Place *p, const char *path0, Val *out) {
  char path[FS_PATH]; strncpy(path, path0, FS_PATH - 1); path[FS_PATH - 1] = 0; char mapped[FS_PATH]; if (ren_map_path(p, path, mapped)) strcpy(path, mapped);
  int i = fs_find(path); if (i < 0) { *out = v_ref(RF_NOSUCH, 0); return 0; }
  uint32_t m = fs_read(path, 0, FILE_TMP, FS_F[i].size); static Comp comp; uint16_t keep = p->u->ncode;
  int entry = koto_compile(p->u, (const char *)FILE_TMP, (int)m, &comp);
  if (entry < 0) { char b[160]; snprintf(b, sizeof b, "%s:%d: %s\n", ren_shown_path(p, path), comp.err_line, comp.msg); place_say(p, b, COL_REFUSE); p->u->ncode = keep; *out = v_ref(RF_STOP, 0); return 0; }
  *out = v_str("", 0); return 0;
}

// ---- one step of a place's work. Returns 1 if the place gave the machine back.
static void place_finish(Place *p, Val result) {
  if (p->show_result && !is_empty(result) && result.k != V_REF) { p->result = result; p->ending = 1; start_emit(p, show_text(result), COL_TEXT); return; }
  if (result.k == V_REF && result.rf != RF_STOP && !p->is_shell) { char b[96], m[140]; fmt_val(result, b, sizeof b); snprintf(m, sizeof m, "%s: %s\n", p->name, b); place_say(p, m, COL_REFUSE); }
  place_end(p, result);
}
static void shell_prompt(Place *p);
static int shell_line(Place *p);
static int vm_step(Place *p) {
  if (p->is_shell && p->pc == 0xFFFE && !p->emitting) { if (p->line.k != V_STR) { p->state = P_WAIT; p->block = B_LINE; return 1; } return shell_line(p); }
  if (p->emitting) { if (!emit_text(p, p->pend, p->pend_col)) { p->state = P_WAIT; return 1; } p->emitting = 0; p->pend = v_ref(RF_NOSUCH, 0);
    if (p->pipe_gone && !p->is_shell) { place_end(p, v_ref(RF_STOP, 0)); return 1; }   // its reader is gone: it ends quietly, as a writer does on a broken pipe
    if (p->ending) { p->ending = 0; p->show_result = 0; place_finish(p, p->result); } return 0; }
  if (p->killed == 2) { p->killed = 0; if (p->is_shell) { shell_prompt(p); return 1; } place_finish(p, p->result); return 1; }
  if (p->mode == M_REMOTE) return ren_proxy_step(p);
  if (p->mode == M_BUILTIN) {
    uint32_t na = l_count(p->args); Val args[16]; int argc = na > 16 ? 16 : (int)na; for (int k = 0; k < argc; k++) args[k] = l_get(p->args, (uint32_t)k);
    int keep = p->sp; for (int k = 0; k < argc; k++) p->st[p->sp++] = args[k];
    if (argc < BUILTINS[p->fnum].lo || argc > BUILTINS[p->fnum].hi) { p->sp = keep; vm_fail(p, "wrong number of words"); return 1; }
    Val out; int blocked = bi_run(p->fnum, p, p->st + keep, argc, &out); p->sp = keep;
    if (blocked) { p->state = P_WAIT; return 1; }
    if (p->emitting) { p->result = out; p->mode = M_CODE; p->u = p->u; p->pc = 0xFFFF; return 0; }   // its text first, then its result
    place_finish(p, out); return 1; }
  if (p->mode == M_FN) { uint32_t na = l_count(p->args); p->mode = M_CODE; p->sp = 0;
    for (uint32_t k = 0; k < na && k < 16; k++) p->st[p->sp++] = word_val(l_get(p->args, k)); p->pc = 0xFFFF; vm_call(p, p->fnum, (int)(na > 16 ? 16 : na), 0); p->fr[p->fp - 1].ret = 0xFFFF; return 0; }
  if (p->pc == 0xFFFF) { place_finish(p, p->result); return 1; }
  Unit *u = p->u; uint8_t *code = u->code; uint8_t op = code[p->pc];
  if (p->sp >= STACK - 6) { vm_fail(p, "the stack is full"); return 1; }
#define POP() (p->st[--p->sp])
#define PUSH(v) (p->st[p->sp++] = (v))
#define RD16(at) ((uint16_t)(code[at] | (code[(at) + 1] << 8)))
  switch (op) {
    case OP_HALT: if (p->is_shell) { shell_prompt(p); return 1; } place_finish(p, v_str("", 0)); return 1;
    case OP_NUM: { Num x; uint64_t a = 0, b = 0; for (int i = 0; i < 8; i++) a |= (uint64_t)code[p->pc + 1 + i] << (8 * i); for (int i = 0; i < 8; i++) b |= (uint64_t)code[p->pc + 9 + i] << (8 * i); x.n = (int64_t)a; x.d = (int64_t)b; PUSH(v_num(x)); p->pc += 17; return 0; }
    case OP_STR: { uint16_t n = RD16(p->pc + 1); Val s = v_str((const char *)code + p->pc + 3, n); if (s.k == V_REF) { p->block = B_MEM; p->state = P_WAIT; return 1; } PUSH(s); p->pc += 3 + n; return 0; }
    case OP_LGET: PUSH(p->st[p->base + code[p->pc + 1]]); p->pc += 2; return 0;
    case OP_LSET: p->st[p->base + code[p->pc + 1]] = POP(); p->pc += 2; return 0;
    case OP_GGET: PUSH(u->globals[code[p->pc + 1]]); p->pc += 2; return 0;
    case OP_GSET: u->globals[code[p->pc + 1]] = POP(); p->pc += 2; return 0;
    case OP_POP: p->sp--; p->pc++; return 0;
    case OP_DUP: { Val v = p->st[p->sp - 1]; PUSH(v); p->pc++; return 0; }
    case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV: case OP_MOD: { Val b = POP(), a = POP(); p->sp += 2; Val r = vm_arith(op, a, b); p->sp -= 2; PUSH(r); p->pc++; return 0; }
    case OP_NEG: { Val a = POP(); if (a.k == V_NUM) { Num o; int r = n_neg(a.x, &o); PUSH(num_or_ref(r, o)); } else if (a.k == V_RDG && h_ok(a)) { Rdg x = v_rdg_get(a), o; int r = n_neg(x.v, &o.v); if (!r) r = n_neg(x.r, &o.r); PUSH(r ? v_ref(r, 0) : v_rdg(o)); } else PUSH(a.k == V_REF ? a : v_ref(RF_TYPE, 0)); p->pc++; return 0; }
    case OP_NOT: { Val a = POP(); PUSH(a.k == V_REF ? a : v_int(!truthy(a))); p->pc++; return 0; }
    case OP_EQ: case OP_NE: case OP_LT: case OP_LE: case OP_GT: case OP_GE: { Val b = POP(), a = POP(); PUSH(vm_compare(op, a, b)); p->pc++; return 0; }
    case OP_JMP: p->pc = RD16(p->pc + 1); return 0;
    case OP_JZ: { Val a = POP(); if (a.k == V_REF) { vm_fail_ref(p, "can't decide", a); return 1; } p->pc = truthy(a) ? p->pc + 3 : RD16(p->pc + 1); return 0; }
    case OP_JZK: { Val a = p->st[p->sp - 1]; if (a.k == V_REF) { vm_fail_ref(p, "can't decide", a); return 1; } p->pc = truthy(a) ? p->pc + 3 : RD16(p->pc + 1); return 0; }
    case OP_JNZK: { Val a = p->st[p->sp - 1]; if (a.k == V_REF) { vm_fail_ref(p, "can't decide", a); return 1; } p->pc = truthy(a) ? RD16(p->pc + 1) : p->pc + 3; return 0; }
    case OP_LIST: { int n = code[p->pc + 1], total = 0; for (int i = 0; i < n; i++) { Val e = p->st[p->sp - n + i]; total += (e.k == V_LIST && e.rf == 1 && h_ok(e)) ? (int)l_count(e) : 1; }
      Val l = v_list((uint32_t)total); if (l.k == V_REF) { p->block = B_MEM; p->state = P_WAIT; return 1; }
      int k = 0; for (int i = 0; i < n; i++) { Val e = p->st[p->sp - n + i]; if (e.k == V_LIST && e.rf == 1 && h_ok(e)) { uint32_t c = l_count(e); for (uint32_t j = 0; j < c; j++) l_set(l, (uint32_t)k++, l_get(e, j)); } else l_set(l, (uint32_t)k++, e); }
      p->sp -= n; PUSH(l); p->pc += 2; return 0; }
    case OP_INDEX: { Val i = POP(), a = POP(); int64_t k; if (a.k == V_REF) { PUSH(a); p->pc++; return 0; }
      if (!need_int(i, &k)) { vm_fail_ref(p, "an index must be a whole number", i); return 1; }
      if (a.k == V_LIST && h_ok(a)) { int64_t c = l_count(a); if (k < 0) k += c; PUSH(k >= 0 && k < c ? l_get(a, (uint32_t)k) : v_ref(RF_NOSUCH, 0)); }
      else if (a.k == V_STR && h_ok(a)) { int64_t c = h_len(a); if (k < 0) k += c; if (k >= 0 && k < c) { Val s = v_substr(a, (uint32_t)k, 1); PUSH(s); } else PUSH(v_ref(RF_NOSUCH, 0)); }
      else PUSH(v_ref(RF_TYPE, 0)); p->pc++; return 0; }
    case OP_SETIDX: { Val v = POP(), i = POP(), a = POP(); int64_t k; if (a.k != V_LIST || !h_ok(a) || !need_int(i, &k)) { vm_fail(p, "only a list's slot can be set"); return 1; }
      int64_t c = l_count(a); if (k < 0) k += c; if (k < 0 || k >= c) { vm_fail(p, "no such slot in the list"); return 1; } l_set(a, (uint32_t)k, v); p->pc++; return 0; }
    case OP_RDG: { Val r = POP(), v = POP(); if (v.k == V_REF) { PUSH(v); } else if (r.k == V_REF) { PUSH(r); } else if (v.k != V_NUM || r.k != V_NUM) PUSH(v_ref(RF_TYPE, 0)); else { Rdg x; x.v = v.x; x.r = r.x; PUSH(v_rdg(x)); } p->pc++; return 0; }
    case OP_CALLN: { int argc = code[p->pc + 1]; uint16_t n = RD16(p->pc + 2); char nm[40]; if (n > 39) n = 39; memcpy(nm, code + p->pc + 4, n); nm[n] = 0;
      int fi = find_fn(u, nm); if (fi >= 0) { code[p->pc] = OP_CALLF; code[p->pc + 4] = (uint8_t)fi; return 0; }   // remembered: the next pass calls straight
      int bi = find_builtin(nm); if (bi >= 0) { code[p->pc] = OP_CALLB; code[p->pc + 4] = (uint8_t)bi; return 0; }
      p->sp -= argc; PUSH(v_ref(RF_NOSUCH, 0)); p->pc += 4 + n; return 0; }
    case OP_CALLF: { int argc = code[p->pc + 1]; uint16_t n = RD16(p->pc + 2); int fi = code[p->pc + 4]; p->pc += 4 + n; vm_call(p, fi, argc, 0); return 0; }
    case OP_CALLB: { int argc = code[p->pc + 1]; uint16_t n = RD16(p->pc + 2); int bi = code[p->pc + 4];
      if (argc < BUILTINS[bi].lo || argc > BUILTINS[bi].hi) { char m[80]; snprintf(m, sizeof m, "%s takes %d to %d values", BUILTINS[bi].name, BUILTINS[bi].lo, BUILTINS[bi].hi); vm_fail(p, m); return 1; }
      Val out; int blocked = bi_run(bi, p, p->st + p->sp - argc, argc, &out); if (blocked) { p->state = P_WAIT; return 1; }
      if (p->killed == 2) return 1;
      p->sp -= argc; PUSH(out); p->pc += 4 + n; return 0; }
    case OP_RET: { Val v = POP(); if (!p->fp) { if (p->is_shell) { shell_prompt(p); return 1; } place_finish(p, v); return 1; }
      Frame *fr = &p->fr[--p->fp]; p->sp = p->base; p->base = fr->base; p->pc = fr->ret;
      if (fr->ret == 0xFFFF) { p->result = v; return 0; }
      if (fr->show) { if (v.k == V_REF) { char b[96], m[140]; fmt_val(v, b, sizeof b); snprintf(m, sizeof m, "%s: %s\n", p->u->fns[fr->fn].name, b); place_say(p, m, COL_REFUSE); } else if (!is_empty(v)) start_emit(p, show_text(v), COL_TEXT); }
      else PUSH(v);
      return 0; }
    case OP_ITERPREP: { Val a = POP(); Val l;
      if (a.k == V_LIST) l = a; else if (a.k == V_STR && h_ok(a)) { p->sp++; l = split_by(a, "\n", 0); p->sp--; if (l.k == V_LIST && l_count(l) && is_empty(l_get(l, l_count(l) - 1))) H_OBJ[l.h].len -= sizeof(Val); }
      else if (a.k == V_NUM) { Val nv = a; Val out; bi_range(p, &nv, 1, &out); l = out; } else { vm_fail_ref(p, "can't step through this", a); return 1; }
      if (l.k == V_REF) { vm_fail_ref(p, "can't step through this", l); return 1; }
      PUSH(l); PUSH(v_int(0)); p->pc++; return 0; }
    case OP_ITERNEXT: { int loc = code[p->pc + 1], slot = code[p->pc + 2]; uint16_t ex = RD16(p->pc + 3); Val l = p->st[p->sp - 2]; int64_t i = p->st[p->sp - 1].x.n;
      if (!h_ok(l) || i >= (int64_t)l_count(l)) { p->sp -= 2; p->pc = ex; return 0; }
      Val e = l_get(l, (uint32_t)i); p->st[p->sp - 1] = v_int(i + 1); if (loc) p->st[p->base + slot] = e; else u->globals[slot] = e; p->pc += 5; return 0; }
    case OP_INTERP: { int n = code[p->pc + 1]; Val acc = v_str("", 0); int ok = 1; if (acc.k == V_REF) { p->block = B_MEM; p->state = P_WAIT; return 1; }
      ROOT(acc); for (int i = 0; i < n && ok; i++) { Val e = p->st[p->sp - n + i]; if (e.k == V_STR && h_ok(e)) acc = buf_append_val(acc, e, 0, h_len(e), &ok); else { char b[512]; int m = fmt_val(e, b, sizeof b); acc = buf_append(acc, b, (uint32_t)m, &ok); } }
      UNROOT(1); p->sp -= n; PUSH(acc); p->pc += 2; return 0; }
    case OP_GLOB: { Val pat = POP(); p->sp++; Val r = glob_expand(p, pat); p->sp--; PUSH(r); p->pc++; return 0; }
    case OP_RUN: { int r = op_run(p, code[p->pc + 1], code[p->pc + 2]); if (r == 1) { p->pc += 3; return 0; } if (r == 2) return 0; p->state = P_WAIT; return 1; }
    case OP_SHOW: { Val v = POP(); if (v.k == V_REF) { char b[96], m[120]; fmt_val(v, b, sizeof b); snprintf(m, sizeof m, "%s\n", b); place_say(p, m, COL_REFUSE); } else if (!is_empty(v)) { p->pc++; start_emit(p, show_text(v), COL_TEXT); return 0; } p->pc++; return 0; }
    case OP_EMPTY: { Val e = v_str("", 0); PUSH(e); p->pc++; return 0; }
    case OP_LINE: p->src_line = RD16(p->pc + 1); p->pc += 3; return 0;
    default: vm_fail(p, "a broken instruction"); return 1;
  }
}
#endif
