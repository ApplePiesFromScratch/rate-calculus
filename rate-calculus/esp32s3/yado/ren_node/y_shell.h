// y_shell.h  the shell: a place whose program is whatever you type. Each line is compiled into the shell's own unit and run;
// a line that defines a function keeps its code, any other line's code is taken back after it runs. Then the prompt again.
#ifndef Y_SHELL_H
#define Y_SHELL_H
static uint16_t shell_line_start; static int sh_keep_code;
static int shell_id;
static void shell_prompt(Place *p) {
  if (!p->u) return;
  p->sp = 0; p->fp = 0; p->base = 0; p->emitting = 0;
  if (!sh_keep_code) p->u->ncode = shell_line_start;   // the line's code goes; its functions (if it made any) stay
  sh_keep_code = 0;
  for (int i = 0; i < NPLACE; i++) if (PL[i].state == P_END && PL[i].parent == p->id) PL[i].state = P_FREE;
  char pr[FS_PATH + 8]; snprintf(pr, sizeof pr, "%s $ ", p->cwd);
  p->line = v_ref(RF_NOSUCH, 0); p->pc = 0xFFFE; p->state = P_WAIT; p->block = B_LINE; fg_place = p->id;
  tty_want_line(p->id, pr);
}
static int shell_line(Place *p) {                         // a line has come: compile it, and run it
  static char src[LINE_MAX + 2]; uint32_t n = h_ok(p->line) ? h_len(p->line) : 0; if (n > LINE_MAX) n = LINE_MAX;
  if (n) memcpy(src, h_ptr(p->line), n); src[n] = 0; p->line = v_ref(RF_NOSUCH, 0);
  shell_line_start = p->u->ncode;
  static Comp comp; int entry = koto_compile_i(p->u, src, (int)n, &comp, 1);
  if (entry < 0) { char b[120]; snprintf(b, sizeof b, "koto: %s\n", comp.msg); place_say(p, b, COL_REFUSE); p->u->ncode = shell_line_start; shell_prompt(p); return 1; }
  sh_keep_code = comp.defined_fn;
  if (p->u->ncode > UNIT_CODE - 1024) place_say(p, "koto: the shell's unit is nearly full of functions\n", COL_REFUSE);
  p->pc = (uint16_t)entry; p->state = P_RUN; return 0;
}
static Unit *shell_unit;
static void shell_boot(const char *first_line) {         // the shell place, and the first line it runs
  shell_unit = unit_new("shell"); Place *p = pl_new("shell", 0); p->is_shell = 1; p->u = shell_unit; p->fin = 0; p->fout = 0; strcpy(p->cwd, "/home");
  shell_id = p->id; shell_line_start = 0; p->line = v_cstr(first_line); p->pc = 0xFFFE; p->state = P_RUN; fg_place = p->id;
}
#endif
