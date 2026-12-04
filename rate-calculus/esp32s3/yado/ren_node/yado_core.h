// yado_core.h  YADO's layers, in order. The board (yado.ino) and the desk (tools/yado_desk.cpp) both include this.
#ifndef YADO_CORE_H
#define YADO_CORE_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "y_num.h"
#include "y_heap.h"
#include "koto.h"
#include "y_fs.h"
#include "y_kern.h"
#include "y_tty.h"
#include "y_shell.h"
#include "y_edit.h"
#include "y_rootfs.h"
#include "y_paint.h"
#include "y_ren.h"
static Unit *UNIT_MEM; static uint8_t *HEAP_MEM;
static uint8_t *BIG_MEM;                                  // 4 × FS_MAXFILE bytes, given by the board or the desk: four scratch buffers, one owner each
#define BIG_BYTES (5u * FS_MAXFILE + 64)
static void *REN_MEM; static Place *PLACE_MEM;              // PLACE_MEM: NPLACE places
#define PLACE_BYTES ((uint32_t)sizeof(Place) * NPLACE)                                     // REN_CONV job ways (y_ren.h), given by the board; none given: REN stays off
#define REN_BYTES ((uint32_t)sizeof(Conv) * REN_CONV)                 // the fifth is the editor's buffer
static int yado_boot(void) {                              // mount, install the factory files if this flash is new, start the shell
  FS_TMP_UNDO = BIG_MEM; FS_TMP_COMPACT = BIG_MEM + FS_MAXFILE; FILE_TMP = BIG_MEM + 2 * FS_MAXFILE; STREAM_TMP = BIG_MEM + 3 * FS_MAXFILE; EB = (char *)(BIG_MEM + 4 * FS_MAXFILE);
  PL = PLACE_MEM; int bad = fs_mount(); k_init(HEAP_MEM, UNIT_MEM); paint_init(); RC_ = (Conv *)REN_MEM; if (RC_) memset(RC_, 0, REN_BYTES);
  grid_clear(&TERM); grid_clear(&APP);
  int fresh = !fs_isdir("/etc") || fs_find("/etc/yado") < 0;
  if (fresh) rootfs_install(0);
  shell_boot(fs_find("/etc/start") >= 0 ? "/etc/start" : "echo YADO");
  return bad ? -1 : fresh;
}
static void yado_latch(void) { k_latch(); if (k_latches % 8 == 0) tty_status(); }
static void tty_type_line(const char *s) {               // a whole line, as if typed (the desk and tests use this)
  if (!ed_active) return; for (const char *c = s; *c; c++) tty_key((uint8_t)*c == '\t' ? ' ' : (uint8_t)*c); tty_key(K_ENTER);   // key by key, through the same editor as fingers and the serial port
}
#endif
