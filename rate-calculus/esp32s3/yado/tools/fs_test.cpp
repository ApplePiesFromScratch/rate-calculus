// fs_test.cpp  y_fs.h on the desk, against a plain model, with the power cut at every byte.
// g++ -O2 -I../yado fs_test.cpp -o fs_test && ./fs_test        PLANT_FS_EARLY_COMMIT must make it FAIL.
// The flash model enforces what NOR flash does: a program can only turn 1s into 0s; an erase sets a sector to all 1s.
// A cut stops the power after a given number of programmed bytes: the last byte gets a random part of its 0 bits, and
// an erase in progress leaves a random mix of old and erased bytes. Nothing after the cut reaches the flash.
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#define FS_FILES 96
#define FS_EXTS 1024
static std::vector<uint8_t> FLASH; static long cut_budget = -1; static bool dead = false; static long bytes_programmed, bad_programs;
static uint32_t rs = 12345; static uint32_t rnd() { rs = rs * 1103515245u + 12345u; return rs >> 8; }
#include "y_fs.h"
static void fl_read(uint32_t off, void *buf, uint32_t n) { memcpy(buf, &FLASH[off], n); }
static void fl_write(uint32_t off, const void *buf, uint32_t n) {
  const uint8_t *b = (const uint8_t *)buf;
  for (uint32_t i = 0; i < n; i++) {
    if (dead) return;
    if (cut_budget == 0) { uint8_t want = FLASH[off + i] & b[i], part = FLASH[off + i] & (b[i] | (uint8_t)rnd()); FLASH[off + i] = part; (void)want; dead = true; return; }
    if ((FLASH[off + i] & b[i]) != b[i]) bad_programs++;   // asked to turn a 0 back into 1: flash can't
    FLASH[off + i] &= b[i]; bytes_programmed++; if (cut_budget > 0) cut_budget--; }
}
static void fl_erase(uint32_t s) {
  if (dead) return;
  if (cut_budget == 0) { for (uint32_t k = 0; k < FS_SECTOR; k++) if (rnd() & 1) FLASH[s * FS_SECTOR + k] = 0xFF; dead = true; return; }
  memset(&FLASH[s * FS_SECTOR], 0xFF, FS_SECTOR); if (cut_budget > 0) cut_budget--; }

