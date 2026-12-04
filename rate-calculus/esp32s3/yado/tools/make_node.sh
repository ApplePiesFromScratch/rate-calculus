#!/bin/bash
# make_node.sh  ren_node/: the sketch for the boards without a screen, with copies of the core headers (Arduino compiles only
# what is in a sketch's own folder). check_yado.sh runs this and compares, so the copies cannot drift.
cd "$(dirname "$0")/.."; mkdir -p ren_node
cp tools/ren_node_body.ino ren_node/ren_node.ino
for h in y_num.h y_heap.h koto.h y_fs.h y_kern.h y_vm.h y_tty.h y_shell.h y_edit.h y_rootfs.h y_font.h y_paint.h y_ren.h y_radio.h yado_core.h; do cp yado/$h ren_node/; done
echo "ren_node: $(ls ren_node | wc -l) files"
