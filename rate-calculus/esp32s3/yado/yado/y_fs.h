// y_fs.h  YADO's files: a log on flash. Nothing is overwritten in place; every change is appended.
// A change is a transfer, old version -> new version, and it counts only once its commit record is on the flash: a record is
// its head, its name and data, then a commit word (the bitwise NOT of its sum) written last. Cut the power anywhere and a
// mount finds each file as it was before the change or as it is after it, never between.
// The oldest sector is cleared by copying what is still live forward, marking the old sector dead, then erasing it, so a
// power cut during the erase can't bring old records back. The last version of an overwritten file is kept until then: undo.
// Books: for every sector, written bytes = live + dead; every file's size = the sum of its pieces.
#ifndef Y_FS_H
#define Y_FS_H
#include <string.h>
#include <stdint.h>
#include "y_num.h"                                       // the refusal names

#define FS_SECTOR 4096u
#define FS_SHEAD 16u
#define FS_RHEAD 20u
#ifndef FS_FILES
#define FS_FILES 256
#endif
#ifndef FS_EXTS
#define FS_EXTS 3072
#endif
#define FS_PATH 64
#ifndef FS_MAXFILE
#define FS_MAXFILE (64u * 1024u)
#endif
#ifndef FS_MAXSECT
#define FS_MAXSECT 4096
#endif
#define FS_RESERVE 20                                     // sectors kept free so a compaction can always finish
#define FS_SMAGIC 0x31534459u                             // "YDS1"
enum { RK_DATA = 1, RK_PUT, RK_APPEND, RK_DEL, RK_MKDIR, RK_MOVE };

// ---- the flash, provided by the board or the desk: read anything, program 1 -> 0 only, erase a sector to all 1s
static uint32_t FL_SIZE;
// Two scratch buffers of FS_MAXFILE bytes, given at boot. They are separate on purpose: fs_undo hands its buffer to fs_put,
// and fs_put may compact, so one shared buffer would be overwritten while it was still the source.
static uint8_t *FS_TMP_UNDO, *FS_TMP_COMPACT;
static void fl_read(uint32_t off, void *buf, uint32_t n);
static void fl_write(uint32_t off, const void *buf, uint32_t n);
static void fl_erase(uint32_t sector);

typedef struct { uint32_t off; uint16_t len; int16_t next; } Ext;   // a piece of a file: its bytes at off on the flash
typedef struct { char path[FS_PATH]; uint8_t used, isdir, has_prev; uint32_t size, ver, prev_size, meta_off; int16_t ext, prev; } Fent;   // meta_off: where the record that made it sits
static Fent FS_F[FS_FILES]; static Ext FS_E[FS_EXTS]; static int16_t fs_efree;
static uint32_t fs_nsect, fs_txn, fs_sseq, fs_active = 0xFFFFFFFFu, fs_wpos;   // the sector being written, and where in it
static uint32_t fs_sseq_of[FS_MAXSECT];                   // each sector's sequence (0 = free)
static uint8_t fs_state[FS_MAXSECT];                      // 0 free (erased), 1 in use, 2 dirty (needs an erase)
static uint16_t fs_used[FS_MAXSECT];                      // bytes written in each sector (head included), at most FS_SECTOR
static int16_t fs_pend; static uint32_t fs_pend_txn, fs_pend_len;  // the open transaction's pieces, during a mount or a write
static uint32_t fs_compactions, fs_books_bad, fs_bad_records, fs_records; static int fs_in_compact;

static uint32_t fs_fnv(uint32_t h, const void *p, uint32_t n) { const uint8_t *b = (const uint8_t *)p; while (n--) { h ^= *b++; h *= 16777619u; } return h; }
static void fs_wr32(uint32_t off, uint32_t v) { fl_write(off, &v, 4); }
static uint32_t fs_rd32(uint32_t off) { uint32_t v; fl_read(off, &v, 4); return v; }
static uint32_t fs_al4(uint32_t n) { return (n + 3u) & ~3u; }

