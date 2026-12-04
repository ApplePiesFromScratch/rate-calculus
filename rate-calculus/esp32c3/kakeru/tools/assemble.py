# assemble.py  kakeru/kakeru.ino from its parts: head, panel, body (with the font and core.h, word for word).
# core.h's struct shapes are lifted to the top, beside the head's own, because the Arduino IDE writes its function
# prototypes above everything else; the rest of core.h goes in unchanged.
import os
D = os.path.dirname(os.path.abspath(__file__))
rd = lambda n: open(os.path.join(D, n)).read()
core = rd("core.h").splitlines(keepends=True)
shapes = [l for l in core if l.startswith("typedef struct")]
rest = "".join(l for l in core if not l.startswith("typedef struct"))
head = rd("head.txt")
anchor = "} Prim;"
i = head.index(anchor); i = head.index("\n", i) + 1
head = head[:i] + "// core.h's shapes (lifted here by assemble.py)\n" + "".join(shapes) + head[i:]
body = rd("body.txt").replace("FONT_HERE\n", rd("font.txt")).replace("CORE_HERE\n", rest)
os.makedirs(os.path.join(D, "..", "kakeru"), exist_ok=True)
open(os.path.join(D, "..", "kakeru", "kakeru.ino"), "w").write(head + rd("panel.txt") + body)
