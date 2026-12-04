# assemble.py  sugata/sugata.ino from its parts: head, panel, font, the machine (sugata_core.h, with its types lifted first), body
import os
D = os.path.dirname(os.path.abspath(__file__)); r = lambda n: open(os.path.join(D, n)).read()
core = r("sugata_core.h"); a = core.index("#ifndef SUGATA_TYPES"); types = core[a:core.index("#endif", a) + 6] + "\n"
head = r("head.txt").replace("typedef struct { int16_t x, y; uint16_t c; char s[60]; } Txt;\n", "typedef struct { int16_t x, y; uint16_t c; char s[60]; } Txt;\n" + types)
body = r("body.txt").replace("FONT_HERE\n", r("font.txt")).replace("CORE_HERE\n", core)
open(os.path.join(D, "..", "sugata", "sugata.ino"), "w").write(head + r("panel.txt") + body)
