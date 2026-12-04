# check_map.py  pose counts over joint space (L1 = 240, L2 and L3 from 60 to 460, 50 x 50 settings): the chip's walk (256 headings,
# carried as readings) against a plain walk 16 times finer (4,096 headings, value only), both built from sugata_core.h
import subprocess, sys
D = sys.argv[1]; T = sys.argv[2]
a = subprocess.run([T + "/probe", "m", "255", "0", "160", "273", "212", "257", "240", "60", "460", "60", "460", "50"], capture_output=True, text=True)
b = subprocess.run([T + "/probe_fine", "m", "255", "0", "160", "273", "212", "257", "240", "60", "460", "60", "460", "50"], capture_output=True, text=True)
va = a.stdout.split()[4:]; vb = b.stdout.split()[4:]
same = sum(x == y for x, y in zip(va, vb)); print("joint space: %d of %d settings give the same count (chip walk %s | fine plain walk %s)" % (same, len(va), a.stderr.strip(), b.stderr.strip()))
print("odd counts seen: %d (a whole-number polynomial of even degree has an even number of sign changes round the circle)" % sum(1 for x in va if int(x) % 2))
