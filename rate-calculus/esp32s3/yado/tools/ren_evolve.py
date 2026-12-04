# ren_evolve.py  the rules of REN, evolved on the swarm desk (shared air), with a null: random search at the same budget.
# A genome is a set of RenRules values (whole numbers). Fitness: the median rounds over the training scenarios.
# A genome with ANY run that is not exact (a wrong answer, a refusal, a timeout) dies: exactness is never traded for speed.
# Afterwards the default, the evolved best and the random best are run on scenarios neither search saw (held out).
#   python3 ren_evolve.py [generations] [population] [seed] [vary]   results: ren_evolve_out.txt (or _vary) and stdout
# vary: each generation meets a new world (scenarios and seeds drawn afresh from a pool, the parents judged again in it), as
# a population under changing conditions; the held-out layouts s49 and line9 are never in the pool, nor seeds 11-13.
import sys, os, random, statistics, json, concurrent.futures as cf
from ren_measure import one
VAR = "/tmp/ren_var/now"
# (index in RenRules, name, default, low, high)
GENES = [(0, "link_theta", 12000, 2000, 40000), (1, "lay_heard", 9000, 1000, 30000), (3, "forget_every", 2, 1, 16), (4, "beacon_every", 24, 4, 96),
         (5, "report_every", 256, 32, 2048), (6, "stim0", 24000, 4000, 60000), (7, "stim_step", 6000, 500, 30000), (8, "stim_hop", 1000, 0, 8000),
         (9, "offer_every", 20, 4, 80), (10, "theta0", 20000, 0, 50000), (13, "load_step", 30000, 0, 60000), (14, "home_step", 30000, 0, 60000),
         (15, "rto0", 16, 4, 64), (20, "keep", 100, 16, 400), (23, "regrant", 160, 40, 600), (24, "beacon_max", 192, 24, 1024),
         (25, "quiet_k", 3, 1, 8), (27, "ask_wait", 24, 4, 120), (29, "want_jump", 12000, 1000, 60000), (32, "ask_raise", 4, 0, 16)]
DEFAULT = [g[2] for g in GENES]
TRAIN = [("four", 250), ("g25", 500), ("s25", 2000), ("g100", 500), ("line9", 500)]
TRAIN_SEEDS = [1, 2]
TEST = [("s49", 500), ("ring16", 500), ("g25", 250), ("g100", 2000), ("line9", 250), ("four", 2000)]
TEST_SEEDS = [11, 12, 13]
POOL = [(l, a) for l in ("four", "g25", "g100", "s25", "ring16") for a in (250, 500, 2000)]
def rules(g): return ",".join("%d=%d" % (GENES[i][0], v) for i, v in enumerate(g))
def clip(i, v): return max(GENES[i][3], min(GENES[i][4], int(v)))
def evaluate(g, scen, seeds, jobs=16):
    rs = []
    for lay, air in scen:
        for s in seeds:
            r = one(VAR, lay, air, s, jobs, rules(g))
            if r[5] != "exact" or not r[4]: return None, "%s@%d seed %d: %s" % (lay, air, s, r[5])
            rs.append(r[4])
    return statistics.median(rs), rs
def mutate(g, rng):
    h = list(g)
    for i in range(len(h)):
        if rng.randrange(4) == 0:                          # each gene: a quarter of the time, scaled by 1/2..2 (or nudged if small)
            v = h[i]; f = rng.choice([1, 2, 3, 5, 6, 8]) / 4 if v > 8 else None
            h[i] = clip(i, v * f if f else v + rng.choice([-2, -1, 1, 2]))
    return h
