# assemble.py  musubi/musubi.ino from its parts: head, panel, knots, font, core, body
import os
D = os.path.dirname(os.path.abspath(__file__)); K = os.path.join(D, "..", "..", "kagiri", "tools")
head = open(os.path.join(D, "head.txt")).read(); common = open(os.path.join(D, "panel.txt")).read(); font = open(os.path.join(D, "font.txt")).read()
body = open(os.path.join(D, "body.txt")).read().replace("FONT_HERE\n", font).replace("CORE_HERE\n", open(os.path.join(D, "core_final.h")).read())
knots = open(os.path.join(D, "knots.h")).read()
open(os.path.join(D, "..", "musubi", "musubi.ino"), "w").write(head + common + "// ---------------------------------------------------------------- the knots\n" + knots + body)
