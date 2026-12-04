#!/usr/bin/env python3
"""check_all.py: the one command. Runs, in order:
  1. tools/check_docs.py clean: every claim and every example output must pass.
  2. tools/check_docs.py once per planted fault (ratecalc/_plant.py): each must make at least one check FAIL.
     A plant that nothing catches means the checks do not cover that rule: that is reported as a failure.
  3. tools/wordlint.py over every .md file.
  4. tests/test_core.py (the core's own tests, each with a planted twin).
  5. The C core (core_c/): built and tested with gcc or cc if one is installed; reported SKIPPED (not passed) otherwise.
  6. Every lesson's checker: it must PASS the reference solution and catch every planted fault (--planted).
Exit 0 only if everything that ran passed. Usage: python3 tools/check_all.py
"""
import os, shutil, subprocess, sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, REPO)
from ratecalc._plant import NAMES


def run(cmd, env_extra=None, cwd=REPO):
    env = dict(os.environ, PYTHONPATH=REPO, **(env_extra or {}))
    env.pop("RC_PLANT", None) if not env_extra or "RC_PLANT" not in env_extra else None
    p = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True)
    return p.returncode, (p.stdout + p.stderr).strip()


results = []
code, out = run([sys.executable, "tools/check_docs.py"])
print(out.splitlines()[-1]); results.append(("docs clean", code == 0))
if code:
    print(out)
for name, why in NAMES.items():
    code, out = run([sys.executable, "tools/check_docs.py"], {"RC_PLANT": name})
    caught = code != 0
    n_fail = sum(1 for l in out.splitlines() if l.startswith("FAIL"))
    print(f"plant {name:18s} ({why}): {'caught by ' + str(n_fail) + ' checks' if caught else 'NOT CAUGHT'}")
    results.append((f"plant {name}", caught))
code, out = run([sys.executable, "tools/wordlint.py"])
print(out.splitlines()[-1]); results.append(("wordlint", code == 0))
if code:
    print(out)
code, out = run([sys.executable, "tests/test_core.py"])
print(out.splitlines()[-1]); results.append(("core tests", code == 0))
if code:
    print(out)
cc = shutil.which("gcc") or shutil.which("cc")
if cc and os.path.isdir(os.path.join(REPO, "core_c")):
    code, out = run(["sh", "-c", f"{cc} -std=c99 -O2 -Wall -Wextra -Werror -o /tmp/rc_core_test core_c/test_core.c core_c/reading.c && /tmp/rc_core_test"])
    print(out.splitlines()[-1] if out else "C core: no output"); results.append(("C core", code == 0))
    if code:
        print(out)
else:
    print("C core: SKIPPED (no gcc or cc found). Not a pass.")
node = shutil.which("node")
if node and os.path.isdir(os.path.join(REPO, "limit")):
    code, out = run(["sh", "-c", f"{sys.executable} limit/desk.py > /dev/null && {node} limit/test.js"])
    print(" / ".join(out.strip().splitlines()[-2:]) if out else "limit bench: no output"); results.append(("limit bench", code == 0))
    if code:
        print(out)
else:
    print("limit bench: SKIPPED (no node found). Not a pass.")
gpp = shutil.which("g++")
if gpp and node:
    code, out = run(["bash", "esp32c3/miseru/tools/check_miseru.sh", "desk"])
    print("MISERU desk: " + " / ".join(out.strip().splitlines()[-3:])); results.append(("MISERU desk", code == 0))
    if code:
        print(out)
else:
    print("MISERU desk: SKIPPED (needs g++ and node). Not a pass.")
if gpp and node:
    code, out = run(["bash", "esp32c3/kagiri/tools/check_kagiri.sh", "desk"])
    print("KAGIRI desk: " + " / ".join(out.strip().splitlines()[-4:])); results.append(("KAGIRI desk", code == 0))
    if code:
        print(out)
else:
    print("KAGIRI desk: SKIPPED (needs g++). Not a pass.")
if gpp:
    code, out = run(["bash", "esp32c3/musubi/tools/check_musubi.sh", "desk"])
    print("MUSUBI desk: " + " / ".join(l for l in out.strip().splitlines() if l.startswith(("PASS", "FAIL", "planted")))[-300:]); results.append(("MUSUBI desk", code == 0))
    if code:
        print(out)
else:
    print("MUSUBI desk: SKIPPED (needs g++). Not a pass.")
