#!/bin/bash
# check_kagiri.sh  Everything run for KAGIRI, in order. Steps 4-6 need arduino-cli with the esp32 core and Espressif QEMU.
#   bash check_kagiri.sh          all six steps (the emulated chip takes several minutes)
#   bash check_kagiri.sh desk     steps 1-3: the digits from Python, the desk twin, the plant
set -e
D=$(cd "$(dirname "$0")" && pwd); H=$D/..; DESK_ONLY=0; [ "$1" = desk ] && DESK_ONLY=1; N=3450; T=${TMPDIR:-/tmp}/kagiri_check; mkdir -p $T
ACLI=${ACLI:-/tmp/arduino-cli}; QEMU=${QEMU:-/opt/x/qemu/bin/qemu-system-riscv32}
EXP=$(python3 $D/expected.py | sed 's/ | race$//'); echo "expected: ${EXP:0:120}..."                                  # 1 the digits, from Python's whole numbers
g++ -O2 -w -DDESK -DSKETCH="\"$H/kagiri/kagiri.ino\"" $D/st7789_desk.cpp -o $T/desk && $T/desk $N $T 0 > $T/desk.txt 2>$T/wide.txt   # 2 the desk twin
GOT=$(grep "^BOOKS" $T/desk.txt | sed 's/ | race .*//')
[ "$GOT" = "$EXP" ] && echo "desk digits == Python: 400,005 of root 2 and 50,000 of e (hash, samples, tails, guard)" || { echo "desk digits DIFFER"; exit 1; }
grep "^GLASS" $T/desk.txt; [ -s $T/wide.txt ] && { echo "text wider than the glass:"; sort -u $T/wide.txt | head; exit 1; } || echo "every line fits the glass"
g++ -O2 -w -DDESK -DKAGIRI_PLANT -DSKETCH="\"$H/kagiri/kagiri.ino\"" $D/st7789_desk.cpp -o $T/plant && $T/plant 1800 $T 0 > $T/plant.txt 2>/dev/null   # 3 the plant must be caught
PL=$(grep "^F 1700 " $T/plant.txt | awk '{print $NF, $(NF-1), $(NF-2)}')
grep "^F 1700 " $T/plant.txt | grep -q "lamps 1 0 0" && echo "planted fault (the division's correction skipped): caught, the check lamps are coral" || { echo "planted fault NOT caught: $PL"; exit 1; }
[ $DESK_ONLY = 1 ] && exit 0
B=$T/c3; rm -rf $B && mkdir -p $B/kagiri && cp $H/kagiri/kagiri.ino $B/kagiri/
$ACLI compile -b esp32:esp32:esp32c3:CDCOnBoot=cdc --output-dir $B/board $B/kagiri 2>&1 | grep -E "Sketch uses|Global|error" | sed 's/ Maximum.*//'   # 4 the board build
$ACLI compile -b esp32:esp32:esp32c3:FlashMode=dio --build-property "compiler.cpp.extra_flags=-DMOUTH_FIFO -DNULL_WIRE -DFRAMES=$N" --output-dir $B/emu $B/kagiri 2>&1 | grep -E "error" || true
python3 -m esptool --chip esp32c3 merge-bin --fill-flash-size 4MB -o $B/flash.bin 0x0 $B/emu/kagiri.ino.merged.bin >/dev/null 2>&1 || cp $B/emu/kagiri.ino.merged.bin $B/flash.bin
rm -f $B/uart.txt; timeout 14000 $QEMU -nographic -machine esp32c3 -drive file=$B/flash.bin,if=mtd,format=raw -icount 3 -serial file:$B/uart.txt -monitor none >/dev/null 2>&1 &   # 5 the emulated chip
Q=$!; until grep -aq "^DONE" $B/uart.txt 2>/dev/null || ! kill -0 $Q 2>/dev/null; do sleep 5; done; kill $Q 2>/dev/null || true
CG=$(grep -a "^BOOKS" $B/uart.txt | sed 's/ | race .*//'); [ "$CG" = "$EXP" ] && echo "chip digits == Python" || { echo "chip digits DIFFER"; exit 1; }
awk '$1=="F" {print $2, $4}' $T/desk.txt > $T/d.txt; grep -a "^F " $B/uart.txt | awk '{print $2, $4}' > $T/e.txt
cmp -s $T/d.txt $T/e.txt && echo "IDENTICAL: $(wc -l < $T/e.txt) frames, chip glass == desk glass" || { echo "DIFFERENT"; exit 1; }   # 6 chip == desk
grep -a "^STACK\|^HEAP" $B/uart.txt
grep -a "^F " $B/uart.txt | awk '{ph=$12; ms=($6+$8)/160000; w=$6/160000; s[ph]+=ms; ws[ph]+=w; n[ph]++; if(ms>m[ph])m[ph]=ms} END {split("INTRO STEPS STREAM E DONE", nm, " "); for (k=1;k<4;k++) printf "%-6s emulator count at 160 MHz: %d frames, math %.1f ms a frame, worst frame %.1f ms, part %.1f s\n", nm[k+1], n[k], ws[k]/n[k], m[k], s[k]/1000}'
