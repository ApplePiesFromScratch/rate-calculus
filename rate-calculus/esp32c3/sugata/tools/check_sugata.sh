#!/bin/bash
# check_sugata.sh  Everything run for SUGATA, in order. Steps 5-7 need arduino-cli with the esp32 core and Espressif QEMU.
#   bash check_sugata.sh        all steps (the emulated chip takes about two minutes)
#   bash check_sugata.sh desk   steps 1-4
set -e
D=$(cd "$(dirname "$0")" && pwd); H=$D/..; DESK_ONLY=0; [ "$1" = desk ] && DESK_ONLY=1; N=1200; T=${TMPDIR:-/tmp}/sugata_check; mkdir -p $T
ACLI=${ACLI:-/tmp/arduino-cli}; QEMU=${QEMU:-/opt/x/qemu/bin/qemu-system-riscv32}
python3 $D/sizes.py; python3 $D/expected.py | awk '{print "reference count at legs 240 "$1" "$2": "$3" (4,096 headings), "$4" (8,192)"}'                     # 1
gcc -O2 -DSUGATA_OVERFLOW_CHECK -o $T/probe $D/probe.c && python3 $D/check_kernel.py $T/probe                                                     # 2
sed 's/#define WALK_S 64/#define WALK_S 1024/' $D/sugata_core.h > $T/core_fine.h && sed "s|\"sugata_core.h\"|\"$T/core_fine.h\"|" $D/probe.c > $T/probe_fine.c && gcc -O2 -DSUGATA_PLANT -I$D -o $T/probe_fine $T/probe_fine.c && python3 $D/check_map.py $D $T
python3 $D/assemble.py
g++ -O2 -w -DDESK -DSKETCH="\"$H/sugata/sugata.ino\"" $D/st7789_desk.cpp -o $T/desk && $T/desk $N $T 0 > $T/desk.txt 2>$T/wide.txt                      # 3
grep "^GLASS\|^CHECKS" $T/desk.txt; grep -q "agree 8 of 8" $T/desk.txt || { echo "boot checks disagree"; exit 1; }
L=$(grep " phase 1 k 480 " $T/desk.txt | head -1); echo "tour 1 end: $(echo $L | grep -o 'poses.*end_as [-0-9]*')"
echo "$L" | grep -q "sing -1 end_as 4" && echo "  followed pose 2 came back as pose 5, no singularity met" || { echo "tour 1 not as stated"; exit 1; }
L=$(grep " phase 3 k 480 " $T/desk.txt | head -1); echo "tour 2 end: $(echo $L | grep -o 'sing [-0-9]*')"; echo "$L" | grep -q "sing -1" && { echo "tour 2 met no singularity"; exit 1; } || echo "  followed pose 5 met a singularity"
[ -s $T/wide.txt ] && { echo "text wider than the glass:"; sort -u $T/wide.txt; exit 1; } || echo "every line fits the glass"
g++ -O2 -w -DDESK -DSUGATA_PLANT -DSKETCH="\"$H/sugata/sugata.ino\"" $D/st7789_desk.cpp -o $T/plant && $T/plant 2 $T 0 > $T/plant.txt 2>/dev/null   # 4
grep -q "agree 8 of 8" $T/plant.txt && { echo "planted fault NOT caught"; exit 1; } || echo "planted fault (rate slot ignored: dips never looked into): caught: $(grep -o 'agree [0-9] of 8' $T/plant.txt)"
[ $DESK_ONLY = 1 ] && exit 0
B=$T/c3; rm -rf $B && mkdir -p $B/sugata && cp $H/sugata/sugata.ino $B/sugata/
$ACLI compile -b esp32:esp32:esp32c3:CDCOnBoot=cdc --output-dir $B/board $B/sugata 2>&1 | grep -E "Sketch uses|Global|error" | sed 's/ Maximum.*//'   # 5
$ACLI compile -b esp32:esp32:esp32c3:FlashMode=dio --build-property "compiler.cpp.extra_flags=-DMOUTH_FIFO -DNULL_WIRE -DFRAMES=$N" --output-dir $B/emu $B/sugata 2>&1 | grep -E "error" || true
python3 -m esptool --chip esp32c3 merge-bin --fill-flash-size 4MB -o $B/flash.bin 0x0 $B/emu/sugata.ino.merged.bin >/dev/null 2>&1 || cp $B/emu/sugata.ino.merged.bin $B/flash.bin
rm -f $B/uart.txt; timeout 3000 $QEMU -nographic -machine esp32c3 -drive file=$B/flash.bin,if=mtd,format=raw -icount 3 -serial file:$B/uart.txt -monitor none >/dev/null 2>&1 &   # 6
Q=$!; until grep -aq "^DONE" $B/uart.txt 2>/dev/null || ! kill -0 $Q 2>/dev/null; do sleep 3; done; kill $Q 2>/dev/null || true
grep -a "^CHECKS" $B/uart.txt | sed 's/^/chip: /'
awk '$1=="F"{print $2, $4}' $T/desk.txt > $T/d.txt; grep -a "^F " $B/uart.txt | awk '{print $2, $4}' > $T/e.txt
cmp -s $T/d.txt $T/e.txt && echo "IDENTICAL: $(wc -l < $T/e.txt) frames, chip glass == desk glass" || { echo "DIFFERENT"; exit 1; }   # 7
grep -a "^F " $B/uart.txt | awk '{w+=$6; if($6>m)m=$6} END{printf "emulated world cost: %.1f M cycles a frame average, %.1f M worst\n", w/NR/1e6, m/1e6}'
