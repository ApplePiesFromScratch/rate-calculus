#!/bin/bash
# check_modosu_uno.sh  Everything run for MODOSU on the Uno: desk twin, plants, the real AVR image in simavr, frame by frame.
#   needs: g++, avr-gcc with the Arduino AVR core, upstream simavr with the SH1106 frame decoder (sim.c in the Uno bench)
set -e
DESK_ONLY=0; [ "$1" = desk ] && DESK_ONLY=1   # bash this.sh desk: the desk twin and the plants only (no avr-gcc, no simavr)
D=$(cd "$(dirname "$0")" && pwd); H=$D/..; N=1900; T=${TMPDIR:-/tmp}/modosu_uno_check; mkdir -p $T
BUILD=${BUILD:-/opt/uno/bench/build.sh}; SIM=${SIM:-/opt/uno/bench/sim}
python3 $D/assemble.py
g++ -O2 -w -DSKETCH="\"$H/modosu_uno/modosu_uno.ino\"" $D/desk_uno.cpp -o $T/desk && $T/desk $N $T/desk.bin 2> $T/desk.txt; cat $T/desk.txt   # 1
for P in BOOKS RATE; do g++ -O2 -w -DMODOSU_PLANT_$P -DSKETCH="\"$H/modosu_uno/modosu_uno.ino\"" $D/desk_uno.cpp -o $T/plant && $T/plant $N $T/plant.bin 2> $T/plant_$P.txt; done   # 2
grep -q "whole exact 1 .* books_bad [1-9]" $T/plant_BOOKS.txt && echo "planted fault BOOKS: caught (books open; still exactly home: the push reads values only)" || { echo "planted BOOKS NOT caught"; exit 1; }
grep -q "whole exact 0" $T/plant_RATE.txt && echo "planted fault RATE: caught ($(grep 'HOME.*whole' $T/plant_RATE.txt | head -1 | cut -c1-60))" || { echo "planted RATE NOT caught"; exit 1; }
[ $DESK_ONLY = 1 ] && exit 0
bash $BUILD $H/modosu_uno/modosu_uno.ino modosu_uno   # 3
$SIM /opt/uno/bin/modosu_uno.elf $N $T/sim.bin 2>&1 | tail -1   # 4
cmp -s $T/desk.bin $T/sim.bin && echo "IDENTICAL: $N frames, the AVR image's SH1106 stream == the desk twin" || { echo "DIFFERENT"; exit 1; }
