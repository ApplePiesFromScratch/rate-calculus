# assemble.py  modosu_uno/modosu_uno.ino from its parts: head_uno, the rule (the C3's modosu_core.h, word for word), body_uno
import os, re
D = os.path.dirname(os.path.abspath(__file__)); C3 = os.path.join(D, "..", "..", "..", "esp32c3", "modosu", "tools")
r = lambda p: open(p).read()
core = r(os.path.join(C3, "modosu_core.h")); a = core.index("#ifndef MODOSU_TYPES"); types = core[a:core.index("#endif", a) + 6]
font = r(os.path.join(C3, "font.txt")); rows = font[font.index("{", font.index("FACE[52][7]")) + 1:font.index("};", font.index("FACE[52][7]"))].strip()
head = r(os.path.join(D, "head_uno.txt")).replace("TYPES_HERE", types).replace("FACE_ROWS", rows)
body = r(os.path.join(D, "body_uno.txt")).replace("CORE_HERE\n", core)
open(os.path.join(D, "..", "modosu_uno", "modosu_uno.ino"), "w").write(head + body)
