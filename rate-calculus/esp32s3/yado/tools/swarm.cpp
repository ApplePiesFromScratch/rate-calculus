// swarm.cpp  a swarm of YADO boards on the desk: one copy of desk_node.so per board (each with its own memory), joined by
// a pretend radio and, where asked, pretend wires. Each round every board runs its latches (a stipulated rate per chip),
// then the air carries what was sent. The air model (all STIPULATED, stated in its numbers):
//   - boards sit on a plane; a frame is heard surely within RANGE*2/3, with falling odds out to RANGE, never past it;
//   - a unicast is tried up to 4 times (as ESP-NOW's own retries) and its sender is told whether it got through;
//   - ONE channel, shared, as a timeline: a round is AIR byte-times long (a byte-time: one byte at 1 Mbps). At each board the
//     air is busy until some time. A board listens before it talks: its frame starts when the air it hears is free, and only
//     if that is before the round's end (else it waits); a frame may run on into the next round. Every board in range of the
//     sender hears the air busy until the frame ends. A listener still hearing another frame when one starts loses the new
//     one: two senders that could not hear each other overlapped there (hidden boards).
//     A frame's cost: OVH (preamble, header, ack, gaps) + its bytes; a unicast to a near board goes FAST times quicker.
//     What a round is in time is not known until a board is timed: AIR = (ms a round) x 125. The checks sweep it.
//   - (the first model gave every board its own BPR bytes a round, as if each had a channel to itself: kept as --private)
//   - LOSS per mille of frames are lost anyway; CORRUPT per mille have one byte changed (the sums must catch them);
//   - a wire carries everything, every round, in order.
// Usage: swarm [--n N] [--layout line|grid|ring|scatter|four] [--range R] [--loss L] [--corrupt C] [--bpr B] [--hear H]
//              [--rounds MAX] [--seed S] [--wire a-b ...] [--put path hostfile] [--quiet] [--kill id@round] [--late id@round]
//              [--air A] [--ovh O] [--fast F] [--private] [--rules k=v,...] [--revive id@round] [--reboot id@round] [--show id]
//              lines on stdin are typed at the home
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>
#include <dlfcn.h>
#include <unistd.h>
#include <sys/stat.h>
struct Node {
  void *h; int id, chip, lat, x, y, dead;
  int (*boot)(int, int, int, int, int); void (*latches)(int); void (*rx)(int, int, const uint8_t *, int); int (*pop)(int *, int *, uint8_t *);
  void (*done)(int, int); int (*idle)(void); void (*type)(const char *); const char *(*out)(void); void (*out_clear)(void); void (*books)(char *, int);
  int (*shut)(void); unsigned (*ndone)(void); unsigned (*steps)(void); int (*cost)(void); int (*neigh)(void); int (*put)(const char *, const char *);
  std::vector<std::vector<uint8_t>> inbox; std::vector<int> inbox_from, inbox_med; int heard_bytes; long busy; int pend_len, pend_med, pend_to; uint8_t pend[1500];
  void (*rules)(int, int);
};
static uint32_t rs = 1; static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static std::vector<Node> N; static std::vector<std::pair<int, int>> WIRES;
static int RANGE = 30, LOSS = 0, CORRUPT = 0, BPR = 1500, HEAR = 6000, AIR = 2000, OVH = 60, FAST = 8, PRIVATE = 0;
static long kind_air[8], kind_n[8]; static long air_frames, air_lost, air_bytes, wire_frames, collide, deferred, air_used;
template <class T> static void sym(void *h, T &f, const char *nm) { f = (T)dlsym(h, nm); if (!f) { fprintf(stderr, "swarm: %s missing\n", nm); exit(2); } }
static int dist2(const Node &a, const Node &b) { int dx = a.x - b.x, dy = a.y - b.y; return dx * dx + dy * dy; }
static int heard(const Node &a, const Node &b) {           // does b hear a frame from a? (one try)
  int d2 = dist2(a, b), r = RANGE, near = RANGE * 2 / 3; if (d2 > r * r) return 0;
  if (LOSS && (int)(rnd() % 1000) < LOSS) return 0;
  if (d2 <= near * near) return 1; int d = 0; while ((d + 1) * (d + 1) <= d2) d++; return (int)(rnd() % (unsigned)(r - near)) >= d - near;
}
static int wired(int a, int b) { for (auto &w : WIRES) if ((w.first == a && w.second == b) || (w.first == b && w.second == a)) return 1; return 0; }
static Node *by_id(int id) { for (auto &n : N) if (n.id == id) return &n; return 0; }
static void deliver(Node &to, int from, int med, const uint8_t *b, int n) {
  if (to.dead) return;
  if (med == 1 && PRIVATE) { if (to.heard_bytes + n > HEAR) { collide++; return; } to.heard_bytes += n; }   // the private model's cap (the shared air has its own)
  std::vector<uint8_t> f(b, b + n);
  if (med == 1 && CORRUPT && (int)(rnd() % 1000) < CORRUPT) f[rnd() % (unsigned)n] ^= (uint8_t)(1 + rnd() % 255);
  to.inbox.push_back(f); to.inbox_from.push_back(from); to.inbox_med.push_back(med);
}
static int in_range(const Node &a, const Node &b) { return dist2(a, b) <= RANGE * RANGE; }
static int next_frame(Node &s, int *med, int *to, uint8_t *b) {
  if (s.pend_len) { int n = s.pend_len; *med = s.pend_med; *to = s.pend_to; memcpy(b, s.pend, (size_t)n); s.pend_len = 0; return n; }
  return s.pop(med, to, b);
}
static void shared_round(void) {                           // the air as a timeline: busy = when the air, as heard at that board, is free again
  for (auto &n : N) n.busy = n.busy > AIR ? n.busy - AIR : 0;   // a frame that ran past the round's end goes on into this one
  std::vector<char> stop(N.size(), 0);
  for (auto &s : N) if (s.dead) { int m, t; uint8_t b[1500]; s.pend_len = 0; while (s.pop(&m, &t, b)) {} }
  int going = 1;
  while (going) { going = 0;                              // one frame from each board in turn, from a random start
    size_t st = rnd() % N.size();
    for (size_t k = 0; k < N.size(); k++) { size_t si = (st + k) % N.size(); Node &s = N[si]; if (s.dead || stop[si]) continue;
      if (s.busy >= AIR) { stop[si] = 1; continue; }        // the air it hears is taken to the round's end: its frames wait
      int med, to, len; uint8_t b[1500]; len = next_frame(s, &med, &to, b); if (len <= 0) { stop[si] = 1; continue; } going = 1;
      if (med == 2) { for (auto &r : N) if (&r != &s && wired(s.id, r.id) && (to == 0xFFFF || to == r.id)) { deliver(r, s.id, 2, b, len); wire_frames++; }
        if (to != 0xFFFF) s.done(to, by_id(to) && wired(s.id, to) && !by_id(to)->dead); continue; }
      Node *r1 = to == 0xFFFF ? 0 : by_id(to);
      long cost = OVH + (r1 && dist2(s, *r1) <= (RANGE * 2 / 3) * (RANGE * 2 / 3) ? len / FAST : len);
      air_frames++; air_bytes += len; { int kd = b[1] < 8 ? b[1] : 0; kind_n[kd]++; kind_air[kd] += cost; }
      int tries = to == 0xFFFF ? 1 : 4, ok = 0;
      for (int t = 0; t < tries && !ok; t++) { if (t && s.busy >= AIR) { s.pend_len = 0; break; }
        long T = s.busy;                                   // it starts when the air it hears is free
        for (auto &r : N) { if (&r == &s || !in_range(s, r)) continue;
          int col = r.busy > T;                            // r is still hearing a frame s could not hear: they overlap there
          if (to == 0xFFFF) { if (col) { collide++; air_lost++; } else if (heard(s, r)) deliver(r, s.id, 1, b, len); else air_lost++; }
          else if (&r == r1) { if (col) collide++; else if (!r1->dead && heard(s, r)) ok = 1; }
          if (r.busy < T + cost) r.busy = T + cost; }
        s.busy = T + cost; air_used += cost; }
      if (to != 0xFFFF) { if (ok) deliver(*r1, s.id, 1, b, len); else air_lost++; s.done(to, ok); } } }
  for (auto &n : N) if (n.busy >= AIR) deferred++;
  for (auto &n : N) { for (size_t i = 0; i < n.inbox.size(); i++) n.rx(n.inbox_med[i], n.inbox_from[i], n.inbox[i].data(), (int)n.inbox[i].size()); n.inbox.clear(); n.inbox_from.clear(); n.inbox_med.clear(); }
}
static void air_round(void) {
  if (!PRIVATE) { shared_round(); return; }
  for (auto &n : N) n.heard_bytes = 0;
  for (auto &s : N) { if (s.dead) { int m, t; uint8_t b[1500]; while (s.pop(&m, &t, b)) {} continue; }
    int budget = BPR, med, to; uint8_t b[1500]; int len;
    while (budget > 0 && (len = s.pop(&med, &to, b)) > 0) {
      if (med == 2) {                                       // a wire: everything, in order
        for (auto &r : N) if (&r != &s && wired(s.id, r.id) && (to == 0xFFFF || to == r.id)) { deliver(r, s.id, 2, b, len); wire_frames++; }
        if (to != 0xFFFF) s.done(to, by_id(to) && wired(s.id, to) && !by_id(to)->dead); continue; }
      budget -= len; air_frames++; air_bytes += len;
      if (to == 0xFFFF) { for (auto &r : N) if (&r != &s && heard(s, r)) deliver(r, s.id, 1, b, len); else if (&r != &s) air_lost++; }
      else { Node *r = by_id(to); int ok = 0; for (int k = 0; k < 4 && r && !r->dead && !ok; k++) ok = heard(s, *r);
        if (ok) deliver(*r, s.id, 1, b, len); else air_lost++; s.done(to, ok); } } }
  for (auto &n : N) { for (size_t i = 0; i < n.inbox.size(); i++) n.rx(n.inbox_med[i], n.inbox_from[i], n.inbox[i].data(), (int)n.inbox[i].size()); n.inbox.clear(); n.inbox_from.clear(); n.inbox_med.clear(); }
}
int main(int argc, char **argv) {
  int n = 4, rounds = 200000, quiet = 0; std::string rulestr; std::string layout = "four"; std::vector<std::pair<std::string, std::string>> puts; std::vector<std::pair<int, int>> kills, lates, revives, reboots; std::vector<int> shows;
  for (int i = 1; i < argc; i++) { std::string a = argv[i]; auto nx = [&]() { return i + 1 < argc ? argv[++i] : (char *)"0"; };
    if (a == "--n") n = atoi(nx()); else if (a == "--layout") layout = nx(); else if (a == "--range") RANGE = atoi(nx()); else if (a == "--loss") LOSS = atoi(nx());
    else if (a == "--corrupt") CORRUPT = atoi(nx()); else if (a == "--bpr") BPR = atoi(nx()); else if (a == "--hear") HEAR = atoi(nx()); else if (a == "--rounds") rounds = atoi(nx());
    else if (a == "--air") AIR = atoi(nx()); else if (a == "--ovh") OVH = atoi(nx()); else if (a == "--fast") FAST = atoi(nx()); else if (a == "--private") PRIVATE = 1;
    else if (a == "--rules") rulestr = nx();
    else if (a == "--seed") rs = (uint32_t)atoi(nx()) * 2654435761u + 1; else if (a == "--quiet") quiet = 1;
    else if (a == "--wire") { int x, y; if (sscanf(nx(), "%d-%d", &x, &y) == 2) WIRES.push_back({x, y}); }
    else if (a == "--put") { std::string p = nx(), f = nx(); puts.push_back({p, f}); }
    else if (a == "--show") shows.push_back(atoi(nx()));
    else if (a == "--revive") { int x, y; if (sscanf(nx(), "%d@%d", &x, &y) == 2) revives.push_back({x, y}); }
    else if (a == "--reboot") { int x, y; if (sscanf(nx(), "%d@%d", &x, &y) == 2) reboots.push_back({x, y}); }
    else if (a == "--late") { int x, y; if (sscanf(nx(), "%d@%d", &x, &y) == 2) lates.push_back({x, y}); }
    else if (a == "--kill") { int x, y; if (sscanf(nx(), "%d@%d", &x, &y) == 2) kills.push_back({x, y}); } }
  const char *dir = getenv("SWARM_LIB") ? getenv("SWARM_LIB") : "."; char tmpd[] = "/tmp/swarmXXXXXX"; if (!mkdtemp(tmpd)) return 2;
  if (layout == "four") n = 4;
  auto load = [&](Node &d, int i) -> int {                  // one board: its own copy of the .so (its own memory), booted
    char src[512], dst[512]; snprintf(src, sizeof src, "%s/%s", dir, i == 0 ? "desk_node_home.so" : "desk_node_board.so"); char td[] = "/tmp/swarmXXXXXX"; if (!mkdtemp(td)) return 2; snprintf(dst, sizeof dst, "%s/n%d.so", td, i);
    FILE *a = fopen(src, "rb"), *b = fopen(dst, "wb"); if (!a || !b) { fprintf(stderr, "swarm: cannot copy %s\n", src); return 2; }
    char buf[65536]; size_t k; while ((k = fread(buf, 1, sizeof buf, a)) > 0) fwrite(buf, 1, k, b); fclose(a); fclose(b);
    d.h = dlopen(dst, RTLD_NOW | RTLD_LOCAL); if (!d.h) { fprintf(stderr, "swarm: %s\n", dlerror()); return 2; }
    sym(d.h, d.boot, "node_boot"); sym(d.h, d.latches, "node_latches"); sym(d.h, d.rx, "node_rx"); sym(d.h, d.pop, "node_tx_pop"); sym(d.h, d.done, "node_tx_done");
    sym(d.h, d.idle, "node_idle"); sym(d.h, d.type, "node_type"); sym(d.h, d.out, "node_out"); sym(d.h, d.out_clear, "node_out_clear"); sym(d.h, d.books, "node_books");
    sym(d.h, d.shut, "node_books_shut"); sym(d.h, d.ndone, "node_done"); sym(d.h, d.steps, "node_steps"); sym(d.h, d.cost, "node_cost"); sym(d.h, d.neigh, "node_neigh"); sym(d.h, d.put, "node_put"); sym(d.h, d.rules, "node_rules"); { void (*salt)(unsigned) = (void (*)(unsigned))dlsym(d.h, "node_salt"); unsigned sv = (unsigned)rnd(); if (salt) salt(sv); }   // older boards have no epoch: optional
    d.pend_len = 0; d.busy = 0;
    for (size_t q = 0; q < rulestr.size();) { int key, val, used = 0; if (sscanf(rulestr.c_str() + q, "%d=%d%n", &key, &val, &used) == 2) d.rules(key, val); size_t c = rulestr.find(',', q); if (c == std::string::npos) break; q = c + 1; }
    int wire = 0; for (auto &w : WIRES) if (w.first == d.id || w.second == d.id) wire = 1;
    d.boot(i == 0, d.id, d.chip, i == 0 ? 1024 : 256, wire);   // the rules again after boot (ren_start sets jobs_max from the profile)
    for (size_t q = 0; q < rulestr.size();) { int key, val; if (sscanf(rulestr.c_str() + q, "%d=%d", &key, &val) == 2) d.rules(key, val); size_t c = rulestr.find(',', q); if (c == std::string::npos) break; q = c + 1; }
    unlink(dst); rmdir(td); return 0;
  };
  for (int i = 0; i < n; i++) {
    Node d; memset((void *)&d, 0, sizeof(void *) * 0); d.id = i + 1; d.dead = 0;
    if (layout == "four") { static const int CH[4] = {0, 1, 1, 2}, X[4] = {0, 6, 12, 4}, Y[4] = {0, 3, 0, 9}; d.chip = CH[i]; d.x = X[i]; d.y = Y[i]; }   // the S3, two ESP32s, the C3 on one desk
    else { d.chip = i == 0 ? 0 : (i % 3 == 0 ? 2 : 1);
      if (layout == "line") { d.x = i * (RANGE * 3 / 5); d.y = 0; }
      else if (layout == "grid") { int w = 1; while (w * w < n) w++; d.x = (i % w) * (RANGE * 3 / 5); d.y = (i / w) * (RANGE * 3 / 5); }
      else if (layout == "ring") { d.x = 0; d.y = 0; if (i) { d.x = (int)((rnd() % 41)) - 20; d.y = (int)((rnd() % 41)) - 20; } }
      else { d.x = (int)(rnd() % (unsigned)(RANGE * 3)); d.y = (int)(rnd() % (unsigned)(RANGE * 3)); if (!i) { d.x = RANGE * 3 / 2; d.y = RANGE * 3 / 2; } } }
    d.lat = d.chip == 2 ? 3 : 4;                            // STIPULATED: a C3 does three latches while an S3 or ESP32 does four
    if (load(d, i)) return 2;
    N.push_back(d);
  }
  rmdir(tmpd);
  Node &home = N[0];
  for (auto &lq : lates) { Node *k = by_id(lq.first); if (k) k->dead = 1; }   // a board switched on later: dead (and deaf) until then
  for (auto &p : puts) { FILE *f = fopen(p.second.c_str(), "rb"); if (!f) { fprintf(stderr, "swarm: %s?\n", p.second.c_str()); return 2; } std::string t; char b[4096]; size_t k; while ((k = fread(b, 1, sizeof b, f)) > 0) t.append(b, k); fclose(f); home.put(p.first.c_str(), t.c_str()); }
  std::vector<std::string> lines; char lb[4096]; while (fgets(lb, sizeof lb, stdin)) { size_t L = strlen(lb); while (L && (lb[L - 1] == '\n' || lb[L - 1] == '\r')) lb[--L] = 0; lines.push_back(lb); }
  size_t next = 0; long r = 0, line_start = 0; int settle = 0;
  for (r = 0; r < rounds; r++) {
    for (auto &q : revives) if (r == q.second) { Node *k = by_id(q.first); if (k) k->dead = 0; fprintf(stderr, "[round %ld: board %d on again, as it was]\n", r, q.first); }
    for (auto &q : reboots) if (r == q.second) { for (size_t z = 0; z < N.size(); z++) if (N[z].id == q.first) { Node &k = N[z]; dlclose(k.h); k.inbox.clear(); k.inbox_from.clear(); k.inbox_med.clear(); k.pend_len = 0;
          if (load(k, (int)z)) return 2; k.dead = 0;
          if (z == 0) for (auto &p : puts) { FILE *f = fopen(p.second.c_str(), "rb"); if (!f) continue; std::string t; char b[4096]; size_t kk; while ((kk = fread(b, 1, sizeof b, f)) > 0) t.append(b, kk); fclose(f); k.put(p.first.c_str(), t.c_str()); }
          fprintf(stderr, "[round %ld: board %d rebooted: its memory wiped]\n", r, q.first); } }
    for (auto &lq : lates) if (r == lq.second) { Node *k = by_id(lq.first); if (k) k->dead = 0; fprintf(stderr, "[round %ld: board %d switched on]\n", r, lq.first); }
    for (auto &kq : kills) if (r == kq.second) { Node *k = by_id(kq.first); if (k) k->dead = 1; fprintf(stderr, "[round %ld: board %d switched off]\n", r, kq.first); }
    for (auto &d : N) if (!d.dead) d.latches(d.lat);
    air_round();
    if (home.idle()) {
      if (next < lines.size()) {
        if (r > 0 && next > 0) fprintf(stderr, "[line %zu took %ld rounds]\n", next, r - line_start);
        if (lines[next].rfind("#wait ", 0) == 0) { int w = atoi(lines[next].c_str() + 6); if (settle < w) { settle++; continue; } settle = 0; next++; continue; }
        home.type(lines[next].c_str()); next++; line_start = r; }
      else if (++settle > 40) break; }
    else settle = 0;
    if (!quiet) { fputs(home.out(), stdout); home.out_clear(); }
  }
  if (next > 0) fprintf(stderr, "[line %zu took %ld rounds]\n", next, r - line_start);
  fputs(home.out(), stdout); fflush(stdout);
  char b[1200]; home.books(b, sizeof b);
  int shut = 1; unsigned jobs = 0; long open_links = 0; for (auto &d : N) { if (!d.dead && !d.shut()) shut = 0; jobs += d.ndone(); open_links += d.neigh(); }
  fprintf(stderr, "[swarm: %zu boards, %ld rounds; air %ld frames %ld bytes, %ld lost, %ld collided, %ld waited for the air; wire %ld frames; links open %ld; jobs done on boards %u; books %s]\n",
          N.size(), r, air_frames, air_bytes, air_lost, collide, deferred, wire_frames, open_links, jobs, shut ? "shut on every board" : "OPEN somewhere");
  fprintf(stderr, "%s\n", b);
  if (!PRIVATE) { static const char *KN[8] = {"?", "beacon", "call", "answer", "data", "ack", "report", "?"}; long tot = 0; for (int k = 0; k < 8; k++) tot += kind_air[k];
    fprintf(stderr, "[air by kind (first try of each frame):"); for (int k = 1; k < 7; k++) if (kind_n[k]) fprintf(stderr, " %s %ld frames %ld%%", KN[k], kind_n[k], tot ? kind_air[k] * 100 / tot : 0); fprintf(stderr, "]\n"); }
  for (int id : shows) { Node *k = by_id(id); if (!k) continue; char bb[1200]; k->books(bb, sizeof bb); fprintf(stderr, "[board %d: cost %d, links %d]\n%s\n", id, k->cost(), k->neigh(), bb); }
  int maxc = 0, unreach = 0; for (auto &d : N) { int c = d.cost(); if (c == 0xFFFF) unreach++; else if (c > maxc) maxc = c; }
  fprintf(stderr, "[cost field: deepest %d, boards with no way home %d]\n", maxc, unreach);
  return shut ? 0 : 3;
}
