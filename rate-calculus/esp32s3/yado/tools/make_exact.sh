#!/bin/bash
# make_exact.sh  exact_c3/: the sketch, the core headers, and the lines as a C table.
cd "$(dirname "$0")"; mkdir -p exact_c3; cp exact_body.ino exact_c3/exact_c3.ino
for h in y_num.h y_heap.h koto.h y_fs.h y_kern.h y_vm.h y_tty.h y_shell.h y_edit.h y_rootfs.h y_font.h y_paint.h y_ren.h yado_core.h; do cp ../yado/$h exact_c3/; done
python3 - <<'PY'
lines=[l.rstrip('\n') for l in open('exact_lines.txt') if l.strip()]
esc=lambda s: s.replace('\\','\\\\').replace('"','\\"')
open('exact_c3/exact_lines.h','w').write('static const char *const EXACT_LINES[] = {\n'+''.join('  "%s",\n'%esc(l) for l in lines)+'  0 };\n')
PY