typedef std::map<std::string, std::pair<int, std::string>> Model;   // path -> (isdir, content)
static Model state_of_fs() { Model m; for (int i = 0; i < FS_FILES; i++) if (FS_F[i].used) { std::string c; if (!FS_F[i].isdir) { c.resize(FS_F[i].size); if (FS_F[i].size) fs_read(FS_F[i].path, 0, (uint8_t *)&c[0], FS_F[i].size); } m[FS_F[i].path] = {FS_F[i].isdir, c}; } return m; }
struct Op { int kind; std::string a, b; };                  // 0 put, 1 append, 2 mkdir, 3 rm, 4 move, 5 undo
static int run_op(const Op &o) {
  if (o.kind == 0) return fs_put(o.a.c_str(), (const uint8_t *)o.b.data(), (uint32_t)o.b.size());
  if (o.kind == 1) return fs_append(o.a.c_str(), (const uint8_t *)o.b.data(), (uint32_t)o.b.size());
  if (o.kind == 2) return fs_mkdir(o.a.c_str());
  if (o.kind == 3) return fs_rm(o.a.c_str());
  if (o.kind == 4) return fs_move(o.a.c_str(), o.b.c_str());
  return fs_undo(o.a.c_str());
}
static std::string blob(int n, int seed) { std::string s(n, 'a'); for (int i = 0; i < n; i++) s[i] = (char)('a' + (i * 7 + seed * 13 + i / 50) % 26); return s; }
static std::vector<Op> random_ops(int n, int seed) {
  rs = (uint32_t)seed; std::vector<Op> v; const char *dirs[] = {"/", "/home", "/home/a", "/etc", "/bin"};
  for (int i = 0; i < n; i++) { Op o; int k = rnd() % 100; std::string d = dirs[rnd() % 5]; std::string base = d == "/" ? "" : d;
    std::string f = base + "/f" + std::to_string(rnd() % 12);
    if (k < 35) { o.kind = 0; o.a = f; int sz = (int)(rnd() % 9 == 0 ? rnd() % 9000 : rnd() % 300); o.b = blob(sz, i); }
    else if (k < 50) { o.kind = 1; o.a = f; o.b = blob((int)(rnd() % 200), i + 1); }
    else if (k < 60) { o.kind = 2; o.a = dirs[1 + rnd() % 4]; if (rnd() % 3 == 0) o.a += "/d" + std::to_string(rnd() % 3); }
    else if (k < 75) { o.kind = 3; o.a = f; }
    else if (k < 85) { o.kind = 4; o.a = f; o.b = base + "/f" + std::to_string(rnd() % 12); }
    else { o.kind = 5; o.a = f; }
    v.push_back(o); }
  return v;
}
static int fails = 0;
static void check(bool ok, const char *w) { printf("  %s  %s\n", ok ? "pass" : "FAIL", w); if (!ok) fails++; }
static uint8_t tmp_undo[FS_MAXFILE], tmp_compact[FS_MAXFILE];
int main() {
  FS_TMP_UNDO = tmp_undo; FS_TMP_COMPACT = tmp_compact;
  const uint32_t SECT = 48; FLASH.assign(SECT * FS_SECTOR, 0xFF); FL_SIZE = SECT * FS_SECTOR;
  printf("YADO filesystem, desk run (%u sectors of 4 KB)\n", SECT);
  // 1. random operations against the model, remounting often
  { fs_mount(); Model m; int bad = 0, nfull = 0, compares = 0; std::vector<Op> ops = random_ops(6000, 7);
    std::map<std::string, std::string> prev;              // the model's undo: the last version of each file, while kept
    for (size_t i = 0; i < ops.size(); i++) {
      Model before = state_of_fs(); int r = run_op(ops[i]); Model after = state_of_fs();
      if (r == RF_FULL) nfull++;
      if (!fs_books()) bad++;
      if (i % 37 == 0) { fs_mount(); Model again = state_of_fs(); compares++; if (again != after) { bad++; if (bad < 4) printf("   remount differs after op %zu (kind %d %s)\n", i, ops[i].kind, ops[i].a.c_str()); } }
    }
    printf("   6000 random operations: %d remount comparisons, %d refused FULL, %u compactions, books bad %u\n", compares, nfull, fs_compactions, fs_books_bad);
    check(bad == 0, "after every operation the books hold, and every remount equals the state before it");
    check(bad_programs == 0, "the filesystem never asked the flash to turn a 0 into a 1"); }
  // 2. the model: the same operations through a plain map must give the same answers (reference implementation)
  { FLASH.assign(SECT * FS_SECTOR, 0xFF); fs_mount(); std::map<std::string, std::pair<int, std::string>> ref; std::map<std::string, std::string> refprev; std::map<std::string, int> hasprev;
    std::vector<Op> ops = random_ops(3000, 99); int diff = 0;
    auto exists_dir = [&](const std::string &p) { return p == "/" || (ref.count(p) && ref[p].first); };
    auto parent = [](const std::string &p) { size_t k = p.rfind('/'); return k == 0 ? std::string("/") : p.substr(0, k); };
    for (auto &o : ops) {
      int r = run_op(o); int want = -1;
      if (o.kind == 0) { if (!exists_dir(parent(o.a))) want = RF_NOSUCH; else if (ref.count(o.a) && ref[o.a].first) want = RF_TYPE; else { if (ref.count(o.a)) { refprev[o.a] = ref[o.a].second; hasprev[o.a] = 1; } else hasprev[o.a] = 0; ref[o.a] = {0, o.b}; want = RF_OK; } }
      else if (o.kind == 1) { if (!ref.count(o.a)) { if (!exists_dir(parent(o.a))) want = RF_NOSUCH; else { ref[o.a] = {0, o.b}; hasprev[o.a] = 0; want = RF_OK; } } else if (ref[o.a].first) want = RF_TYPE; else { ref[o.a].second += o.b; want = RF_OK; } }
      else if (o.kind == 2) { if (o.a == "/" ) want = RF_TYPE; else if (!exists_dir(parent(o.a))) want = RF_NOSUCH; else if (ref.count(o.a)) want = RF_TYPE; else { ref[o.a] = {1, ""}; want = RF_OK; } }
      else if (o.kind == 3) { if (!ref.count(o.a)) want = RF_NOSUCH; else { bool empty = true; for (auto &kv : ref) if (kv.first.size() > o.a.size() && kv.first.compare(0, o.a.size(), o.a) == 0 && kv.first[o.a.size()] == '/') empty = false; if (ref[o.a].first && !empty) want = RF_TYPE; else { ref.erase(o.a); refprev.erase(o.a); hasprev.erase(o.a); want = RF_OK; } } }
      else if (o.kind == 4) { if (!ref.count(o.a)) want = RF_NOSUCH; else if (ref.count(o.b)) want = RF_TYPE; else if (!exists_dir(parent(o.b))) want = RF_NOSUCH; else { std::map<std::string, std::pair<int, std::string>> nr; for (auto &kv : ref) { if (kv.first == o.a) nr[o.b] = kv.second; else nr[kv.first] = kv.second; } ref = nr;
          if (refprev.count(o.a)) { refprev[o.b] = refprev[o.a]; refprev.erase(o.a); } if (hasprev.count(o.a)) { hasprev[o.b] = hasprev[o.a]; hasprev.erase(o.a); } want = RF_OK; } }
      else { if (!ref.count(o.a) || ref[o.a].first || !hasprev[o.a]) want = RF_NOSUCH; else { std::string cur = ref[o.a].second; ref[o.a].second = refprev[o.a]; refprev[o.a] = cur; want = RF_OK; } }
      if (r == RF_FULL) { printf("   FULL in the reference run: test sizes need a bigger flash\n"); diff++; break; }
      if (r != want && !(o.kind == 5 && r == RF_NOSUCH)) diff++;   // undo may lose its last version to a compaction: then it says NO SUCH
      if (o.kind == 5 && r == RF_NOSUCH && want == RF_OK) { std::swap(ref[o.a].second, refprev[o.a]); hasprev[o.a] = 0; }   // the model's swap, taken back
      if (state_of_fs() != ref) { diff++; if (diff < 4) printf("   state differs after kind %d %s %s (r=%d want=%d)\n", o.kind, o.a.c_str(), o.b.c_str(), r, want); }
    }
    check(diff == 0, "3000 operations: every answer and every state equals a plain map's (folders, moves, undo)"); }
  // 3. the power cut at every byte of a workload with compactions in it
  { std::vector<Op> ops = random_ops(260, 3);
    FLASH.assign(SECT * FS_SECTOR, 0xFF); cut_budget = -1; dead = false; bytes_programmed = 0; fs_mount();
    std::vector<Model> st; st.push_back(state_of_fs()); for (auto &o : ops) { run_op(o); st.push_back(state_of_fs()); }
    long total = bytes_programmed; uint32_t comp = fs_compactions; long cuts = 0, wrong = 0, cont_wrong = 0, step = total > 60000 ? 3 : 1;
    printf("   workload: 260 operations, %ld bytes programmed, %u compactions in it\n", total, comp);
    for (long c = 0; c <= total + 2; c += step) {
      FLASH.assign(SECT * FS_SECTOR, 0xFF); dead = false; cut_budget = -1; rs = (uint32_t)(c * 2654435761u); fs_mount(); cut_budget = c; size_t k = 0;
      for (; k < ops.size() && !dead; k++) run_op(ops[k]);
      if (!dead) { cut_budget = -1; continue; }
      dead = false; cut_budget = -1; fs_mount(); Model m = state_of_fs(); cuts++;
      if (!(m == st[k - 1] || m == st[k])) { wrong++; if (wrong < 4) printf("   cut at byte %ld (operation %zu): the mount is neither before nor after\n", c, k - 1); continue; }
      bool after = m == st[k] && st[k] != st[k - 1];        // carry on from the cut: the rest of the workload must land where it did uncut
      for (size_t j = after ? k : k - 1; j < ops.size(); j++) run_op(ops[j]);
      if (state_of_fs() != st.back() || !fs_books()) cont_wrong++;
    }
    printf("   %ld cuts (every %ld byte%s, partial bits on the last byte, erases torn): %ld wrong, %ld wrong after carrying on\n", cuts, step, step > 1 ? "s" : "", wrong, cont_wrong);
    check(cuts > 1000 && wrong == 0, "a cut anywhere leaves every file as it was before the change or after it");
    check(cont_wrong == 0, "after any cut, finishing the work lands on the same files as an uncut run"); }
  // 4. a folder renamed with children inside, then the flash churned until every old sector is compacted, then remounted
  { FLASH.assign(SECT * FS_SECTOR, 0xFF); cut_budget = -1; dead = false; fs_mount();
    fs_mkdir("/proj"); fs_mkdir("/proj/src"); fs_put("/proj/src/a.k", (const uint8_t *)"echo a", 6); fs_put("/proj/notes", (const uint8_t *)"n", 1);
    fs_move("/proj", "/work"); uint32_t c0 = fs_compactions; std::string big = blob(7000, 5);
    for (int i = 0; i < 400 && fs_compactions < c0 + SECT * 2; i++) fs_put("/churn", (const uint8_t *)big.data(), (uint32_t)big.size());
    fs_mount(); Model m = state_of_fs();
    bool ok = m.count("/work") && m.count("/work/src") && m.count("/work/src/a.k") && m["/work/src/a.k"].second == "echo a" && m.count("/work/notes") && !m.count("/proj") && !m.count("/proj/src/a.k");
    printf("   renamed folder after %u compactions and a remount: %s\n", fs_compactions - c0, ok ? "all children present under the new name" : "LOST");
    check(ok && fs_books(), "a renamed folder keeps its children through compaction and a remount"); }
  printf("%s (%d failing)\n", fails ? "SOME FAIL" : "ALL PASS", fails);
  return fails ? 1 : 0;
}
