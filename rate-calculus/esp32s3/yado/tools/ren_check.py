# ren_check.py  REN on the swarm desk: correctness under loss, corruption, a board switched off, wires; speed with more boards.
# Every check compares the output with the exact answer (the prime counts are computed here in Python, separately), so a
# wrong number cannot pass as a slow one. A refusal is never counted as an answer.
#   python3 ren_check.py [quick]        (needs ./swarm and the two desk_node .so files: bash build_swarm.sh)
#   SWARM_LIB=dir to use .so files built with a planted fault.
import subprocess, zlib, random, sys, os, re, tempfile
LIB = os.environ.get("SWARM_LIB", ".")
FLAGS = os.environ.get("REN_FLAGS", "")                    # a planted fault under test goes into the special boards too
def special(name, extra):                                    # the same boards with something extra: a board that computes wrong, a liar
    d = "/tmp/ren_%s_%08x" % (name, zlib.crc32((FLAGS + extra + open("../yado/y_ren.h").read()).encode()))
    if not os.path.exists(d + "/desk_node_board.so"):
        os.makedirs(d, exist_ok=True); subprocess.run("OUT=%s bash build_swarm.sh %s %s > /dev/null 2>&1" % (d, FLAGS, extra), shell=True)
    return d
FLIP = special("flip", "-DREN_PLANT_FLIP=3")                 # board 3 computes wrong, and signs it
LIAR = special("liar", "-DREN_LIAR=13")                      # board 13 says it is next to the home and swallows what it is handed
def primes_below(n): return sum(1 for k in range(2, n) if all(k % d for d in range(2, int(k ** 0.5) + 1)))
def run(args, lines, put=None, timeout=1200, lib=None):
    cmd = ["./swarm"] + args; files = []
    for path, text in (put or {}).items():
        f = tempfile.NamedTemporaryFile("w", delete=False); f.write(text); f.close(); files.append(f.name); cmd += ["--put", path, f.name]
    env = dict(os.environ, SWARM_LIB=lib or LIB)
    try: r = subprocess.run(cmd, input="\n".join(lines) + "\n", capture_output=True, text=True, errors="replace", timeout=timeout, env=env)   # bytes a fault let through are judged, not a crash
    except subprocess.TimeoutExpired: return "", "TIMEOUT", -1
    finally:
        for f in files: os.unlink(f)
    return r.stdout, r.stderr, r.returncode
def took(err, k): m = re.findall(r"\[line %d took (\d+) rounds\]" % k, err); return int(m[-1]) if m else -1
def books(err): return "books shut on every board" in err
fails = 0
def check(ok, what):
    global fails; print("  %s  %s" % ("pass" if ok else "FAIL", what)); fails += 0 if ok else 1
quick = len(sys.argv) > 1 and sys.argv[1] == "quick"
NS = list(range(1500, 3001, 100)); want = ["below %d: %d primes" % (n, primes_below(n)) for n in NS]
put = {"/tmp/ns": "\n".join(map(str, NS)) + "\n"}
job = ["#wait 60", "cat /tmp/ns | xargs -P 16 examples/primes.k"]
def answers(out): return [l for l in out.split("\n") if l.startswith("below ")]

print("REN on the swarm desk (boards are desk_node copies; one shared air, swarm.cpp's model, 2000 byte-times a round)")
print("1) the four boards on a desk: named boards, the home's files from a board, a shared list")
out, err, rc = run(["--layout", "four"], ["#wait 60", "on ESP32 seq 1 3", "on C3 examples/primes.k 200", "echo from the home > /tmp/note", "on 3 cat /tmp/note",
                                           "on C3 wc /tmp/note", "on 9 seq 1 2", "cat /tmp/ns | xargs -P 16 examples/primes.k"], put)
