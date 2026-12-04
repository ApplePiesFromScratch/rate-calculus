# sched_test.py  the flux scheduler with hogs: two programs that never wait, run in the background, while the shell is used.
# The shell must answer every line within a few latches, the hogs must still get turns, and the books must shut.
# Plant: a desk built with -DYADO_FLUX_PLANT (a hog is never reconfigured) must FAIL.
#   python3 sched_test.py        (DESK=... to choose the desk binary)
import subprocess, sys, os, tempfile, re
desk = os.environ.get("DESK", "./yado_desk")
f = tempfile.NamedTemporaryFile("w", suffix=".k", delete=False); f.write("let n = 0\nwhile true { n = n + 1 }\n"); f.close()
lines = ["/tmp/spin.k &", "/tmp/spin.k &"] + ["echo answer %d" % i for i in range(30)] + ["ps", "books"]
try: r = subprocess.run([desk, "--plain", "--waits", "--put", "/tmp/spin.k", f.name], input="\n".join(lines) + "\n", capture_output=True, text=True, timeout=120)
except subprocess.TimeoutExpired: print("  FAIL  the desk did not finish"); sys.exit(1)
os.unlink(f.name)
waits = [int(x) for x in re.findall(r"\[wait (\d+)\]", r.stderr)]
answered = sum(1 for i in range(30) if ("\nanswer %d\n" % i) in r.stdout)
echo_waits = waits[3:33] if len(waits) >= 33 else waits
spins = [int(m) for m in re.findall(r"^\s+\d+\s+/tmp/spin\.k\s+\w+\s+\d+\s+(\d+)\s*$", r.stdout, re.M)]   # ps: ID NAME STATE HISTORY STEPS
print("   %d of 30 lines answered; waits per line (latches): worst %s, all %s" % (answered, max(echo_waits) if echo_waits else "-", echo_waits[:12]))
print("   ps: the two hogs took %s steps" % spins)
books = "flux: field + histories = 60000 (G0 60000) shut" in r.stdout
ok1 = answered == 30 and echo_waits and max(echo_waits) <= 60
ok2 = len(spins) == 2 and min(spins) > 1000
print("  %s  with two hogs running, the shell answers every line within 60 latches" % ("pass" if ok1 else "FAIL"))
print("  %s  the hogs are still there, taking turns" % ("pass" if ok2 else "FAIL"))
print("  %s  the flux books shut (field + histories = G0)" % ("pass" if books else "FAIL"))
sys.exit(0 if ok1 and ok2 and books else 1)