// ---- pieces
static int16_t ext_new(uint32_t off, uint16_t len) { if (fs_efree < 0) return -1; int16_t e = fs_efree; fs_efree = FS_E[e].next; FS_E[e].off = off; FS_E[e].len = len; FS_E[e].next = -1; return e; }
static void ext_drop(int16_t e) { while (e >= 0) { int16_t n = FS_E[e].next; FS_E[e].next = fs_efree; fs_efree = e; e = n; } }
static void ext_append(int16_t *head, int16_t e) { if (*head < 0) { *head = e; return; } int16_t t = *head; while (FS_E[t].next >= 0) t = FS_E[t].next; FS_E[t].next = e; }
static int fs_find(const char *path) { for (int i = 0; i < FS_FILES; i++) if (FS_F[i].used && !strcmp(FS_F[i].path, path)) return i; return -1; }
static int fs_slot(void) { for (int i = 0; i < FS_FILES; i++) if (!FS_F[i].used) return i; return -1; }
static void fs_parent(const char *path, char *out) {      // "/a/b" -> "/a"; "/a" -> "/"
  strncpy(out, path, FS_PATH - 1); out[FS_PATH - 1] = 0; char *s = strrchr(out, '/'); if (!s || s == out) { strcpy(out, "/"); return; } *s = 0;
}
static int fs_isdir(const char *path) { if (!strcmp(path, "/")) return 1; int i = fs_find(path); return i >= 0 && FS_F[i].isdir; }
static int fs_under(const char *path, const char *dir) { size_t n = strlen(dir); if (!strcmp(dir, "/")) return path[0] == '/' && path[1]; return !strncmp(path, dir, n) && path[n] == '/'; }

// ---- applying one committed record to the index (the same code for a mount and a live write)
static void fs_apply(uint8_t kind, const char *name, uint32_t dlen, uint32_t rec_off, uint32_t seq, uint8_t copy) {   // copy: a compaction copy, not a new version
  int i = fs_find(name);
  if (kind == RK_PUT || kind == RK_APPEND) {
    if (fs_pend_txn != seq) { ext_drop(fs_pend); fs_pend = -1; fs_pend_len = 0; }   // pieces of an older, unfinished change: not ours
    if (fs_pend_len != dlen) { ext_drop(fs_pend); fs_pend = -1; fs_pend_len = 0; return; }   // the pieces don't add up: refuse the record
    if (kind == RK_PUT) {
      if (i < 0) { i = fs_slot(); if (i < 0) { ext_drop(fs_pend); fs_pend = -1; return; } memset(&FS_F[i], 0, sizeof(Fent)); strcpy(FS_F[i].path, name); FS_F[i].used = 1; FS_F[i].ext = -1; FS_F[i].prev = -1; }
      else if (FS_F[i].isdir) { ext_drop(fs_pend); fs_pend = -1; return; }
      if (copy) ext_drop(FS_F[i].ext);                   // a copy replaces the pieces; the last version stays the last version
      else { int existed = FS_F[i].ver != 0; ext_drop(FS_F[i].prev); FS_F[i].prev = FS_F[i].ext; FS_F[i].prev_size = FS_F[i].size; FS_F[i].has_prev = (uint8_t)existed; }
      FS_F[i].ext = fs_pend; FS_F[i].size = dlen; FS_F[i].ver = seq ? seq : 1; FS_F[i].meta_off = rec_off;
    } else {
      if (i < 0 || FS_F[i].isdir) { ext_drop(fs_pend); fs_pend = -1; return; }
      ext_append(&FS_F[i].ext, fs_pend); FS_F[i].size += dlen; FS_F[i].ver = seq;
    }
    fs_pend = -1; fs_pend_len = 0; return;
  }
  ext_drop(fs_pend); fs_pend = -1; fs_pend_len = 0;     // any other record closes an open change
  if (kind == RK_DEL) { if (i >= 0) { ext_drop(FS_F[i].ext); ext_drop(FS_F[i].prev); FS_F[i].used = 0; } return; }
  if (kind == RK_MKDIR) { if (i < 0) { i = fs_slot(); if (i < 0) return; memset(&FS_F[i], 0, sizeof(Fent)); strcpy(FS_F[i].path, name); FS_F[i].used = 1; FS_F[i].isdir = 1; FS_F[i].ext = -1; FS_F[i].prev = -1; }
    if (FS_F[i].isdir) FS_F[i].meta_off = rec_off; return; }
  if (kind == RK_MOVE) {                                   // name holds "from\0to". Everything at or under from moves, even if from's own
    const char *from = name, *to = name + strlen(name) + 1;  // record was compacted away (its children may still carry the old name)
    if (fs_find(to) >= 0) return;
    size_t fl = strlen(from);
    for (int j = 0; j < FS_FILES; j++) if (FS_F[j].used && (!strcmp(FS_F[j].path, from) || fs_under(FS_F[j].path, from))) {
      char np[FS_PATH * 2]; strcpy(np, to); strcat(np, FS_F[j].path + fl); if (strlen(np) >= FS_PATH) continue; strcpy(FS_F[j].path, np); }
    (void)dlen; (void)rec_off; return;               // meta_off stays at the making record: compaction re-makes it under its new name
  }
}