check("\n1\n2\n3\n" in out and "below 200: %d primes" % primes_below(200) in out and "\nfrom the home\n" in out and "1 3 14 /tmp/note" in out, "a named board runs it and reads the home's files")
check("on: 9: no such" in out, "a board that is not there is refused by name")
check(answers(out)[-16:] == want and books(err), "16 prime counts, each exact, in order; books shut on all four boards")
print("2) speed: the same 16 counts on 1, 4, 25 and 100 boards (rounds until the last answer)")
speeds = {}
for name, args in ([("1", ["--n", "1", "--layout", "line"]), ("4", ["--layout", "four"]), ("25", ["--n", "25", "--layout", "grid"]), ("100", ["--n", "100", "--layout", "grid"])] if not quick else [("1", ["--n", "1", "--layout", "line"]), ("25", ["--n", "25", "--layout", "grid"])]):
    out, err, rc = run(args, job, put); speeds[name] = took(err, 2); ok = answers(out) == want and books(err)
    print("   %3s boards: %4d rounds  %s" % (name, speeds[name], "exact" if ok else "WRONG"))
    if not ok: check(False, "%s boards gave the exact answers" % name)
check(speeds.get("25", 10**9) * 2 < speeds["1"], "25 boards finish in under half the rounds one board needs")
print("3) a lossy, noisy air: 10% of frames lost, 6% with a byte changed (25 boards)")
out, err, rc = run(["--n", "25", "--layout", "grid", "--loss", "100", "--corrupt", "60", "--seed", "7"], job, put)
bad = re.search(r"refused: sum (\d+)", err); bad = int(bad.group(1)) if bad else 0
check(answers(out) == want and books(err) and bad > 0, "every count exact; %d changed frames refused by their sums; books shut" % bad)
print("4) a board switched off in the middle of its work (four boards; board 3 off at round 95)")
out, err, rc = run(["--layout", "four", "--kill", "3@95"], job, put)
rec = re.search(r"after a lost board (\d+)", err); rec = int(rec.group(1)) if rec else 0
check(answers(out) == want and rec > 0 and books(err), "every answer exact: the job board 3 held had written nothing, so it was called again elsewhere (%d)" % rec)
TALLY = 'append("/tmp/log", "began $args\\n")\nlet k = 0\nwhile k < 20000 { k = k + 1 }\necho "done $args"\n'
STEPS = 'let i = 0\nwhile i < 6 {\n  let k = 0\n  while k < 3000 { k = k + 1 }\n  echo "step $i of $args"\n  i = i + 1\n}\n'
out, err, rc = run(["--layout", "four", "--kill", "3@85"], ["#wait 60", "cat /tmp/abc | xargs -P 3 /tmp/tally.k", "cat /tmp/log"], {"/tmp/abc": "a\nb\nc\n", "/tmp/tally.k": TALLY})
lost = [l for l in out.split("\n") if l.startswith("xargs:")]
check(len(lost) == 1 and lost[0].endswith(": lost 3") and all(out.count('began ["%s"]' % w) == 1 for w in "abc"), "a job that had written when its board went: 'lost 3' by name; each write happened once")
out, err, rc = run(["--layout", "four", "--kill", "3@80"], ["#wait 60", "cat /tmp/abc | xargs -P 3 /tmp/steps.k"], {"/tmp/abc": "a\nb\nc\n", "/tmp/steps.k": STEPS})
rec = re.search(r"after a lost board (\d+)", err); rec = int(rec.group(1)) if rec else 0
steps = [l for l in out.split("\n") if l.startswith("step ")]
check(rec > 0 and len(steps) == 18 and len(set(steps)) == 18, "a job called again after part of its output was shown: every line once (%d lines, %d called again)" % (len(steps), rec))
print("5) routes heal: on a 5 x 5 grid the two boards next to the home go off; jobs still reach the far corner")
w300 = "below 300: %d primes" % primes_below(300); heal = []
for far in (25, 21, 5):                                     # asked again every 11 rounds, as a person would, until it answers
    out, err, rc = run(["--n", "25", "--layout", "grid", "--kill", "2@40", "--kill", "6@40"], ["#wait 220"] + sum([["#wait 10", "on %d examples/primes.k 300" % far] for _ in range(20)], []))
    tries = [l for l in out.split("\n") if l.startswith("below") or l.startswith("on:")]; k = next((i for i, l in enumerate(tries) if l == w300), None); heal.append(k)
