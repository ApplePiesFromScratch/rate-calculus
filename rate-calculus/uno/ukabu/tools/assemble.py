# assemble.py  ukabu/ukabu.ino from its parts: head_ukabu (the SH1106 and the letters), tables.h (make_tables.py), body_ukabu
#   python3 assemble.py [tables.h] [out.ino]
import os, sys
D = os.path.dirname(os.path.abspath(__file__)); C3 = os.path.join(D, "..", "..", "..", "esp32c3", "modosu", "tools")
tables = sys.argv[1] if len(sys.argv) > 1 else os.path.join(D, "tables.h"); out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(D, "..", "ukabu", "ukabu.ino")
font = open(os.path.join(C3, "font.txt")).read(); rows = font[font.index("{", font.index("FACE[52][7]")) + 1:font.index("};", font.index("FACE[52][7]"))].strip()
head = open(os.path.join(D, "head_ukabu.txt")).read().replace("FACE_ROWS", rows)
body = open(os.path.join(D, "body_ukabu.txt")).read().replace("TABLES_HERE\n", open(tables).read())
open(out, "w").write(head + body)
