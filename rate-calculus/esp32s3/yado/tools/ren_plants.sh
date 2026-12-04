#!/bin/bash
# ren_plants.sh  each REN planted fault, built into its own boards; ren_check.py must FAIL on each.
#   NOSUM           frames are not checked against their sums (6% of frames changed in check 3 get through)
#   NOPRINT         with NOSUM: job prints are not compared at the home either
#   NOTRAIL         no trail is laid, so frames cannot find their way down to a board beyond the home's neighbours
#   RECALL_ANY      a job is called again after its board was lost even when it had written (a write done twice)
#   NOPREFIX        a job called again shows its output from the start again (lines shown twice)
#   TWICE_SAME      both copies of a job run twice may go to the same board (with board 3 computing wrong: wrong answers pass)
#   DEAF            the beacons never speed up again after a change (first run as an ablation: healing failed in 5 of 9)
#   NORULES         boards ignore the rules the home picked
#   TRUSTING        silence where the home's answer was due never cuts a way (the liar keeps its boards)
#   NOEPOCH         every life of the home is the same life (a rebooted home's jobs get old answers)
#   SAYLOCAL        a job's errors stay on the board's own glass
#   NO_AFFINITY     work does not go where its files are
# and one ablation, reported for what it shows: the link threshold (NOTHETA). Removing it changes no check: it is not
# load-bearing in these checks, and that is said.
cd "$(dirname "$0")"; T=${TMPDIR:-/tmp}/ren_plants; mkdir -p $T; status=0
plant() {   # name, flags (they go into the special boards too: the faulty one, the liar)
  D=$T/$1; mkdir -p $D; OUT=$D bash build_swarm.sh $2 > /dev/null 2>&1 || { echo "  build failed: $1"; status=1; return; }
  if SWARM_LIB=$D REN_FLAGS="$2" python3 ren_check.py quick > $D/out.txt 2>&1; then echo "  planted fault NOT caught: $1"; status=1
  else echo "  planted fault caught: $1: $(grep -m1 FAIL $D/out.txt | sed 's/^ *//' | cut -c1-90)"; fi
}
ablate() {
  D=$T/$1; mkdir -p $D; OUT=$D bash build_swarm.sh $2 > /dev/null 2>&1
  if SWARM_LIB=$D python3 ren_check.py quick > $D/out.txt 2>&1; then echo "  ablation $1: every check still passes without it (not load-bearing in these checks)"
  else echo "  ablation $1: a check fails without it: $(grep -m1 FAIL $D/out.txt | sed 's/^ *//' | cut -c1-80)"; fi
}
plant NOSUM "-DREN_PLANT_NOSUM"
plant NOSUM_NOPRINT "-DREN_PLANT_NOSUM -DREN_PLANT_NOPRINT"
plant NOTRAIL "-DREN_PLANT_NOTRAIL"
plant RECALL_ANY "-DREN_PLANT_RECALL_ANY"
plant NOPREFIX "-DREN_PLANT_NOPREFIX"
plant TWICE_SAME "-DREN_PLANT_TWICE_SAME"
plant DEAF "-DREN_PLANT_DEAF"
plant NORULES "-DREN_PLANT_NORULES"
plant TRUSTING "-DREN_PLANT_TRUSTING"
plant NOEPOCH "-DREN_PLANT_NOEPOCH"
plant SAYLOCAL "-DREN_PLANT_SAYLOCAL"
plant NO_AFFINITY "-DREN_NO_AFFINITY"
ablate NOTHETA "-DREN_PLANT_NOTHETA"
echo "  the frame fuzzer, with a byte from the air used as an index (REN_PLANT_RAWKIND):"
if bash ren_fuzz.sh 2 3000 -DREN_PLANT_RAWKIND > $T/fuzz_plant.txt 2>&1; then echo "  planted fault NOT caught: RAWKIND"; status=1; else echo "  planted fault caught: RAWKIND: $(grep -m1 'runtime error\|ERROR' $T/fuzz_plant.txt | cut -c1-90)"; fi
bash build_swarm.sh > /dev/null 2>&1
exit $status