check(all(k is not None for k in heal), "three far boards answer after the near ones went off (tries from round 220, 11 rounds apart: %s)" % heal)
print("6) a wire: the S3 and an ESP32 joined by two wires, radio range too short for anything else")
out, err, rc = run(["--layout", "four", "--range", "3", "--wire", "1-2"], ["#wait 60", "on 2 examples/primes.k 400", "nodes"], put)
check("below 400: %d primes" % primes_below(400) in out and "wire" in err and re.search(r"wire (\d+) frames", err) and int(re.search(r"wire (\d+) frames", err).group(1)) > 0, "the job goes over the wire and comes back exact")
print("7) two copies on two boards (xargs -2), on four boards where board 3 computes wrong and signs it")
out, err, rc = run(["--layout", "four"], ["#wait 60", "cat /tmp/ns | xargs -P 8 examples/primes.k"], put, lib=FLIP)
once_wrong = [l for l in answers(out) if l not in want]
print("   once: %d of 16 answers wrong, each with a good print (the print checks the air, not the board)" % len(once_wrong))
out, err, rc = run(["--layout", "four"], ["#wait 60", "cat /tmp/ns | xargs -2 -P 8 examples/primes.k"], put, lib=FLIP)
got = answers(out); dis = [l for l in out.split("\n") if "disagree" in l]
check(all(a in want for a in got) and len(got) + len(dis) == 16 and dis and all("board 3" in l for l in dis), "twice: no wrong answer; %d disagreements, each naming board 3" % len(dis))
out, err, rc = run(["--layout", "four"], ["#wait 60", "cat /tmp/ns | xargs -2 -P 8 examples/primes.k", "twice /tmp/tally.k z", "cat /tmp/log"], dict(put, **{"/tmp/tally.k": TALLY}))
once = re.search(r"writes refused \(once\) (\d+)", err); once = int(once.group(1)) if once else 0
check(answers(out) == want and once == 2 and "began" not in out and 'done ["z"]' in out, "twice on good boards: all 16 exact; a write in a job run twice is refused (once), not done twice")
if True:
    print("8) a board switched on late, after the swarm has gone quiet, is found and used (5 x 5 grid, board 25 on at round 700)")
    lines = ["#wait 701"] + sum([["#wait 10", "on 25 examples/primes.k 30"] for _ in range(30)], [])
    out, err, rc = run(["--n", "25", "--layout", "grid", "--late", "25@700"], lines)
    tries = [l for l in out.split("\n") if l.startswith("below") or l.startswith("on:")]
    k = next((i for i, l in enumerate(tries) if l.startswith("below")), None)
    check(k is not None and k <= 20 and "below 30: 10 primes" in out, "board 25 answers after %s tries, 11 rounds apart" % k)
print("9) the home picks the rules (ren thin); they ride the beacons to every board (5 x 5 grid)")
out, err, rc = run(["--n", "25", "--layout", "grid"], ["#wait 60", "ren thin", "#wait 300", "on 25 ren", "on 13 ren", "cat /tmp/ns | xargs -P 16 examples/primes.k"], put)
check(out.count("rules (thin)") == 3 and answers(out) == want, "boards 25 and 13 follow the home's rules within 300 rounds; 16 counts exact under them")
print("10) a liar: board 13, in the middle of a 5 x 5 grid, says it is next to the home and swallows everything it is handed")
w300 = "below 300: %d primes" % primes_below(300); behind = []
for far in (19, 20, 24, 25, 14, 18):
    out, err, rc = run(["--n", "25", "--layout", "grid"], ["#wait 120"] + sum([["#wait 10", "on %d examples/primes.k 300" % far] for _ in range(25)], []), lib=LIAR)
    t = [l for l in out.split("\n") if l.startswith("below") or l.startswith("on:")]; behind.append(next((i for i, l in enumerate(t) if l == w300), None))
