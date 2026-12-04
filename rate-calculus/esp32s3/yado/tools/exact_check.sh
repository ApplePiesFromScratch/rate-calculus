#!/bin/bash
# exact_check.sh  the same KOTO lines on the desk (x86) and on a C3 (RISC-V, in Espressif's QEMU), with the same memory profile:
# every byte sent to the serial port must be the same, so the two prints must be equal. Exact arithmetic is what makes this so.
cd "$(dirname "$0")"; ACLI=${ACLI:-/tmp/arduino-cli}; QEMU=${QEMU:-/opt/x/qemu/bin/qemu-system-riscv32}; B=${TMPDIR:-/tmp}/exact; mkdir -p $B
EXTRA=""; [ "$1" = plant ] && EXTRA="-DEXACT_PLANT_CHAR"
PROF="$EXTRA -DHEAP_BYTES=(32*1024) -DHEAP_OBJS=1000 -DNUNIT=4 -DUNIT_CODE=4096 -DUNIT_GLOBALS=64 -DNPLACE=5 -DSTACK=96 -DNSTREAM=16 -DFS_MAXFILE=(4u*1024u) -DFS_FILES=96 -DFS_EXTS=768 -DFS_MAXSECT=26 -DHIST=4"
g++ -O2 -w -I../yado $PROF yado_desk.cpp -o $B/desk && $B/desk < exact_lines.txt > $B/desk_out.txt 2> $B/desk_err.txt
D=$(grep -o "print [0-9a-f]* bytes [0-9]*" $B/desk_err.txt); echo "  desk (x86): $D"
bash make_exact.sh; $ACLI compile -b esp32:esp32:esp32c3:FlashMode=dio --build-property "compiler.cpp.extra_flags=$EXTRA" --output-dir $B/emu exact_c3 2>&1 | grep -E "error" && exit 1
python3 -m esptool --chip esp32c3 merge-bin --fill-flash-size 4MB -o $B/flash.bin 0x0 $B/emu/exact_c3.ino.merged.bin >/dev/null 2>&1 || cp $B/emu/exact_c3.ino.merged.bin $B/flash.bin
rm -f $B/uart.txt; timeout 1700 $QEMU -nographic -machine esp32c3 -drive file=$B/flash.bin,if=mtd,format=raw -icount 3 -serial file:$B/uart.txt -monitor none >/dev/null 2>&1 & Q=$!
until grep -aq "^DONE" $B/uart.txt 2>/dev/null || ! kill -0 $Q 2>/dev/null; do sleep 5; done; kill $Q 2>/dev/null
C=$(grep -ao "PRINT [0-9a-f]* BYTES [0-9]*" $B/uart.txt | tail -1 | tr 'A-Z' 'a-z'); echo "  C3 (RISC-V, QEMU): $C"
[ -n "$C" ] && [ "$C" = "$D" ] && echo "  pass  the C3 sent the same bytes as the desk, print for print" || { echo "  FAIL  the prints differ"; exit 1; }
