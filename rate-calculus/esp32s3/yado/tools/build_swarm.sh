#!/bin/bash
# build_swarm.sh [extra -D flags]: the two board profiles as shared objects, and the swarm desk
cd "$(dirname "$0")"; COMMON="-O2 -w -fPIC -shared -fvisibility=hidden -I../yado"
g++ $COMMON -DHEAP_BYTES='(1024*1024)' -DHEAP_OBJS=32768 -DNPLACE=40 -DREN_CONV=48 -DNSTREAM=48 -DREN_TRAIL=128 "$@" desk_node.cpp -o ${OUT:-.}/desk_node_home.so &&
g++ $COMMON -DHEAP_BYTES='(32*1024)' -DHEAP_OBJS=1000 -DNPLACE=5 -DSTACK=96 -DNSTREAM=16 -DNUNIT=4 -DUNIT_CODE=4096 -DUNIT_GLOBALS=64 -DFS_MAXFILE='(4u*1024u)' -DFS_FILES=96 -DFS_EXTS=768 -DFS_MAXSECT=64 -DREN_CONV=3 -DREN_TXBUF=3072 -DREN_RXBUF=1536 -DREN_JOBS_MAX=1 "$@" desk_node.cpp -o ${OUT:-.}/desk_node_board.so &&
g++ -O2 -w swarm.cpp -o swarm -ldl
