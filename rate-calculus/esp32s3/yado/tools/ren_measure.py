# ren_measure.py  rounds until the last answer, for each variant of REN, layout, air budget and seed, on the shared air.
# Every run's answers are compared with Python's own prime counts: a wrong answer is reported as WRONG, never as a time.
#   python3 ren_measure.py VARIANTS LAYOUTS AIRS SEEDS JOBS [rules]
#   e.g. python3 ren_measure.py round7,new four,g25,g100 500,2000 1,2,3 16
# A variant is a directory of desk_node .so files under /tmp/ren_var (or a path). Prints one line per run and a median table.
import subprocess, sys, os, re, statistics, tempfile, concurrent.futures as cf
def primes_below(n): return sum(1 for k in range(2, n) if all(k % d for d in range(2, int(k ** 0.5) + 1)))
LAY = {"one": ["--n", "1", "--layout", "line"], "four": ["--layout", "four"], "g25": ["--n", "25", "--layout", "grid"], "g100": ["--n", "100", "--layout", "grid"],
       "s25": ["--n", "25", "--layout", "scatter"], "s49": ["--n", "49", "--layout", "scatter"], "line9": ["--n", "9", "--layout", "line"], "ring16": ["--n", "16", "--layout", "ring"]}
def job_set(jobs):
    if jobs == 16: ns = list(range(1500, 3001, 100)); P = 16
    else: ns = list(range(1500, 1500 + 25 * jobs, 25)); P = 32
    return ns, P
def one(var, lay, air, seed, jobs, rules=""):
    ns, P = job_set(jobs); want = ["below %d: %d primes" % (n, primes_below(n)) for n in ns]
    f = tempfile.NamedTemporaryFile("w", delete=False); f.write("\n".join(map(str, ns)) + "\n"); f.close()
    lib = var if "/" in var else "/tmp/ren_var/" + var
    cmd = ["./swarm"] + LAY[lay] + ["--air", str(air), "--seed", str(seed), "--quiet", "--put", "/tmp/ns", f.name] + (["--rules", rules] if rules else [])
    try: r = subprocess.run(cmd, input="#wait 60\ncat /tmp/ns | xargs -P %d examples/primes.k\n" % P, capture_output=True, text=True, errors="replace", timeout=900, env=dict(os.environ, SWARM_LIB=lib))
    except subprocess.TimeoutExpired: os.unlink(f.name); return (var, lay, air, seed, None, "TIMEOUT")
    os.unlink(f.name)
    m = re.findall(r"\[line 2 took (\d+) rounds\]", r.stderr); got = [l for l in r.stdout.split("\n") if l.startswith("below ")]
    refused = [l for l in r.stdout.split("\n") if l.startswith("xargs:")]
    if any(g not in want for g in got): return (var, lay, air, seed, None, "WRONG")
    if got != want: return (var, lay, air, seed, int(m[-1]) if m else None, "refused %d" % len(refused))
    return (var, lay, air, seed, int(m[-1]) if m else None, "exact")
if __name__ == "__main__":
    V, L, A, S, J = sys.argv[1].split(","), sys.argv[2].split(","), [int(x) for x in sys.argv[3].split(",")], [int(x) for x in sys.argv[4].split(",")], int(sys.argv[5])
    rules = sys.argv[6] if len(sys.argv) > 6 else ""
    runs = [(v, l, a, s) for v in V for l in L for a in A for s in S]
    res = []
    with cf.ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as ex:
        for x in ex.map(lambda q: one(q[0], q[1], q[2], q[3], J, rules), runs): res.append(x); print(*x, flush=True)
    print("\nmedian rounds (range) over seeds %s, %d jobs; * = some run not exact" % (sys.argv[4], J))
    print("%-12s %-6s" % ("variant", "air") + "".join("%-20s" % l for l in L))
    for v in V:
        for a in A:
            row = "%-12s %-6d" % (v, a)
            for l in L:
                xs = [r for r in res if r[0] == v and r[1] == l and r[2] == a]; ok = [r[4] for r in xs if r[5] == "exact" and r[4]]
                bad = any(r[5] != "exact" for r in xs)
                row += "%-20s" % ((("%d (%d-%d)" % (statistics.median(ok), min(ok), max(ok))) if ok else "-") + ("*" if bad else ""))
            print(row)