def cross(a, b, rng): return [a[i] if rng.randrange(2) else b[i] for i in range(len(a))]
def rand_genome(rng): return [rng.randint(GENES[i][3], GENES[i][4]) for i in range(len(GENES))]
def main():
    gens = int(sys.argv[1]) if len(sys.argv) > 1 else 10; pop_n = int(sys.argv[2]) if len(sys.argv) > 2 else 12; seed = int(sys.argv[3]) if len(sys.argv) > 3 else 1
    vary = len(sys.argv) > 4 and sys.argv[4] == "vary"
    rng = random.Random(seed); out = open("ren_evolve_out%s.txt" % ("_vary" if vary else ""), "w")
    world = {"scen": TRAIN, "seeds": TRAIN_SEEDS}
    def say(*a): s = " ".join(str(x) for x in a); print(s, flush=True); out.write(s + "\n"); out.flush()
    ex = cf.ThreadPoolExecutor(max_workers=os.cpu_count() or 2)
    def score_all(gs): return list(ex.map(lambda g: evaluate(g, world["scen"], world["seeds"]), gs))
    dead = [0]; wrong_kinds = {}
    def fit(res):
        f, info = res
        if f is None: dead[0] += 1; k = info.split(": ")[-1]; wrong_kinds[k] = wrong_kinds.get(k, 0) + 1; return 10 ** 9
        return f
    d0 = evaluate(DEFAULT, TRAIN, TRAIN_SEEDS); say("default on training:", d0[0], d0[1])
    pop = [DEFAULT] + [mutate(DEFAULT, rng) for _ in range(pop_n - 1)]
    fits = [fit(r) for r in score_all(pop)]; evals = pop_n; history = []
    for gen in range(gens):
        order = sorted(range(len(pop)), key=lambda i: fits[i]); say("gen %d: best %s median %s (dead so far %d)" % (gen, fits[order[0]], statistics.median(fits), dead[0]))
        history.append(fits[order[0]])
        keep = [pop[i] for i in order[:pop_n // 3]]; kfit = [fits[i] for i in order[:pop_n // 3]]
        kids = []
        while len(kids) < pop_n - len(keep):
            a, b = rng.sample(range(len(keep)), 2) if len(keep) > 1 else (0, 0)
            pa = keep[a] if kfit[a] <= kfit[b] else keep[b]; c, d = rng.sample(range(len(keep)), 2) if len(keep) > 1 else (0, 0)
            pb = keep[c] if kfit[c] <= kfit[d] else keep[d]; kids.append(mutate(cross(pa, pb, rng), rng))
        if vary:                                            # a new world: the parents are judged again in it, beside their children
            wr = random.Random(seed * 7919 + gen); world["scen"] = wr.sample(POOL, 5); world["seeds"] = [100 + gen * 2, 101 + gen * 2]
            kfit = [fit(r) for r in score_all(keep)]; evals += len(keep)
        kf = [fit(r) for r in score_all(kids)]; evals += len(kids)
        pop = keep + kids; fits = kfit + kf
    if vary:                                                # the last world decides nothing alone: the survivors are judged on the whole pool
        world["scen"] = POOL; world["seeds"] = [7]; fits = [fit(r) for r in score_all(pop)]; evals += len(pop)
    bi = min(range(len(pop)), key=lambda i: fits[i]); best = pop[bi]
    say("evolved best on training:", fits[bi], "after", evals, "genomes;", dead[0], "died (not exact):", wrong_kinds)
    # the null: random search, the same number of genomes
    rrng = random.Random(seed + 1000); rpop = [rand_genome(rrng) for _ in range(evals)]; dead[0] = 0; wrong_kinds.clear()
    rf = [fit(r) for r in score_all(rpop)]; ri = min(range(len(rpop)), key=lambda i: rf[i])
    say("random search best on training:", rf[ri], "of", evals, "genomes;", dead[0], "died:", wrong_kinds)
    say("evolved:", json.dumps({GENES[i][1]: v for i, v in enumerate(best)}))
    say("random best:", json.dumps({GENES[i][1]: v for i, v in enumerate(rpop[ri])}))
    # held out
    say("held out (scenarios and seeds neither search saw): median rounds, and each scenario's median")
    for name, g in [("default", DEFAULT), ("evolved", best), ("random best", rpop[ri])]:
        per = []
        allr = []
        for sc in TEST:
            f, info = evaluate(g, [sc], TEST_SEEDS)
            per.append("%s@%d %s" % (sc[0], sc[1], f if f is not None else "NOT EXACT (%s)" % info)); allr += info if f is not None else []
        say("  %-12s %s | %s" % (name, statistics.median(allr) if allr else "-", "; ".join(per)))
    for name, g in [("default", DEFAULT), ("evolved", best)]:
        f, info = evaluate(g, [("g25", 500), ("s49", 500)], TEST_SEEDS, jobs=64); say("  64 jobs, %-8s %s %s" % (name, f, info if f is None else ""))
main()
