#!/bin/bash
# check_modosu.sh  Everything run for MODOSU on the ESP32-C3, in order. Steps 4-6 need arduino-cli with the esp32 core and Espressif QEMU.
#   bash check_modosu.sh        all steps (the emulated chip takes about two minutes)
#   bash check_modosu.sh desk   steps 1-3
set -e
D=$(cd "$(dirname "$0")" && pwd); H=$D/..; DESK_ONLY=0; [ "$1" = desk ] && DESK_ONLY=1; N=1420; T=${TMPDIR:-/tmp}/modosu_check; mkdir -p $T
ACLI=${ACLI:-/tmp/arduino-cli}; QEMU=${QEMU:-/opt/x/qemu/bin/qemu-system-riscv32}
gcc -O2 -o $T/proto $D/proto.c -lm && for n in 1000 3000 8000; do echo "rule, out $n and back: $($T/proto $n 768 16 | grep -E '^exact' | cut -c1-40) | float: $($T/proto $n 768 16 | grep 'within one' | sed 's/float balls within one Uno dot of their rack spot: //')"; done   # 1
g++ -O2 -w -DDESK -DSKETCH="\"$H/modosu/modosu.ino\"" $D/st7789_desk.cpp -o $T/desk && $T/desk $N $T 0 > $T/desk.txt 2>$T/wide.txt      # 2
grep "^GLASS\|^CHECKS" $T/desk.txt
awk '{for(i=1;i<=NF;i++){if($i=="books_bad")b=$(i+1); if($i=="home"&&$(i+1)!="-1"){h[$(i+1)" "$(i+3)]++}}} END{print "desk twin: books open on", b, "latches; homecomings (exact float_home: frames):"; for(k in h) print "  ", k, ":", h[k]}' $T/desk.txt
[ -s $T/wide.txt ] && { echo "text wider than the glass:"; sort -u $T/wide.txt; exit 1; } || echo "every line fits the glass"
for P in BOOKS RATE; do g++ -O2 -w -DDESK -DMODOSU_PLANT_$P -DSKETCH="\"$H/modosu/modosu.ino\"" $D/st7789_desk.cpp -o $T/plant && $T/plant $N $T 0 > $T/plant_$P.txt 2>/dev/null; done   # 3
B=$(awk '{for(i=1;i<=NF;i++) if($i=="books_bad") b=$(i+1)} END{print b}' $T/plant_BOOKS.txt); [ "$B" -gt 0 ] && echo "planted fault BOOKS (a push given 1 more than taken): caught, books open on $B latches; $(grep -c ' home 1 ' $T/plant_BOOKS.txt) frames still exactly home (the push reads values only)" || { echo "planted BOOKS NOT caught"; exit 1; }
grep -q "out-and-back 3000: MISSED" $T/plant_RATE.txt && [ $(grep -c ' home 1 ' $T/plant_RATE.txt) = 0 ] && echo "planted fault RATE (a drag that reads the rate): caught: boot check MISSED, 0 frames home" || { echo "planted RATE NOT caught"; exit 1; }
[ $DESK_ONLY = 1 ] && exit 0
B=$T/c3; rm -rf $B && mkdir -p $B/modosu && cp $H/modosu/modosu.ino $B/modosu/
$ACLI compile -b esp32:esp32:esp32c3:CDCOnBoot=cdc --output-dir $B/board $B/modosu 2>&1 | grep -E "Sketch uses|Global|error" | sed 's/ Maximum.*//'   # 4
$ACLI compile -b esp32:esp32:esp32c3:FlashMode=dio --build-property "compiler.cpp.extra_flags=-DMOUTH_FIFO -DNULL_WIRE -DFRAMES=$N" --output-dir $B/emu $B/modosu 2>&1 | grep -E "error" || true
python3 -m esptool --chip esp32c3 merge-bin --fill-flash-size 4MB -o $B/flash.bin 0x0 $B/emu/modosu.ino.merged.bin >/dev/null 2>&1 || cp $B/emu/modosu.ino.merged.bin $B/flash.bin
rm -f $B/uart.txt; timeout 3000 $QEMU -nographic -machine esp32c3 -drive file=$B/flash.bin,if=mtd,format=raw -icount 3 -serial file:$B/uart.txt -monitor none >/dev/null 2>&1 &   # 5
Q=$!; until grep -aq "^DONE" $B/uart.txt 2>/dev/null || ! kill -0 $Q 2>/dev/null; do sleep 3; done; kill $Q 2>/dev/null || true
grep -a "^CHECKS" $B/uart.txt | sed 's/^/chip: /'
awk '$1=="F"{print $2, $4}' $T/desk.txt > $T/d.txt; grep -a "^F " $B/uart.txt | awk '{print $2, $4}' > $T/e.txt
cmp -s $T/d.txt $T/e.txt && echo "IDENTICAL: $(wc -l < $T/e.txt) frames, chip glass == desk glass" || { echo "DIFFERENT"; exit 1; }   # 6
