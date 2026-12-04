# assemble.py  modosu/modosu.ino from its parts: head, panel, font, the rule (modosu_core.h, word for word), body
import os
D = os.path.dirname(os.path.abspath(__file__))
r = lambda n: open(os.path.join(D, n)).read()
body = r("body.txt").replace("FONT_HERE\n", r("font.txt")).replace("CORE_HERE\n", r("modosu_core.h"))
os.makedirs(os.path.join(D, "..", "modosu"), exist_ok=True)
c = r("modosu_core.h"); a = c.index("#ifndef MODOSU_TYPES"); types = c[a:c.index("#endif", a) + 6] + "\n"
head = r("head.txt").replace("typedef struct { int16_t x, y; uint16_t c; char s[60]; } Txt;\n", "typedef struct { int16_t x, y; uint16_t c; char s[60]; } Txt;\n" + types)
open(os.path.join(D, "..", "modosu", "modosu.ino"), "w").write(head + r("panel.txt") + body)
