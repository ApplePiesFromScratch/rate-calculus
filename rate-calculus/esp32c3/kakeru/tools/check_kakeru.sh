#!/bin/bash
# check_kakeru.sh  Everything run for KAKERU, in order. Steps 4-6 need arduino-cli with the esp32 core and Espressif QEMU.
#   bash check_kakeru.sh        all six steps (the emulated chip takes a while)
#   bash check_kakeru.sh desk   steps 1-3: the core over many values, the desk twin's trace, the three plants
set -e
D=$(cd "$(dirname "$0")" && pwd); H=$D/..; DESK_ONLY=0; [ "$1" = desk ] && DESK_ONLY=1; N=2830; T=${TMPDIR:-/tmp}/kakeru_check; mkdir -p $T
ACLI=${ACLI:-/tmp/arduino-cli}; QEMU=${QEMU:-/opt/x/qemu/bin/qemu-system-riscv32}
python3 $D/assemble.py
gcc -O2 $D/core_test.c -o $T/core && $T/core | tail -1 | sed 's/^/core: /'                                                   # 1
for p in PLANT_CORNER PLANT_SIGN PLANT_QUAT; do gcc -O2 -D$p $D/core_test.c -o $T/corep && ! $T/corep > /dev/null && echo "core: planted fault $p caught"; done
g++ -O2 -w -DDESK -DSKETCH="\"$H/kakeru/kakeru.ino\"" $D/st7789_desk.cpp -o $T/desk && $T/desk $N $T 0 > $T/desk.txt 2>$T/wide.txt   # 2
python3 $D/check_trace.py $T/desk.txt | sed 's/^/desk: /'; grep "^GLASS" $T/desk.txt
[ -s $T/wide.txt ] && { echo "text wider than the glass:"; sort -u $T/wide.txt | head; exit 1; } || echo "every line fits the glass"
for p in PLANT_CORNER PLANT_SIGN PLANT_QUAT; do                                                                               # 3
  g++ -O2 -w -DDESK -D$p -DSKETCH="\"$H/kakeru/kakeru.ino\"" $D/st7789_desk.cpp -o $T/plant && $T/plant $N $T 0 > $T/plant.txt 2>/dev/null
  python3 $D/check_trace.py $T/plant.txt > $T/plant_check.txt 2>&1 && { echo "planted fault $p NOT caught"; exit 1; } || echo "desk: planted fault $p caught: $(grep FAIL $T/plant_check.txt | cut -c1-80)"; done
[ $DESK_ONLY = 1 ] && exit 0
B=$T/c3; rm -rf $B && mkdir -p $B/kakeru && cp $H/kakeru/kakeru.ino $B/kakeru/
$ACLI compile -b esp32:esp32:esp32c3:CDCOnBoot=cdc --output-dir $B/board $B/kakeru 2>&1 | grep -E "Sketch uses|Global|error" | sed 's/ Maximum.*//'   # 4
[ -s $B/board/kakeru.ino.bin ] || { echo "board compile FAILED"; exit 1; }
$ACLI compile -b esp32:esp32:esp32c3:FlashMode=dio --build-property "compiler.cpp.extra_flags=-DMOUTH_FIFO -DNULL_WIRE -DFRAMES=$N" --output-dir $B/emu $B/kakeru 2>&1 | grep -E "error" || true
[ -s $B/emu/kakeru.ino.merged.bin ] || { echo "emulator compile FAILED"; exit 1; }
python3 -m esptool --chip esp32c3 merge-bin --fill-flash-size 4MB -o $B/flash.bin 0x0 $B/emu/kakeru.ino.merged.bin >/dev/null 2>&1 || cp $B/emu/kakeru.ino.merged.bin $B/flash.bin
rm -f $B/uart.txt; timeout 14000 $QEMU -nographic -machine esp32c3 -drive file=$B/flash.bin,if=mtd,format=raw -icount 3 -serial file:$B/uart.txt -monitor none >/dev/null 2>&1 &   # 5
Q=$!; until grep -aq "^DONE" $B/uart.txt 2>/dev/null || ! kill -0 $Q 2>/dev/null; do sleep 5; done; sleep 2; kill $Q 2>/dev/null || true
python3 $D/check_trace.py $B/uart.txt | sed 's/^/chip: /'
awk '$1=="F" {print $2, $4}' $T/desk.txt > $T/d.txt; grep -a "^F " $B/uart.txt | awk '{print $2, $4}' > $T/e.txt
cmp -s $T/d.txt $T/e.txt && echo "IDENTICAL: $(wc -l < $T/e.txt) frames, chip glass == desk glass" || { echo "DIFFERENT"; exit 1; }   # 6
