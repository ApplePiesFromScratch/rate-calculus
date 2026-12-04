// ren_fuzz.cpp  frames that pass the sum but say anything, fed to one node (home or board) under ASan and UBSan.
// It plays the other side: beacons, grants, data streams of records with true and lying lengths, asks, reports, calls,
// acks for jobs that never were, and plain noise. Every N frames the node runs latches. Any memory fault, overflow or
// undefined step stops it with a trace. A node that is still answering at the end, with books shut, has held.
//   build: g++ -g -O1 -fsanitize=address,undefined -I../yado [profile -D] ren_fuzz.cpp -o ren_fuzz_home   (see ren_fuzz.sh)
//   run:   ./ren_fuzz_home home SEED FRAMES      ./ren_fuzz_board board SEED FRAMES
#include "desk_node.cpp"
static uint64_t st = 1; static uint32_t R(void) { st = st * 6364136223846793005ull + 1442695040888963407ull; return (uint32_t)(st >> 33); }
static uint8_t F[1500];
static int frame(int kind, int src, int dst, int job, uint32_t seq, uint32_t ack, const uint8_t *p, int n) {
  F[0] = 'R'; F[1] = (uint8_t)kind; put16(F + 2, src); put16(F + 4, dst); F[6] = (uint8_t)(1 + R() % 8); F[7] = (uint8_t)(R() % 4);
  put16(F + 8, job); put32(F + 10, seq); put32(F + 14, ack); put16(F + 18, n); put16(F + 20, R() % 4 ? ren_home_epoch | ren_epoch : R());   // the epoch: mostly the true one
  if (n) memcpy(F + 22, p, n); put32(F + 22 + n, fnv(F, (uint32_t)(22 + n), 0x811c9dc5u)); return 26 + n;
}
static int records(uint8_t *b, int cap) {                    // a run of records: types 0..12, lengths true, short, long or wild
  int o = 0; while (o + 3 < cap && R() % 5) { int t = R() % 13, n = R() % 4 == 0 ? (int)(R() % 70000) : (int)(R() % 200);
    int fill = n; if (o + 3 + fill > cap) fill = cap - o - 3; b[o] = (uint8_t)t; put16(b + o + 1, n); o += 3;
    for (int i = 0; i < fill; i++) { uint32_t r = R() % 8; b[o + i] = r == 0 ? 0 : r == 1 ? 0xFF : r == 2 ? '/' : (uint8_t)R(); }
    if (t == 1 && fill > 2 && R() % 2) { const char *c = "examples/primes.k 900"; int k = (int)strlen(c); if (k > fill - 2) k = fill - 2; memcpy(b + o + 1, c, k); }
    o += fill; }
  return o;
}
// ---- story mode: real conversations, then one change at a time (a byte, a length, an order). Random frames rarely reach the
// code that handles a job: counted with gcov, the first fuzzer never entered node_head, node_file, node_go or home_call. A check
// that never read that code is not evidence that it holds; this mode is there so it is read.
static uint16_t EP = 0x1234;
static int frame_e(int kind, int src, int dst, int job, uint32_t seq, uint32_t ack, const uint8_t *p, int n, uint16_t ep) {
  F[0] = 'R'; F[1] = (uint8_t)kind; put16(F + 2, src); put16(F + 4, dst); F[6] = 4; F[7] = 0; put16(F + 8, job); put32(F + 10, seq); put32(F + 14, ack);
  put16(F + 18, n); put16(F + 20, ep); if (n) memcpy(F + 22, p, n); put32(F + 22 + n, fnv(F, (uint32_t)(22 + n), 0x811c9dc5u)); return 26 + n;
}
static int rec(uint8_t *b, int t, const uint8_t *p, int n) { b[0] = (uint8_t)t; put16(b + 1, n); if (n) memcpy(b + 3, p, n); return n + 3; }
static void mutate(uint8_t *s, int n) { if (!n) return; int k = R() % 6;
  if (k == 0) s[R() % n] ^= (uint8_t)(1u << (R() % 8)); else if (k == 1) s[R() % n] = (uint8_t)R(); else if (k == 2) { int i = R() % n; s[i] = R() % 2 ? 0 : 0xFF; } }