// ---- reading a record at off in a sector; returns its total size, or 0 if it isn't a whole, committed record
typedef struct { uint8_t kind, flags; uint16_t nlen; uint32_t txn, dlen, sum; } RecH;
static uint32_t fs_rec_at(uint32_t off, uint32_t end, RecH *h, char *name) {
  uint8_t b[FS_RHEAD]; if (off + FS_RHEAD + 4 > end) return 0; fl_read(off, b, FS_RHEAD);
  if (b[0] != 'R' || b[1] != 'K') return 0;
  h->kind = b[2]; h->flags = b[3]; memcpy(&h->nlen, b + 4, 2); memcpy(&h->txn, b + 8, 4); memcpy(&h->dlen, b + 12, 4); memcpy(&h->sum, b + 16, 4);
  if (h->kind < RK_DATA || h->kind > RK_MOVE || h->nlen > 2 * FS_PATH) return 0;
  uint32_t body = h->nlen + (h->kind == RK_DATA ? h->dlen : 0), total = FS_RHEAD + fs_al4(body) + 4;
  if (off + total > end || (h->kind == RK_DATA && h->dlen > FS_SECTOR)) return 0;
  uint32_t s = fs_fnv(2166136261u, b, 16); uint8_t chunk[64];
  for (uint32_t k = 0; k < body; k += 64) { uint32_t m = body - k < 64 ? body - k : 64; fl_read(off + FS_RHEAD + k, chunk, m); s = fs_fnv(s, chunk, m); if (k < h->nlen && name) memcpy(name + k, chunk, (h->nlen - k) < m ? (h->nlen - k) : m); }
  if (s != h->sum || fs_rd32(off + FS_RHEAD + fs_al4(body)) != ~s) return 0;
  if (name) name[h->nlen] = 0;
  return total;
}

static int fs_books(void);
static int fs_mount(void) {
  fs_nsect = FL_SIZE / FS_SECTOR; if (fs_nsect > FS_MAXSECT) fs_nsect = FS_MAXSECT;
  memset(FS_F, 0, sizeof FS_F); for (int i = 0; i < FS_EXTS; i++) FS_E[i].next = (int16_t)(i + 1); FS_E[FS_EXTS - 1].next = -1; fs_efree = 0;
  fs_pend = -1; fs_pend_len = 0; fs_pend_txn = 0; fs_txn = 1; fs_sseq = 1; fs_active = 0xFFFFFFFFu;
  uint16_t *order = (uint16_t *)FS_TMP_COMPACT; int n = 0;   // the compaction buffer is free while mounting (8 KB of its 64)
  for (uint32_t s = 0; s < fs_nsect; s++) {
    uint32_t h[4]; fl_read(s * FS_SECTOR, h, 16); fs_used[s] = 0; fs_sseq_of[s] = 0;
    if (h[0] == FS_SMAGIC && h[3] == fs_fnv(2166136261u, h, 12)) { fs_state[s] = 1; fs_sseq_of[s] = h[1]; order[n++] = (uint16_t)s; if (h[1] >= fs_sseq) fs_sseq = h[1] + 1; }
    else { int blank = h[0] == 0xFFFFFFFFu && h[1] == 0xFFFFFFFFu && h[2] == 0xFFFFFFFFu && h[3] == 0xFFFFFFFFu;
      if (blank) { uint8_t b[64]; for (uint32_t k = 16; k < FS_SECTOR && blank; k += 64) { uint32_t m = FS_SECTOR - k < 64 ? FS_SECTOR - k : 64;   // never past the sector's end
          fl_read(s * FS_SECTOR + k, b, m); for (uint32_t j = 0; j < m; j++) if (b[j] != 0xFF) { blank = 0; break; } } }
      fs_state[s] = blank ? 0 : 2; }
  }
  for (int gap = n / 2; gap > 0; gap /= 2) for (int i = gap; i < n; i++) { uint16_t t = order[i]; int j = i; while (j >= gap && fs_sseq_of[order[j - gap]] > fs_sseq_of[t]) { order[j] = order[j - gap]; j -= gap; } order[j] = t; }
  char name[2 * FS_PATH + 2];
  for (int q = 0; q < n; q++) {
    uint32_t s = order[q], base = s * FS_SECTOR, off = base + FS_SHEAD, end = base + FS_SECTOR, clean_end = 1;
    for (;;) {
      RecH h; uint32_t t = fs_rec_at(off, end, &h, name);
      if (!t) { uint32_t w = off + 4 <= end ? fs_rd32(off) : 0xFFFFFFFFu; if (off < end && w != 0xFFFFFFFFu) { clean_end = 0; fs_bad_records++; } break; }
      fs_records++;
      if (h.txn >= fs_txn) fs_txn = h.txn + 1;
      if (h.kind == RK_DATA) {
        if (fs_pend_txn != h.txn) { ext_drop(fs_pend); fs_pend = -1; fs_pend_len = 0; fs_pend_txn = h.txn; }
        int16_t e = ext_new(off + FS_RHEAD + h.nlen, (uint16_t)h.dlen); if (e >= 0) { ext_append(&fs_pend, e); fs_pend_len += h.dlen; }
      } else { if (h.kind != RK_PUT && h.kind != RK_APPEND) fs_pend_txn = 0; fs_apply(h.kind, name, h.dlen, off, h.txn, h.flags & 1); }
      off += t;
    }
    fs_used[s] = (uint16_t)(off - base);
    if (q == n - 1 && clean_end) { fs_active = s; fs_wpos = off - base; }   // the newest sector, if it ends cleanly, keeps being written
    else if (q == n - 1) fs_used[s] = FS_SECTOR;          // a torn record: the rest of this sector is spent
  }
  ext_drop(fs_pend); fs_pend = -1; fs_pend_len = 0;
  return fs_books() ? 0 : 1;
}

