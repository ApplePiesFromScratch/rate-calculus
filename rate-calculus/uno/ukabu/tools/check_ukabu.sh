#!/bin/bash
# check_ukabu.sh  Everything run for UKABU: tables made, the desk twin, the planted fault, the real AVR image in simavr, frame by frame.
#   needs: python3 with global-land-mask, g++, avr-gcc with the Arduino AVR core, upstream simavr with the SH1106 frame decoder
set -e
D=$(cd "$(dirname "$0")" && pwd); H=$D/..; N=1300; T=${TMPDIR:-/tmp}/ukabu_check; mkdir -p $T
BUILD=${BUILD:-/opt/uno/bench/build.sh}; SIM=${SIM:-/opt/uno/bench/sim}
python3 $D/make_tables.py $D/tables.h && python3 $D/make_tables.py $T/tables_plant.h plant > /dev/null                  # 1
python3 $D/assemble.py && python3 $D/assemble.py $T/tables_plant.h $T/plant.ino
g++ -O2 -w -DSKETCH="\"$H/ukabu/ukabu.ino\"" $D/desk_uno.cpp -o $T/desk && $T/desk $N $T/desk.bin 2> $T/desk.txt; head -1 $T/desk.txt   # 2
grep -q "tables OK" $T/desk.txt || { echo "tables wrong"; exit 1; }
g++ -O2 -w -DSKETCH="\"$T/plant.ino\"" $D/desk_uno.cpp -o $T/plant && $T/plant 2 $T/plant.bin 2> $T/plant.txt                    # 3
grep -q "tables WRONG" $T/plant.txt && echo "planted fault (one bit of the land flipped): caught at boot, TABLE! on the glass" || { echo "planted fault NOT caught"; exit 1; }
[ "$1" = desk ] && exit 0
bash $BUILD $H/ukabu/ukabu.ino ukabu                                                                                           # 4
$SIM /opt/uno/bin/ukabu.elf $N $T/sim.bin 2>&1 | tail -1
cmp -s $T/desk.bin $T/sim.bin && echo "IDENTICAL: $N frames, the AVR image's SH1106 stream == the desk twin" || { echo "DIFFERENT"; exit 1; }
