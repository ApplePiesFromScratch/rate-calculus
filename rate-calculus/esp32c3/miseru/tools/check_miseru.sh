#!/bin/bash
# check_miseru.sh  Everything run for MISERU, in order. Steps 4-6 need arduino-cli with the esp32 core and Espressif QEMU (see esp32c3 bench notes).
#   bash check_miseru.sh [frames]   (default 3100: the ghost's whole round, both plants, and the start of the next round)
#   bash check_miseru.sh desk       steps 1-3 only (references, desk twin, plant): needs g++, python3, node
set -e
D=$(cd "$(dirname "$0")" && pwd); H=$D/..; DESK_ONLY=0; [ "$1" = desk ] && { DESK_ONLY=1; shift; }; N=${1:-3100}; T=${TMPDIR:-/tmp}/miseru_check; mkdir -p $T
ACLI=${ACLI:-/tmp/arduino-cli}; QEMU=${QEMU:-/opt/x/qemu/bin/qemu-system-riscv32}
EXP=$(python3 $D/expected.py); echo "expected: $EXP"                                                    # 1 the references, from Python and the JS bench
g++ -O2 -w -DDESK -DSKETCH="\"$H/miseru/miseru.ino\"" $D/st7789_desk.cpp -o $T/desk && $T/desk $N $T 0 > $T/desk.txt      # 2 the desk twin
GOT=$(grep "^CHECKS" $T/desk.txt | sed 's/^CHECKS arena [0-9]*\/[0-9]* refused 0 //')
[ "$GOT" = "$EXP" ] && echo "desk checks == references" || { echo "desk checks DIFFER: $GOT"; exit 1; }
grep "^GLASS" $T/desk.txt
g++ -O2 -w -DDESK -DMISERU_PLANT -DSKETCH="\"$H/miseru/miseru.ino\"" $D/st7789_desk.cpp -o $T/desk_plant && $T/desk_plant 1 $T 0 > $T/plant.txt   # 3 the plant must be caught
PG=$(grep "^CHECKS" $T/plant.txt | sed 's/^CHECKS arena [0-9]*\/[0-9]* refused 0 //')
[ "$PG" != "$EXP" ] && echo "planted mouth (halves away from zero): caught" || { echo "planted mouth NOT caught"; exit 1; }
[ $DESK_ONLY = 1 ] && exit 0
B=$T/c3; rm -rf $B && mkdir -p $B/miseru && cp $H/miseru/miseru.ino $B/miseru/
$ACLI compile -b esp32:esp32:esp32c3:CDCOnBoot=cdc --output-dir $B/board $B/miseru 2>&1 | grep -E "Sketch uses|Global|error" | sed 's/ Maximum.*//'   # 4 the board build
$ACLI compile -b esp32:esp32:esp32c3:FlashMode=dio --build-property "compiler.cpp.extra_flags=-DMOUTH_FIFO -DNULL_WIRE -DFRAMES=$N" --output-dir $B/emu $B/miseru 2>&1 | grep -E "error" || true
python3 -m esptool --chip esp32c3 merge-bin --fill-flash-size 4MB -o $B/flash.bin 0x0 $B/emu/miseru.ino.merged.bin >/dev/null 2>&1 || cp $B/emu/miseru.ino.merged.bin $B/flash.bin
rm -f $B/uart.txt; timeout 14000 $QEMU -nographic -machine esp32c3 -drive file=$B/flash.bin,if=mtd,format=raw -icount 3 -serial file:$B/uart.txt -monitor none >/dev/null 2>&1 &   # 5 the emulated chip
Q=$!; until grep -aq "^DONE" $B/uart.txt 2>/dev/null || ! kill -0 $Q 2>/dev/null; do sleep 5; done; kill $Q 2>/dev/null || true
CG=$(grep -a "^CHECKS" $B/uart.txt | sed 's/^CHECKS arena [0-9]*\/[0-9]* refused 0 //')
[ "$CG" = "$EXP" ] && echo "chip checks == references" || { echo "chip checks DIFFER: $CG"; exit 1; }
awk '$1=="F" {print $2, $4}' $T/desk.txt > $T/d.txt; grep -a "^F " $B/uart.txt | awk '{print $2, $4}' > $T/e.txt
cmp -s $T/d.txt $T/e.txt && echo "IDENTICAL: $(wc -l < $T/e.txt) frames, chip glass == desk glass" || { echo "DIFFERENT"; exit 1; }   # 6 chip == desk
grep -a "^STACK\|^HEAP" $B/uart.txt
grep -a "^F " $B/uart.txt | awk '{sc=$12; ms=($6+$8)/160000; s[sc]+=ms; n[sc]++; if(ms>m[sc])m[sc]=ms} END {split("FLOW BACK TURN DIGITS CARRY FLUX DESIGN", nm, " "); for (k = 0; k < 7; k++) printf "%-6s emulator count at 160 MHz: avg %.1f ms, worst %.1f ms\n", nm[k+1], s[k]/n[k], m[k]}'
