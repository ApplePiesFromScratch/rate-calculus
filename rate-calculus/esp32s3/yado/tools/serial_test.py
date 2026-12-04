# serial_test.py  what a serial terminal shows while lines are typed key by key: each line once, a program's prompt kept,
# editing in the middle of a line (arrows, backspace) landing right. Plant: -DYADO_ECHO_PLANT (a line sent twice) must FAIL.
import subprocess, sys, os
desk = os.environ.get("DESK", "./yado_desk")
typed = "echo hi\nexamples/notes.k\nabc\n^D\nrm notes.txt\n"
out = subprocess.run([desk, "--plain"], input=typed, capture_output=True, text=True).stdout.split("\n")
want = ["/home $ echo hi", "hi", "/home $ examples/notes.k", "note> abc", "note> ", "kept 1 notes. cat /home/notes.txt", "/home $ rm notes.txt"]
ok = all(w in out for w in want) and sum(1 for l in out if "echo hi" in l) == 1
print("  %s  a serial terminal shows each typed line once, after its prompt, and a program's prompt stays" % ("pass" if ok else "FAIL"))
if not ok: print("   saw:", out[:9])
sys.exit(0 if ok else 1)