// ---- writing: one record at a time, its commit word last
static uint32_t fs_free_sectors(void) { uint32_t k = 0; for (uint32_t s = 0; s < fs_nsect; s++) if (fs_state[s] == 0) k++; return k; }
static int fs_open_sector(void) {                         // take a free sector (erasing a dirty one if that's all there is)
  uint32_t pick = 0xFFFFFFFFu;
  uint32_t start = fs_active == 0xFFFFFFFFu ? 0 : fs_active + 1;   // round the flash, so every sector wears alike
  for (uint32_t k = 0; k < fs_nsect; k++) { uint32_t s = (start + k) % fs_nsect; if (fs_state[s] == 0) { pick = s; break; } }
  if (pick == 0xFFFFFFFFu) for (uint32_t s = 0; s < fs_nsect; s++) if (fs_state[s] == 2) { fl_erase(s); fs_state[s] = 0; pick = s; break; }
  if (pick == 0xFFFFFFFFu) return 0;
  uint32_t h[4] = {FS_SMAGIC, fs_sseq++, 0, 0}; h[3] = fs_fnv(2166136261u, h, 12);
  fl_write(pick * FS_SECTOR, h, 16); fs_state[pick] = 1; fs_sseq_of[pick] = h[1]; fs_active = pick; fs_wpos = FS_SHEAD; fs_used[pick] = FS_SHEAD;
  return 1;
}
static uint32_t fs_room(void) { return fs_active == 0xFFFFFFFFu ? 0 : FS_SECTOR - fs_wpos; }
static uint8_t fs_wflags;                                 // flags for the next commit record (1: a compaction copy)
static uint32_t fs_write_rec(uint8_t kind, uint32_t txn, const char *name, uint16_t nlen, const uint8_t *data, uint32_t dlen, uint32_t sumlen) {
  uint32_t body = nlen + (kind == RK_DATA ? dlen : 0), total = FS_RHEAD + fs_al4(body) + 4;   // returns the record's flash offset, 0 if no room
  if (total > fs_room()) { if (fs_active != 0xFFFFFFFFu) fs_used[fs_active] = FS_SECTOR; if (!fs_open_sector()) return 0; }
  uint32_t off = fs_active * FS_SECTOR + fs_wpos;
  uint8_t b[FS_RHEAD]; memset(b, 0, sizeof b); b[0] = 'R'; b[1] = 'K'; b[2] = kind; b[3] = kind == RK_DATA ? 0 : fs_wflags; memcpy(b + 4, &nlen, 2); memcpy(b + 8, &txn, 4);
  uint32_t lenfield = kind == RK_DATA ? dlen : sumlen; memcpy(b + 12, &lenfield, 4);
  uint32_t s = fs_fnv(2166136261u, b, 16); s = fs_fnv(s, name, nlen); if (kind == RK_DATA) s = fs_fnv(s, data, dlen); memcpy(b + 16, &s, 4);
#ifdef PLANT_FS_EARLY_COMMIT
  fs_wr32(off + FS_RHEAD + fs_al4(body), ~s);              // planted fault: the commit word first, the record after it
#endif
  fl_write(off, b, FS_RHEAD);
  if (nlen) fl_write(off + FS_RHEAD, name, nlen);
  if (kind == RK_DATA && dlen) fl_write(off + FS_RHEAD + nlen, data, dlen);
#ifndef PLANT_FS_EARLY_COMMIT
  fs_wr32(off + FS_RHEAD + fs_al4(body), ~s);              // the commit: last, so a cut before it leaves no record at all
#endif
  fs_wpos += total; fs_used[fs_active] = fs_wpos; fs_records++;
  return off;
}
static void fs_compact(void);
static uint32_t fs_space(void) { uint32_t f = fs_free_sectors(); return (f > FS_RESERVE ? (f - FS_RESERVE) * (FS_SECTOR - FS_SHEAD - FS_RHEAD - 8) : 0) + (fs_room() > FS_RHEAD + 8 ? fs_room() - FS_RHEAD - 8 : 0); }
static int fs_write_change(uint8_t kind, const char *path, const uint8_t *data, uint32_t len, const uint8_t *data2, uint32_t len2) {
  // a whole change: data pieces (data then data2), then the commit record. Pieces never span a sector.
  uint32_t need = len + len2 + (len + len2) / 512 * (FS_RHEAD + 8) + 2 * (FS_RHEAD + FS_PATH + 8);
  if (!fs_in_compact) { for (int tries = 0; tries < 8 && fs_space() < need; tries++) fs_compact(); if (fs_space() < need) return RF_FULL; }
  uint32_t txn = fs_txn++, done = 0, total = len + len2;
  while (done < total) {
    uint32_t room = fs_room(); if (room < FS_RHEAD + 64 + 4) { if (fs_active != 0xFFFFFFFFu) fs_used[fs_active] = FS_SECTOR; if (!fs_open_sector()) return RF_FULL; room = fs_room(); }
    uint32_t m = room - FS_RHEAD - 4; m &= ~3u; if (m > total - done) m = total - done;
    if (done < len && done + m > len) m = len - done;     // a piece comes from one buffer only
    const uint8_t *src = done < len ? data + done : data2 + (done - len);
    uint32_t at = fs_write_rec(RK_DATA, txn, "", 0, src, m, 0); if (!at) return RF_FULL;
    if (fs_pend_txn != txn) { ext_drop(fs_pend); fs_pend = -1; fs_pend_len = 0; fs_pend_txn = txn; }
    int16_t e = ext_new(at + FS_RHEAD, (uint16_t)m); if (e < 0) return RF_FULL; ext_append(&fs_pend, e); fs_pend_len += m;
    done += m;
  }
  if (!total) { fs_pend_txn = txn; ext_drop(fs_pend); fs_pend = -1; fs_pend_len = 0; }
  uint32_t at = fs_write_rec(kind, txn, path, (uint16_t)strlen(path), 0, 0, total); if (!at) return RF_FULL;
  fs_apply(kind, path, total, at, txn, fs_wflags & 1);
  return RF_OK;
}
static int fs_put2(const char *path, const uint8_t *a, uint32_t la, const uint8_t *b, uint32_t lb) {
  if (path[0] != '/' || strlen(path) >= FS_PATH || la + lb > FS_MAXFILE) return RF_TYPE;
  char par[FS_PATH]; fs_parent(path, par); if (!fs_isdir(par)) return RF_NOSUCH;
  if (fs_isdir(path)) return RF_TYPE;
  if (fs_find(path) < 0 && fs_slot() < 0) return RF_FULL;
  return fs_write_change(RK_PUT, path, a, la, b, lb);
}
static int fs_put(const char *path, const uint8_t *data, uint32_t len) { return fs_put2(path, data, len, 0, 0); }
static int fs_append(const char *path, const uint8_t *data, uint32_t len) {
  int i = fs_find(path); if (i < 0) return fs_put(path, data, len); if (FS_F[i].isdir) return RF_TYPE;
  if (FS_F[i].size + len > FS_MAXFILE) return RF_FULL;
  return fs_write_change(RK_APPEND, path, data, len, 0, 0);
}
static int fs_meta(uint8_t kind, const char *name, uint16_t nlen) {
  for (int tries = 0; tries < 8 && fs_space() < FS_RHEAD + 2 * FS_PATH + 16; tries++) fs_compact();
  uint32_t txn = fs_txn++; uint32_t at = fs_write_rec(kind, txn, name, nlen, 0, 0, 0); if (!at) return RF_FULL;
  fs_apply(kind, name, 0, at, txn, 0); return RF_OK;
}
static int fs_mkdir(const char *path) {
  if (path[0] != '/' || strlen(path) >= FS_PATH || !strcmp(path, "/")) return RF_TYPE;
  char par[FS_PATH]; fs_parent(path, par); if (!fs_isdir(par)) return RF_NOSUCH; if (fs_find(path) >= 0) return RF_TYPE; if (fs_slot() < 0) return RF_FULL;
  return fs_meta(RK_MKDIR, path, (uint16_t)strlen(path));
}
static int fs_rm(const char *path) {
  int i = fs_find(path); if (i < 0) return RF_NOSUCH;
  if (FS_F[i].isdir) for (int j = 0; j < FS_FILES; j++) if (FS_F[j].used && fs_under(FS_F[j].path, path)) return RF_TYPE;   // not empty
  return fs_meta(RK_DEL, path, (uint16_t)strlen(path));
}
static int fs_move(const char *from, const char *to) {
  if (fs_find(from) < 0) return RF_NOSUCH; if (fs_find(to) >= 0 || !strcmp(to, "/")) return RF_TYPE;
  if (to[0] != '/' || strlen(to) >= FS_PATH || fs_under(to, from)) return RF_TYPE;
  char par[FS_PATH]; fs_parent(to, par); if (!fs_isdir(par)) return RF_NOSUCH;
  char buf[2 * FS_PATH + 2]; size_t a = strlen(from), b = strlen(to); memcpy(buf, from, a + 1); memcpy(buf + a + 1, to, b); buf[a + 1 + b] = 0;
  return fs_meta(RK_MOVE, buf, (uint16_t)(a + 1 + b));
}
static uint32_t fs_read_ext(int16_t e, uint32_t pos, uint8_t *buf, uint32_t n) {
  uint32_t got = 0, at = 0;
  for (; e >= 0 && got < n; e = FS_E[e].next) { uint32_t L = FS_E[e].len;
    if (pos < at + L) { uint32_t from = pos > at ? pos - at : 0, m = L - from; if (m > n - got) m = n - got; fl_read(FS_E[e].off + from, buf + got, m); got += m; pos += m; }
    at += L; }
  return got;
}
static uint32_t fs_read(const char *path, uint32_t pos, uint8_t *buf, uint32_t n) { int i = fs_find(path); if (i < 0 || FS_F[i].isdir) return 0; return fs_read_ext(FS_F[i].ext, pos, buf, n); }
static int fs_undo(const char *path) {                    // put the last version back (it becomes the new version; undo again redoes)
  int i = fs_find(path); if (i < 0 || FS_F[i].isdir || !FS_F[i].has_prev) return RF_NOSUCH;
  uint8_t *tmp = FS_TMP_UNDO; uint32_t n = fs_read_ext(FS_F[i].prev, 0, tmp, FS_F[i].prev_size);
  if (n != FS_F[i].prev_size) return RF_NOSUCH;
  return fs_put(path, tmp, n);
}

