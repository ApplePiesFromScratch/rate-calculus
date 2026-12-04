#!/bin/bash
# ren_fuzz.sh [seeds] [frames]: the frame fuzzer on the home and on a board, under ASan and UBSan
cd "$(dirname "$0")"; S=${1:-8}; N=${2:-20000}; F="-g -O1 -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -I../yado"
g++ $F -DHEAP_BYTES='(1024*1024)' -DHEAP_OBJS=32768 -DNPLACE=40 -DREN_CONV=48 -DNSTREAM=48 -DREN_TRAIL=128 "${@:3}" ren_fuzz.cpp -o ren_fuzz_home || exit 1
g++ $F -DHEAP_BYTES='(32*1024)' -DHEAP_OBJS=1000 -DNPLACE=5 -DSTACK=96 -DNSTREAM=16 -DNUNIT=4 -DUNIT_CODE=4096 -DUNIT_GLOBALS=64 -DFS_MAXFILE='(4u*1024u)' -DFS_FILES=96 -DFS_EXTS=768 -DFS_MAXSECT=64 -DREN_CONV=3 -DREN_TXBUF=3072 -DREN_RXBUF=1536 -DREN_JOBS_MAX=1 "${@:3}" ren_fuzz.cpp -o ren_fuzz_board || exit 1
bad=0; for s in $(seq 1 $S); do for w in home board; do
  ASAN_OPTIONS=detect_leaks=0 ./ren_fuzz_$w $w $s $N > /tmp/fz_${w}_$s.txt 2>&1 || { bad=1; echo "BROKE: $w seed $s (random frames)"; grep -m3 -E "ERROR|runtime error|SUMMARY|still answering" /tmp/fz_${w}_$s.txt; }
  ASAN_OPTIONS=detect_leaks=0 ./ren_fuzz_$w $w $s $((N / 200)) story > /tmp/fzs_${w}_$s.txt 2>&1 || { bad=1; echo "BROKE: $w seed $s (stories)"; grep -m3 -E "ERROR|runtime error|SUMMARY|still answering" /tmp/fzs_${w}_$s.txt; }
done; done
[ $bad = 0 ] && echo "fuzz: held ($S seeds x home and board: $N random frames and $((N / 200)) mutated conversations each)"
# what it read: with  COVER=1  the same runs are counted by gcov, and every REN function never entered is named (by role, a
# board never enters the home's functions, nor the home a board's); 'held' says nothing about code that was never read
exit $bad