check(sum(k is not None for k in behind) >= 5, "boards behind it are found by other ways (the home's answers are the evidence): tries %s" % behind)
print("11) the home reboots while boards hold its jobs; new jobs reuse the old numbers")
P4 = {"/tmp/a": "1500\n1600\n1700\n1800\n", "/tmp/b": "2900\n3000\n2950\n2850\n", "/tmp/c": "1000\n1100\n1200\n1300\n"}
cw = ["below %d: %d primes" % (n, primes_below(n)) for n in (1000, 1100, 1200, 1300)]; okc = 0
for at in (125, 135):
    out, err, rc = run(["--layout", "four", "--reboot", "1@%d" % at], ["#wait 60"] + ["cat /tmp/%s | xargs -P 4 examples/primes.k" % x for x in "abac"], P4)
    okc += [l for l in out.split("cat /tmp/c")[-1].split("\n") if l.startswith("below") or l.startswith("xargs")] == cw
check(okc == 2, "every answer to the new list is its own (the home's epoch names which life a job belongs to)")
print("12) a board's long output through a pipe that streams (20000 lines)")
out, err, rc = run(["--layout", "four"], ["#wait 60", "on 3 seq 1 20000 | wc"])
check("20000 20000 108894" in out, "on 3 seq 1 20000 | wc: 20000 20000 108894 (wc counts a line at a time)")
print("13) a job's error on a board comes home, naming the file as the home knows it")
out, err, rc = run(["--layout", "four"], ["#wait 60", "on 3 /tmp/bad.k"], {"/tmp/bad.k": 'echo "start"\nlet x = 1 +\n'})
check("/tmp/bad.k:2: a value was expected here" in out, "on 3 /tmp/bad.k: /tmp/bad.k:2: a value was expected here")
print("14) work goes where its files are: 48 jobs over six experts (each a file of 380 weights), 25 boards")
NOAFF = special("noaff", "-DREN_NO_AFFINITY")
rng = random.Random(10); EJ = [(rng.randint(1, 6), rng.randint(1, 99)) for _ in range(48)]
WR = random.Random(5); WE = [[WR.randint(-99, 99) for _ in range(380)] for e in range(6)]
ew = ["expert %d on %d: %d" % (e, x, sum(WE[e - 1][i] * ((x + i) % 7 - 3) for i in range(380))) for e, x in EJ]
ship = {}
for name, lb in (("affinity", LIB), ("none", NOAFF)):
    out, err, rc = run(["--n", "25", "--layout", "grid"], ["#wait 60", "cat /tmp/ex | xargs -P 8"], {"/tmp/ex": "\n".join("examples/expert%d.k %d" % j for j in EJ) + "\n"}, lib=lb)
    m = re.search(r"bytes shipped (\d+)", err); ship[name] = (int(m.group(1)) if m else 0, [l for l in out.split("\n") if l.startswith("expert ")] == ew)
check(ship["affinity"][1] and ship["none"][1] and ship["affinity"][0] * 4 < ship["none"][0] * 3, "all 48 exact both ways; bytes shipped %d with affinity, %d without" % (ship["affinity"][0], ship["none"][0]))
if not quick:
    print("15) 300 jobs, past the 256 a job number's low byte holds")
    out, err, rc = run(["--layout", "four"], ["#wait 60", "cat /tmp/n300 | xargs -P 16 examples/primes.k"], {"/tmp/n300": "\n".join(str(n) for n in range(40, 340)) + "\n"})
    check(answers(out) == ["below %d: %d primes" % (n, primes_below(n)) for n in range(40, 340)], "all 300 exact")
print("%s (%d failing)" % ("ALL PASS" if not fails else "SOME FAIL", fails))
sys.exit(1 if fails else 0)