if gpp:
    code, out = run(["bash", "esp32c3/modosu/tools/check_modosu.sh", "desk"])
    print("MODOSU desk: " + " / ".join(l[:90] for l in out.strip().splitlines() if l.startswith(("rule, out 3000", "CHECKS", "planted")))); results.append(("MODOSU desk", code == 0))
    if code:
        print(out)
    code, out = run(["bash", "esp32c3/sugata/tools/check_sugata.sh", "desk"])
    print("SUGATA desk: " + " / ".join(l[:90] for l in out.strip().splitlines() if l.startswith(("gap signs", "joint space", "  followed", "planted")))); results.append(("SUGATA desk", code == 0))
    if code:
        print(out)
    code, out = run(["bash", "uno/modosu/tools/check_modosu_uno.sh", "desk"])
    print("MODOSU Uno desk: " + " / ".join(l[:90] for l in out.strip().splitlines() if l.startswith(("HOME", "planted")))); results.append(("MODOSU Uno desk", code == 0))
    if code:
        print(out)
    code, out = run(["bash", "uno/kiku/tools/check_kiku.sh", "desk"])
    print("KIKU desk: " + " / ".join(l[:90] for l in out.strip().splitlines() if l.startswith(("  the true", "  every move", "planted")))); results.append(("KIKU desk", code == 0))
    if code:
        print(out)
    code, out = run(["bash", "uno/ukabu/tools/check_ukabu.sh", "desk"])
    print("UKABU desk: " + " / ".join(l[:90] for l in out.strip().splitlines() if l.startswith(("tables", "planted")))); results.append(("UKABU desk", code == 0))
    if code:
        print(out)
    code, out = run(["bash", "-c", "gcc -DDESK -x c esp32s3/kehai/tools/ear_test.c -o /tmp/kehai_ear_test && /tmp/kehai_ear_test"])
    print("KEHAI frame reader: " + out.strip().splitlines()[-1]); results.append(("KEHAI desk", code == 0))
    if code:
        print(out)
    code, out = run(["bash", "-c", "gcc -O2 esp32s3/mitsumeru/tools/gaze_test.c -o /tmp/gaze_test -lm && /tmp/gaze_test | tail -1 && gcc -O2 -DGAZE_PLANT esp32s3/mitsumeru/tools/gaze_test.c -o /tmp/gaze_plant -lm && ! /tmp/gaze_plant > /dev/null && echo 'planted fault (turns away): caught'"])
    print("MITSUMERU gaze rule: " + " / ".join(out.strip().splitlines()[-2:])); results.append(("MITSUMERU desk", code == 0))
    if code:
        print(out)
    T = "esp32s3/hamon/tools"
    code, out = run(["bash", "-c", f"cd {T} && gcc -O2 tank_test.c -o /tmp/hamon_tank -lm && /tmp/hamon_tank | tail -1 && gcc -O2 -DHAMON_PLANT tank_test.c -o /tmp/hamon_p1 -lm && ! /tmp/hamon_p1 > /dev/null && echo 'planted fault (spring looks back): caught' && gcc -O2 -DHAMON_CAL_PLANT tank_test.c -o /tmp/hamon_p2 -lm && ! /tmp/hamon_p2 > /dev/null && echo 'planted fault (touch axes swapped): caught'"])
    print("HAMON tank rule: " + " / ".join(out.strip().splitlines()[-3:])); results.append(("HAMON desk", code == 0))
    code, out = run(["bash", "-c", f"cd {T} && g++ -O2 -w -I mock bus_test.cpp -o /tmp/hamon_bus && /tmp/hamon_bus | tail -1 && g++ -O2 -w -DBUS_PLANT -I mock bus_test.cpp -o /tmp/hamon_bp && ! /tmp/hamon_bp > /dev/null && echo 'planted fault (pixel bytes swapped): caught'"])
    print("HAMON bus (pretend panel): " + " / ".join(out.strip().splitlines()[-2:])); results.append(("HAMON bus desk", code == 0))
    code, out = run(["bash", "esp32c3/kakeru/tools/check_kakeru.sh", "desk"])
    print("KAKERU desk: " + " / ".join(l[:70] for l in out.strip().splitlines() if l.startswith(("core: ALL", "desk: PASS", "every line")) or "caught" in l)); results.append(("KAKERU desk", code == 0))
    code, out = run(["bash", "esp32s3/yado/tools/check_yado.sh", "desk"])
    n_caught = sum(1 for l in out.splitlines() if "planted fault caught" in l)
    print(f"YADO desk: {'all checks pass' if code == 0 else 'FAIL'}; {n_caught} planted faults caught"); results.append(("YADO desk", code == 0))
    if code:
        print(out)
else:
    print("MODOSU, SUGATA, MODOSU Uno, KIKU desk: SKIPPED (needs g++). Not a pass.")
LESSONS = [("L01_readings", "L01_readings.py"), ("L02_two_cuts", "L02_cuts.json"), ("L03_rules", "L03_rules.py"),
           ("L04_heading", "L04_heading.py"), ("L05_transfer", "L05_transfer.py"), ("L06_lever", "L06_lever.py"),
           ("L07_alphabet", "L07_alphabet.py"), ("L08_fluid", "L08_fluid.py"), ("L09_pattern", "L09_pattern.py"),
           ("L11_dereify", "L11_MAP.md")]
for task, ref in LESSONS:
    c1, o1 = run([sys.executable, f"lessons/{task}/check.py", f"lessons/reference/{ref}"])
    c2, o2 = run([sys.executable, f"lessons/{task}/check.py", "--planted"])
    print(f"lesson {task}: reference {'PASS' if c1 == 0 else 'FAIL'}; {o2.splitlines()[-1].split(': ', 1)[-1]}")
    results.append((f"lesson {task}", c1 == 0 and c2 == 0))
    if c1:
        print(o1)
c3, o3 = run([sys.executable, "lessons/L10_kill_line/check.py", "--planted"])
print(f"lesson L10_kill_line: {o3.splitlines()[-1].split(': ', 1)[-1]} (its reference run needs your own sealed read, so only --planted runs here)")
results.append(("lesson L10_kill_line planted", c3 == 0))
bad = [n for n, ok in results if not ok]
print(f"\ncheck_all: {len(results) - len(bad)} passed, {len(bad)} failed" + (": " + ", ".join(bad) if bad else ""))
sys.exit(1 if bad else 0)
