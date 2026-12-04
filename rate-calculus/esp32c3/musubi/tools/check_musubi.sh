#!/bin/bash
# check_musubi.sh  Everything run for MUSUBI, in order. Steps 4-6 need arduino-cli with the esp32 core and Espressif QEMU.
#   bash check_musubi.sh        all six steps (the emulated chip takes about ten minutes)
#   bash check_musubi.sh desk   steps 1-3: the Gauss-code determinants, the desk twin's trace, the plant
set -e
D=$(cd "$(dirname "$0")" && pwd); H=$D/..; DESK_ONLY=0; [ "$1" = desk ] && DESK_ONLY=1; N=4520; T=${TMPDIR:-/tmp}/musubi_check; mkdir -p $T
ACLI=${ACLI:-/tmp/arduino-cli}; QEMU=${QEMU:-/opt/x/qemu/bin/qemu-system-riscv32}
python3 $D/expected.py | sed 's/^/determinants from the Gauss codes: /'                                         # 1
python3 $D/check_poly.py $D/knots.h | sed 's/^/polygon: /'
g++ -O2 -w -DDESK -DSKETCH="\"$H/musubi/musubi.ino\"" $D/st7789_desk.cpp -o $T/desk && $T/desk $N $T 0 > $T/desk.txt 2>$T/wide.txt   # 2
python3 $D/check_trace.py $T/desk.txt; grep "^GLASS" $T/desk.txt
[ -s $T/wide.txt ] && { echo "text wider than the glass:"; sort -u $T/wide.txt; exit 1; } || echo "every line fits the glass"
g++ -O2 -w -DDESK -DMUSUBI_PLANT -DSKETCH="\"$H/musubi/musubi.ino\"" $D/st7789_desk.cpp -o $T/plant && $T/plant 700 $T 0 > $T/plant.txt 2>/dev/null   # 3
python3 $D/check_trace.py $T/plant.txt > $T/plant_check.txt 2>&1 && { echo "planted fault NOT caught"; exit 1; } || echo "planted fault (no-pass rule off in the trefoil scene): caught: $(grep FAIL $T/plant_check.txt | head -1)"
[ $DESK_ONLY = 1 ] && exit 0
B=$T/c3; rm -rf $B && mkdir -p $B/musubi && cp $H/musubi/musubi.ino $B/musubi/
$ACLI compile -b esp32:esp32:esp32c3:CDCOnBoot=cdc --output-dir $B/board $B/musubi 2>&1 | grep -E "Sketch uses|Global|error" | sed 's/ Maximum.*//'   # 4
$ACLI compile -b esp32:esp32:esp32c3:FlashMode=dio --build-property "compiler.cpp.extra_flags=-DMOUTH_FIFO -DNULL_WIRE -DFRAMES=$N" --output-dir $B/emu $B/musubi 2>&1 | grep -E "error" || true
python3 -m esptool --chip esp32c3 merge-bin --fill-flash-size 4MB -o $B/flash.bin 0x0 $B/emu/musubi.ino.merged.bin >/dev/null 2>&1 || cp $B/emu/musubi.ino.merged.bin $B/flash.bin
rm -f $B/uart.txt; timeout 14000 $QEMU -nographic -machine esp32c3 -drive file=$B/flash.bin,if=mtd,format=raw -icount 3 -serial file:$B/uart.txt -monitor none >/dev/null 2>&1 &   # 5
Q=$!; until grep -aq "^F $((N - 1)) " $B/uart.txt 2>/dev/null || ! kill -0 $Q 2>/dev/null; do sleep 5; done; sleep 5; kill $Q 2>/dev/null || true
python3 $D/check_trace.py $B/uart.txt | sed 's/^/chip: /'
awk '$1=="F" && $2 < '$N' {print $2, $4}' $T/desk.txt > $T/d.txt; grep -a "^F " $B/uart.txt | awk '$2 < '$N' {print $2, $4}' | head -$((N - 1)) > $T/e.txt
cmp -s $T/d.txt $T/e.txt && echo "IDENTICAL: $(wc -l < $T/e.txt) frames, chip glass == desk glass" || { echo "DIFFERENT"; exit 1; }   # 6
