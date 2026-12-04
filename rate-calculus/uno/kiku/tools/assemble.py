# assemble.py  kiku/kiku.ino from its parts: head_kiku (the SH1106 and the letters), body_kiku
import os
D = os.path.dirname(os.path.abspath(__file__)); C3 = os.path.join(D, "..", "..", "..", "esp32c3", "modosu", "tools")
font = open(os.path.join(C3, "font.txt")).read(); rows = font[font.index("{", font.index("FACE[52][7]")) + 1:font.index("};", font.index("FACE[52][7]"))].strip()
head = open(os.path.join(D, "head_kiku.txt")).read().replace("FACE_ROWS", rows)
open(os.path.join(D, "..", "kiku", "kiku.ino"), "w").write(head + open(os.path.join(D, "body_kiku.txt")).read())