// ---- compaction: copy what is live in the oldest sector forward, mark it dead, erase it
static void fs_compact(void) {
  uint32_t tail = 0xFFFFFFFFu, best = 0xFFFFFFFFu;
  for (uint32_t s = 0; s < fs_nsect; s++) if (fs_state[s] == 1 && s != fs_active && fs_sseq_of[s] < best) { best = fs_sseq_of[s]; tail = s; }
  if (tail == 0xFFFFFFFFu) { for (uint32_t s = 0; s < fs_nsect; s++) if (fs_state[s] == 2) { fl_erase(s); fs_state[s] = 0; return; } return; }
  uint32_t lo = tail * FS_SECTOR, hi = lo + FS_SECTOR;
  uint8_t *tmp = FS_TMP_COMPACT; fs_in_compact = 1;
  for (int i = 0; i < FS_FILES; i++) {
    if (!FS_F[i].used) continue;
    int in_tail = FS_F[i].meta_off >= lo && FS_F[i].meta_off < hi;
    for (int16_t e = FS_F[i].ext; e >= 0 && !in_tail; e = FS_E[e].next) if (FS_E[e].off >= lo && FS_E[e].off < hi) in_tail = 1;
    int prev_in = 0; for (int16_t e = FS_F[i].prev; e >= 0; e = FS_E[e].next) if (FS_E[e].off >= lo && FS_E[e].off < hi) prev_in = 1;
    if (prev_in) { ext_drop(FS_F[i].prev); FS_F[i].prev = -1; FS_F[i].prev_size = 0; FS_F[i].has_prev = 0; }   // undo reaches no further back
    if (!in_tail) continue;
    char path[FS_PATH]; strcpy(path, FS_F[i].path);
    if (FS_F[i].isdir) { uint32_t txn = fs_txn++; uint32_t at = fs_write_rec(RK_MKDIR, txn, path, (uint16_t)strlen(path), 0, 0, 0); if (at) FS_F[i].meta_off = at; continue; }
    fs_in_compact = 0;
    uint32_t n = fs_read_ext(FS_F[i].ext, 0, tmp, FS_F[i].size);
    fs_in_compact = 1; fs_wflags = 1; fs_write_change(RK_PUT, path, tmp, n, 0, 0); fs_wflags = 0; fs_in_compact = 0;   // a copy, not a new version
  }
  fs_in_compact = 0;
  fs_wr32(lo, 0);                                         // the old sector is marked dead before it is erased
  fs_state[tail] = 2; fl_erase(tail); fs_state[tail] = 0; fs_used[tail] = 0; fs_sseq_of[tail] = 0; fs_compactions++;
}

