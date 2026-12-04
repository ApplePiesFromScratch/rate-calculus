#!/bin/bash
# check_yado.sh  Everything run for YADO, in order. Each check exits 0 only if it passes; each planted fault must make its
# check FAIL. Step 8 needs arduino-cli with the esp32 core.
#   bash check_yado.sh          all steps
#   bash check_yado.sh desk     steps 1-7 (the desk only)
set -e
D=$(cd "$(dirname "$0")" && pwd); cd "$D"; T=${TMPDIR:-/tmp}/yado_check; mkdir -p $T; ACLI=${ACLI:-/tmp/arduino-cli}
CXX="g++ -O2 -w -I../yado"
caught() { if "$@" > $T/plant.txt 2>&1; then echo "  planted fault NOT caught: $*"; exit 1; else echo "  planted fault caught: $(grep -m1 FAIL $T/plant.txt | sed 's/^ *//' | cut -c1-90)"; fi; }
python3 make_rootfs.py > /dev/null; python3 make_font.py > /dev/null; python3 make_wiring.py > /dev/null
echo "1) files: power cuts, a reference map, folders through compaction"                                          # 1
$CXX fs_test.cpp -o $T/fs && $T/fs | tail -1
$CXX -DPLANT_FS_EARLY_COMMIT fs_test.cpp -o $T/fsp && caught $T/fsp
echo "2) heap: books, held values, stale handles"                                                                   # 2
$CXX core_test.cpp -o $T/core && $T/core | tail -1
$CXX -DYADO_ROOT_PLANT core_test.cpp -o $T/corep && caught $T/corep
$CXX yado_desk.cpp -o yado_desk
echo "3) numbers and readings against a separate exact implementation"                                             # 3
python3 koto_arith.py 1500 11 | tail -1
$CXX -DYADO_NUM_PLANT yado_desk.cpp -o $T/desk_num && caught env DESK=$T/desk_num python3 koto_arith.py 600 11
echo "4) KOTO cases against the manual"                                                                             # 4
python3 koto_conf.py | tail -1
$CXX -DYADO_LIST_PLANT yado_desk.cpp -o $T/desk_list && caught env DESK=$T/desk_list python3 koto_conf.py
echo "5) the flux with two hogs beside the shell"                                                                   # 5
python3 sched_test.py | tail -3
$CXX -DYADO_FLUX_PLANT yado_desk.cpp -o $T/desk_flux && caught env DESK=$T/desk_flux python3 sched_test.py
echo "6) the board's own code on a pretend panel: IDs, setup, full draws, changed cells, the serial port"            # 6
$CXX -I mock bus_test.cpp -o $T/bus && $T/bus | grep -E "pass|FAIL|ALL" | tail -1
for p in BUS_PLANT YADO_DIRTY_PLANT YADO_TTY_PLANT; do $CXX -D$p -I mock bus_test.cpp -o $T/busp && caught $T/busp; done
echo "7) the serial terminal's view of typed lines; a session with books shut at the end"
python3 serial_test.py
$CXX -DYADO_ECHO_PLANT yado_desk.cpp -o $T/desk_echo && caught env DESK=$T/desk_echo python3 serial_test.py                                                              # 7
printf 'cd examples\n./rates.k\n./root2.k\nseq 1 50 | grep 7 | wc -l\necho hi > /tmp/a\nundo /tmp/a\nbooks\n' | ./yado_desk --plain 2>&1 | grep -E "^\[desk" | sed 's/^/  /'
echo "8) REN on one shared air: named boards, shared lists, loss, noise, a board off (called again; writes once), healing, a wire, speed, two chips, a late board"   # 8
bash build_swarm.sh || exit 1
python3 ren_check.py > $T/ren.txt 2>&1; r=$?; grep -E "pass|FAIL|boards:|ALL|SOME" $T/ren.txt; [ $r = 0 ] || { echo "  REN checks FAILED"; exit 1; }
bash ren_plants.sh || { echo "  a REN planted fault was not caught"; exit 1; }
bash ren_fuzz.sh 6 30000 || { echo "  the frame fuzzer broke it"; exit 1; }   # frames that pass the sum but say anything, under ASan and UBSan
[ "$1" = desk ] && exit 0
echo "9) compile: the S3 home, and the node sketch for an ESP32, a C3 and another S3"                               # 9
B=$T/s3; rm -rf $B && mkdir -p $B/yado && cp ../yado/*.h ../yado/yado.ino $B/yado/
$ACLI compile --fqbn esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=cdc --output-dir $B/out $B/yado 2>&1 | grep -E "Sketch uses|Global|error" | sed 's/ Maximum.*//; s/^/  /'
[ -s $B/out/yado.ino.bin ] || { echo "  board compile FAILED"; exit 1; }
echo "  board image: $B/out/yado.ino.bin"
bash make_node.sh > /dev/null; for F in esp32:esp32:esp32:PartitionScheme=min_spiffs esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=min_spiffs esp32:esp32:esp32s3:CDCOnBoot=cdc; do
  N=$T/node_$(echo $F | cut -d: -f3 | cut -d, -f1 | tr '=' '_'); rm -rf $N; mkdir -p $N; cp -r ../ren_node $N/
  $ACLI compile --fqbn $F --output-dir $N/out $N/ren_node 2>&1 | grep -E "Sketch uses|Global|error" | sed 's/ Maximum.*//; s/^/  '"$(echo $F | cut -d: -f3 | cut -d, -f1)"': /'
  ls $N/out/ren_node.ino.bin > /dev/null 2>&1 || { echo "  node compile FAILED: $F"; exit 1; }; done
echo "10) the same lines on a C3 (RISC-V, QEMU) and on the desk (x86): the same bytes"                              # 10
bash exact_check.sh | tail -3
bash exact_check.sh plant > $T/exact_plant.txt 2>&1 && { echo "  planted fault NOT caught: EXACT_PLANT_CHAR"; exit 1; } || echo "  planted fault caught: EXACT_PLANT_CHAR (a char's sign: x86 and RISC-V differ)"
