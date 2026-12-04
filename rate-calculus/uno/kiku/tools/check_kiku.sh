#!/bin/bash
# check_kiku.sh  Everything run for KIKU: the desk twin's books, the planted fault, the real AVR image in simavr, frame by frame.
#   needs: g++, avr-gcc with the Arduino AVR core, upstream simavr with the SH1106 frame decoder (sim.c in the Uno bench)
set -e
DESK_ONLY=0; [ "$1" = desk ] && DESK_ONLY=1   # bash this.sh desk: the desk twin and the plants only (no avr-gcc, no simavr)
D=$(cd "$(dirname "$0")" && pwd); H=$D/..; N=3000; T=${TMPDIR:-/tmp}/kiku_check; mkdir -p $T
BUILD=${BUILD:-/opt/uno/bench/build.sh}; SIM=${SIM:-/opt/uno/bench/sim}
python3 $D/assemble.py
g++ -O2 -w -DSKETCH="\"$H/kiku/kiku.ino\"" $D/desk_uno.cpp -o $T/desk && $T/desk $N $T/desk.bin 2> $T/desk.txt   # 1
L=$(tail -1 $T/desk.txt); echo "desk twin, $N frames: $(echo $L | grep -o 'latch.*')"
echo "$L" | grep -q "broken 0 " && echo "  the true place was in the set at every latch inside the bounds" || { echo "guarantee broken"; exit 1; }
E=$(echo "$L" | grep -o 'empties [0-9]*' | cut -d' ' -f2); [ "$E" -gt 0 ] && echo "  every move by hand ended in an empty set ($E): no place fits, so it starts again" || { echo "no empties seen"; exit 1; }
echo "  docked $(awk '$4==2' $T/desk.txt | wc -l) frames; places while docked: $(awk '$4==2{print $8}' $T/desk.txt | sort -n | head -1)..$(awk '$4==2{print $8}' $T/desk.txt | sort -n | tail -1)"
g++ -O2 -w -DKIKU_PLANT -DSKETCH="\"$H/kiku/kiku.ino\"" $D/desk_uno.cpp -o $T/plant && $T/plant $N $T/plant.bin 2> $T/plant.txt   # 2
B=$(tail -1 $T/plant.txt | grep -o 'broken [0-9]*' | cut -d' ' -f2); [ "$B" -gt 0 ] && echo "planted fault (bound claimed 2 quarter-dots tighter than the noise): caught, true place outside the set on $B latches" || { echo "planted fault NOT caught"; exit 1; }
[ $DESK_ONLY = 1 ] && exit 0
bash $BUILD $H/kiku/kiku.ino kiku   # 3
$SIM /opt/uno/bin/kiku.elf $N $T/sim.bin 2>&1 | tail -1   # 4
cmp -s $T/desk.bin $T/sim.bin && echo "IDENTICAL: $N frames, the AVR image's SH1106 stream == the desk twin" || { echo "DIFFERENT"; exit 1; }