// ---- the books, and the numbers df shows
static uint32_t fs_live_in(uint32_t s) {
  uint32_t lo = s * FS_SECTOR, hi = lo + FS_SECTOR, live = 0;
  for (int i = 0; i < FS_FILES; i++) if (FS_F[i].used) {
    for (int16_t e = FS_F[i].ext; e >= 0; e = FS_E[e].next) if (FS_E[e].off >= lo && FS_E[e].off < hi) live += FS_E[e].len;
    for (int16_t e = FS_F[i].prev; e >= 0; e = FS_E[e].next) if (FS_E[e].off >= lo && FS_E[e].off < hi) live += FS_E[e].len; }
  return live;
}
static int fs_books(void) {
  int ok = 1;
  for (int i = 0; i < FS_FILES; i++) if (FS_F[i].used && !FS_F[i].isdir) {     // every file's size is the sum of its pieces
    uint32_t s = 0; for (int16_t e = FS_F[i].ext; e >= 0; e = FS_E[e].next) s += FS_E[e].len; if (s != FS_F[i].size) ok = 0;
    uint32_t p = 0; for (int16_t e = FS_F[i].prev; e >= 0; e = FS_E[e].next) p += FS_E[e].len; if (FS_F[i].prev >= 0 && p != FS_F[i].prev_size) ok = 0; }
  for (uint32_t s = 0; s < fs_nsect; s++) if (fs_state[s] == 1 && fs_live_in(s) > fs_used[s]) ok = 0;   // written = live + dead, dead >= 0
  int16_t e = fs_efree; uint32_t nfree = 0; while (e >= 0 && nfree <= FS_EXTS) { nfree++; e = FS_E[e].next; }
  uint32_t nused = 0; for (int i = 0; i < FS_FILES; i++) if (FS_F[i].used) { for (int16_t x = FS_F[i].ext; x >= 0; x = FS_E[x].next) nused++; for (int16_t x = FS_F[i].prev; x >= 0; x = FS_E[x].next) nused++; }
  if (nfree + nused != FS_EXTS) ok = 0;                  // every piece is in a file or free, once
  if (!ok) fs_books_bad++;
  return ok;
}
static void fs_df(uint32_t *total, uint32_t *live, uint32_t *written, uint32_t *free_bytes) {
  *total = fs_nsect * FS_SECTOR; *live = 0; *written = 0; *free_bytes = 0;
  for (uint32_t s = 0; s < fs_nsect; s++) { if (fs_state[s] == 1) { *written += fs_used[s]; *live += fs_live_in(s); } else if (fs_state[s] == 0) *free_bytes += FS_SECTOR; }
}
#endif