static void send_stream(int src, int dst, int job, const uint8_t *st, int n, int me_peer) {   // cut into data frames by byte offset; sometimes out of order, twice, or short
  int o = 0; std::vector<std::pair<int, int>> fr; while (o < n) { int m = 1 + (int)(R() % 900); if (o + m > n) m = n - o; fr.push_back({o, m}); o += m; }
  if (R() % 5 == 0 && fr.size() > 1) std::swap(fr[0], fr[fr.size() - 1]);
  for (auto &q : fr) { int k = frame_e(K_DATA, src, dst, job, (uint32_t)q.first, 0, st + q.first, q.second, EP); node_rx(1, me_peer, F, k); if (R() % 7 == 0) node_rx(1, me_peer, F, k); }
}
static void ack_all(int as_peer, int to) {                    // answer whatever the node sends: an ack for each data frame
  int m, t; uint8_t out[1500]; for (int g = 0; g < 64 && node_tx_pop(&m, &t, out); g++) {
    int len = (int)get16(out + 18); node_tx_done(t, 1);
    if (out[1] == K_DATA && R() % 8) { int k = frame_e(K_ACK, as_peer, to, (int)get16(out + 8), 0, get32(out + 10) + (uint32_t)len, 0, 0, (uint16_t)get16(out + 20)); node_rx(1, as_peer, F, k); } }
}
static void story_board(long rounds) {                        // the fuzzer is the home (1); the node is board 7
  node_boot(0, 7, 1, 256, 0);
  uint8_t p[1500];
  for (long r = 0; r < rounds; r++) {
    for (int i = 0; i < 3; i++) { put16(p, 0); p[2] = 0; p[3] = 0; put16(p + 4, 1); put16(p + 6, 30000); p[8] = 0xFF; p[9] = 0; int k = frame_e(K_BEACON, 1, 0xFFFF, 0, 0, 0, p, 10, EP); node_rx(1, 1, F, k); }
    node_latches(2);
    const char *body[4] = {"let s = 0\nfor i in seq(1, 30) { s = s + i }\necho \"sum $s\"\n", "echo \"one\"\necho \"two\"\n", "let x = read(\"/home/x\")\nprintn $x\n", "echo \"a\"\nlet y = 1 +\n"};
    // the last body has a mistake in it: its error must go home
    const char *bd = body[R() % 4]; uint32_t bl = (uint32_t)strlen(bd), pr = fnv((const uint8_t *)bd, bl, 0x811c9dc5u);
    uint8_t st[4096]; int o = 0; uint8_t h[300]; int ho = 0; const char *cmd = "/job.k 3"; const char *cwd = "/home";
    h[ho++] = 1; put16(h + ho, strlen(cmd)); ho += 2; memcpy(h + ho, cmd, strlen(cmd)); ho += (int)strlen(cmd); h[ho++] = (uint8_t)strlen(cwd); memcpy(h + ho, cwd, strlen(cwd)); ho += (int)strlen(cwd);
    put32(h + ho, bl); put32(h + ho + 4, pr); ho += 8; h[ho++] = 7; memcpy(h + ho, "/job.k", 7); ho += 6;
    if (R() % 3 == 0) mutate(h, ho);
    o += rec(st + o, R_HEAD, h, ho);
    uint8_t fb[600]; fb[0] = 0; put32(fb + 1, 0); memcpy(fb + 5, bd, bl); if (R() % 4 == 0) mutate(fb, (int)bl + 5); o += rec(st + o, R_FILE, fb, (int)bl + 5);
    o += rec(st + o, R_GO, 0, 0);
    if (R() % 6 == 0) { uint8_t rv[64]; rv[0] = 0; int m = val_put(v_cstr("abc"), rv, 60); o += rec(st + o, R_RET, rv, m > 0 ? m : 0); }
    if (R() % 9 == 0) o += rec(st + o, R_KILL, 0, 0);
    if (R() % 3 == 0) mutate(st, o);
    int job = 0x0100 + (int)(r % 200) + 1; send_stream(1, 7, job, st, o, 1);
    for (int g = 0; g < 30; g++) { node_latches(4); ack_all(1, 7); }
    if (R() % 10 == 0) { EP = (uint16_t)(EP + 1); }      // the home's life changes now and then
  }
}
static void story_home(long rounds) {                         // the node is the home (1); the fuzzer is board 2 (a neighbour)
  node_boot(1, 1, 0, 1024, 0); node_put("/tmp/ns", "1500\n1600\n1700\n1800\n1900\n2000\n2100\n2200\n"); node_put("/home/x", "hello");
  node_latches(20); node_type("cat /tmp/ns | xargs -P 8 examples/primes.k");
  uint8_t p[1500]; int rbi = find_builtin("read"), wbi = find_builtin("write"), abi = find_builtin("append");
  for (long r = 0; r < rounds; r++) {
    EP = ren_epoch;
    put16(p, 2); p[2] = 1; p[3] = 0; put16(p + 4, 1); put16(p + 6, 0); p[8] = 0; p[9] = 0; int k = frame_e(K_BEACON, 2, 0xFFFF, 0, 0, 0, p, 10, EP); node_rx(1, 2, F, k);
    uint8_t t[8] = {1, 0, 0xFF, 1}; put32(t + 4, R()); k = frame_e(K_TAKE, 2, 1, 0, 0, 0, t, 8, R() % 8 ? EP : (uint16_t)R()); node_rx(1, 2, F, k);
    node_latches(3);
    int m, to, job = -1; uint8_t out[1500];
    while (node_tx_pop(&m, &to, out)) { node_tx_done(to, 1); if (to == 2 && out[1] == K_DATA && job < 0) job = (int)get16(out + 8); }
    if (job < 0) continue;
    uint8_t st[4096]; int o = 0; uint8_t nd[2] = {0, 0}; o += rec(st + o, R_NEED, nd, 1);
    for (int c = 0; c < (int)(R() % 4); c++) { uint8_t cb[300]; int bi = R() % 3 == 0 ? rbi : R() % 2 ? wbi : abi; cb[0] = (uint8_t)bi; cb[1] = (uint8_t)(bi == rbi ? 1 : 2); int co = 2;
      co += val_put(v_cstr(R() % 2 ? "/home/x" : "/tmp/fz"), cb + co, 200); if (bi != rbi) co += val_put(v_cstr("data"), cb + co, 90);
      if (R() % 4 == 0) mutate(cb, co); o += rec(st + o, R_CALL, cb, co); }
    const char *txt = "below 1500: 239 primes\n"; o += rec(st + o, R_OUT, (const uint8_t *)txt, (int)strlen(txt));
    uint8_t eb[64]; put32(eb, fnv((const uint8_t *)txt, (uint32_t)strlen(txt), 0x811c9dc5u)); put32(eb + 4, 0); int em = val_put(v_str("", 0), eb + 8, 50); if (R() % 4 == 0) mutate(eb, 8 + (em > 0 ? em : 0));
    o += rec(st + o, R_END, eb, 8 + (em > 0 ? em : 0));
    if (R() % 3 == 0) mutate(st, o);
    send_stream(2, 1, job, st, o, 2);
    for (int g = 0; g < 20; g++) { node_latches(3); ack_all(2, 1); }
  }
}
int main(int argc, char **argv) {
  int home = argc > 1 && !strcmp(argv[1], "home"); st = argc > 2 ? strtoull(argv[2], 0, 10) : 1; long frames = argc > 3 ? atol(argv[3]) : 20000;
  if (argc > 4 && !strcmp(argv[4], "story")) {
    if (home) story_home(frames); else story_board(frames);
    node_latches(1500); int m, to; uint8_t out[1500]; while (node_tx_pop(&m, &to, out)) node_tx_done(to, 1);
    node_out_clear(); node_type("seq 1 3"); node_latches(400); std::string o = node_out(); int alive = o.find("1\n2\n3") != std::string::npos;
    printf("%s story seed %s: %ld conversations; still answering: %s; books shut: %s\n", home ? "home" : "board", argv[2], frames, alive ? "yes" : "NO", node_books_shut() ? "yes" : "NO");
    return alive && node_books_shut() ? 0 : 1; }
  int me = home ? 1 : 7; node_boot(home, me, home ? 0 : 1, home ? 1024 : 256, 0);
  if (home) { node_put("/tmp/ns", "1500\n1600\n1700\n1800\n1900\n2000\n2100\n2200\n"); node_latches(50); node_type("cat /tmp/ns | xargs -P 8 examples/primes.k"); }
  uint8_t p[1500]; uint32_t seqs[8] = {0}; int jobs[8]; for (int i = 0; i < 8; i++) jobs[i] = 1 + R() % 0xFFFE;
  for (long f = 0; f < frames; f++) {   // half the home's data aims at its own job numbers (0x01xx)
    int peer = home ? 2 + R() % 6 : 1 + R() % 6, kind = R() % 7, n = 0, dst = R() % 6 == 0 ? (int)(R() & 0xFFFF) : (R() % 3 ? me : 0xFFFF);
    int ji = R() % 8, job = R() % 9 == 0 ? (int)(R() & 0xFFFF) : home && R() % 2 ? (0x0100 ^ (int)(R() % 40)) : jobs[ji]; uint32_t seq = seqs[ji], ack = R() % 3 ? R() % 4000 : R();
    switch (kind) {
      case 0: put16(p, R() % 3 ? R() % 40 : 0xFFFF); p[2] = R() % 4; p[3] = R(); put16(p + 4, home ? (R() % 2 ? 1 : R()) : 1); put16(p + 6, R()); p[8] = R(); p[9] = R() % 3; n = R() % 4 ? 10 : (int)(R() % 12); break;   // beacon
      case 1: for (int i = 0; i < 12; i++) p[i] = R(); n = R() % 13; put32(p, R() % 2 ? R() : 0x40000000u | (R() % 65536)); break;                 // a call
      case 2: p[0] = R() % 4; p[1] = R(); p[2] = R(); p[3] = R(); n = R() % 6; if (R() % 2) job = 0; break;                                             // an answer or an ask
      case 3: n = records(p, 1 + R() % 1300); if (R() % 4 == 0) seq = R() % 2 ? 0 : R(); seqs[ji] += n; if (!home && R() % 3 == 0) { peer = 1; seq = seq % 2 ? seq : 0; } break;   // data
      case 4: n = 0; break;                                                                                             // an ack
      case 5: for (int i = 0; i < 40; i++) p[i] = R(); n = R() % 41; break;                                             // a report
      default: n = R() % 300; for (int i = 0; i < n; i++) p[i] = R(); kind = R() % 256; break;                         // noise
    }
    int k = frame(kind < 6 ? kind : kind, peer, dst, job, seq, ack, p, n);
    if (R() % 50 == 0) { k = R() % (k + 1); F[0] = 'R'; }   // a frame cut short (its sum then fails, mostly)
    node_rx(1, peer, F, k);
    int m; int to; uint8_t out[1500]; while (node_tx_pop(&m, &to, out)) node_tx_done(to, R() % 4 != 0);
    if (f % 16 == 0) node_latches(1 + R() % 4);
  }
  node_latches(2000); int m, to; uint8_t out[1500]; while (node_tx_pop(&m, &to, out)) node_tx_done(to, 1);
  node_out_clear(); node_type("seq 1 3"); node_latches(400);
  std::string o = node_out(); int alive = o.find("1\n2\n3") != std::string::npos || o.find("1\r\n2") != std::string::npos;
  char bk[1200]; node_books(bk, sizeof bk);
  printf("%s seed %llu: %ld frames; still answering: %s; books shut: %s\n", home ? "home" : "board", (unsigned long long)(argc > 2 ? strtoull(argv[2], 0, 10) : 1), frames, alive ? "yes" : "NO", node_books_shut() ? "yes" : "NO");
  if (!alive) printf("--- out ---\n%s\n", o.c_str() + (o.size() > 600 ? o.size() - 600 : 0));
  return alive && node_books_shut() ? 0 : 1;
}
