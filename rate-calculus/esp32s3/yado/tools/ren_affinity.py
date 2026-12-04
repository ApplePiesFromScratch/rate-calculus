# ren_affinity.py  48 jobs over six "experts" (each a file of 380 weights), in a random order: with affinity (a board that
# keeps a job's files gets it first) and without (the null), on the same air and seeds. Answers checked against Python.
import subprocess, os, re, random, statistics, sys
def expert_weights():
    rng = random.Random(5); return [[rng.randint(-99, 99) for _ in range(380)] for e in range(6)]
W = expert_weights()
def answer(e, x): return "expert %d on %d: %d" % (e, x, sum(W[e - 1][i] * ((x + i) % 7 - 3) for i in range(380)))
def jobs(seed):
    rng = random.Random(9 + seed); return [(rng.randint(1, 6), rng.randint(1, 99)) for _ in range(48)]
LAY = {"four": ["--layout", "four"], "g25": ["--n", "25", "--layout", "grid"], "s25": ["--n", "25", "--layout", "scatter"]}
res = {}
for var in ("aff", "noaff"):
    for lay in sys.argv[1].split(","):
        for air in [int(a) for a in sys.argv[2].split(",")]:
            for seed in (1, 2, 3):
                J = jobs(seed); f = "/tmp/exjobs_%d" % seed; open(f, "w").write("\n".join("examples/expert%d.k %d" % j for j in J) + "\n")
                r = subprocess.run(["./swarm"] + LAY[lay] + ["--air", str(air), "--seed", str(seed), "--quiet", "--put", "/tmp/ex", f], input="#wait 60\ncat /tmp/ex | xargs -P 8\n",
                                   capture_output=True, text=True, errors="replace", env=dict(os.environ, SWARM_LIB="/tmp/ren_var/" + var))
                got = [l for l in r.stdout.split("\n") if l.startswith("expert ")]; exact = got == [answer(*j) for j in J]
                rounds = int(re.findall(r"line 2 took (\d+)", r.stderr)[-1]); shipped = int(re.search(r"bytes shipped (\d+)", r.stderr).group(1))
                res.setdefault((var, lay, air), []).append((rounds, shipped, exact))
for k, v in sorted(res.items()):
    print("%-6s %-5s air %-5d rounds %-5d bytes shipped %-7d exact %s" % (k[0], k[1], k[2], statistics.median(x[0] for x in v), statistics.median(x[1] for x in v), all(x[2] for x in v)))
