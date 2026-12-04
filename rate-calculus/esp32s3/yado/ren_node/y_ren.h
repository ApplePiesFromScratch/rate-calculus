// y_ren.h  REN (連, to join): YADO on many boards as one. Radio (ESP-NOW) and wire are two ways across; the rules are the same.
//
// What it is built from (DESIGN.md §7 has the long form):
//  - LACE: a link is a reading laid by use (every frame heard lays), forgotten by a carry that visits one neighbour at a time
//    (an odd stride, so every one each lap), cut by a failed send. Below theta it reads as a wall: no frame goes that way.
//  - HIGH NOON's flood field: one cost-to-home field, refreshed by beacons; every frame for the home goes downhill.
//    Frames from the home to a board follow the trail laid by that board's own frames coming up (as ants do).
//  - Response thresholds (as in social insects): the home calls a job out with a stimulus; a board takes it when the
//    stimulus it hears (less a share per hop) is over its threshold for that kind of job. Doing a kind well lowers the
//    threshold for that kind; losing one raises it; both drift back by a carry. The call gets louder while a job waits.
//    No scheduler, no table of every board: each board keeps its neighbours and its own thresholds.
//  - From the latent-communication papers, read for what they do: pass what is already held (files go once and are kept
//    by their print, then only named), and check that the channel carried what it claims (a job's print, end to end).
//  - Exact arithmetic everywhere, so the same job gives the same print on an Xtensa and a RISC-V board.
//
// Everything is counted: frames (sent, received, forwarded, refused by sum, by route, by hops), link readings
// (held = laid - forgot - cut), jobs (offered = granted + waiting; ended = ok + refused + lost), bytes shipped and spared.
#ifndef Y_REN_H
#define Y_REN_H
#ifndef REN_MTU
#define REN_MTU 1400                                       // ESP-NOW v2 carries 1470 bytes a frame
#endif
#ifndef REN_NEIGH
#define REN_NEIGH 16                                       // a board keeps at most this many neighbours: who is near whom, no more
#endif
#ifndef REN_NODES
#define REN_NODES 128                                      // the home's table of boards it has heard of
#endif
#ifndef REN_CONV
#define REN_CONV 6                                         // jobs in flight through this board's ends
#endif
#ifndef REN_JOBS_MAX
#define REN_JOBS_MAX 2                                     // jobs this board runs at once (a board without PSRAM: 1)
#endif
#define REN_HEAD 22                                         // ... len16, then the home's epoch16: which life of the home a frame belongs to
#define REN_SUM 4
#define REN_PAY (REN_MTU - REN_HEAD - REN_SUM)
#ifndef REN_TRAIL
#define REN_TRAIL 48                                       // routes down, one per board heard from (the home: one per board in the swarm)
#endif
#define REN_SEEN 24
#ifndef REN_TXBUF
#define REN_TXBUF 4096
#endif
#ifndef REN_RXBUF
#define REN_RXBUF 2048
#endif
#define REN_WIN (REN_TXBUF * 2 / 3 > REN_PAY ? REN_TXBUF * 2 / 3 : REN_PAY)   // bytes in flight on one job's way
#define REN_KINDS 8
#define REN_BCAST 0xFFFF
#define REN_TTL 8
#define REN_FILES 6
enum { K_BEACON = 1, K_OFFER, K_TAKE, K_DATA, K_ACK, K_REPORT };
enum { R_HEAD = 1, R_FILE, R_GO, R_RET, R_KILL, R_NEED, R_OUT, R_CALL, R_END };
enum { MED_LOOP = 0, MED_AIR, MED_WIRE };
enum { J_FREE = 0, J_OFFER, J_SHIP, J_RUN, J_DONE };
static const char *const CHIP_NAME[] = {"S3", "ESP32", "C3", "desk", "?"};

// ---- what the board (or the desk) gives REN
static int ren_tx(uint8_t medium, uint16_t to, const uint8_t *b, int n);   // 0: on its way; -1: busy now, try again
// and what it calls: ren_rx(medium, from, b, n) for each frame heard; ren_tx_done(to, ok) for each unicast's outcome.

// ---- the rules, all whole numbers, all here (shown by `ren`)
typedef struct { uint16_t link_theta, lay_heard, link_start, forget_every, beacon_every, report_every;
                 uint16_t stim0, stim_step, stim_hop, offer_every, theta0, theta_min, theta_max, load_step, home_step;
                 uint16_t rto0, rto_max, lost_after, take_wait, trail_life, keep, jobs_max, spread_bg, regrant;
                 uint16_t beacon_max, quiet_k, report_max, ask_wait, seen_for, want_jump, twice_wait, recalls, ask_raise, reach_start, reach_lay, reach_theta, aff_wait; } RenRules;
static RenRules RR = {12000, 9000, 30000, 2, 24, 256, 24000, 6000, 1000, 20, 20000, 2000, 60000, 30000, 30000, 16, 400, 900, 120, 900, 100, 2, 1, 160,
                      192, 3, 2048, 24, 4096, 12000, 200, 4, 4, 12000, 20000, 12000, 150};

// Two sets of rules: the first guess, and one evolved on the desk in a changing world (thin air, scattered boards: faster;
// rich air, a big grid: slower; DESIGN.md §8). Which is better on real boards is for them to say. The home picks (ren thin,
// ren first); the choice rides the beacons, so every board follows, as the need for work does.
static const uint8_t REN_PRESET_AT[20] = {0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 13, 14, 15, 20, 23, 24, 25, 27, 29, 32};
static const uint16_t REN_THIN[20] = {3000, 9000, 1, 48, 60, 6000, 18750, 312, 20, 4218, 1405, 60000, 6, 150, 160, 162, 1, 120, 36000, 1};
static RenRules RR_FIRST; static uint8_t ren_ruleset;
static void ren_use_rules(uint8_t set) {
  uint16_t jm = RR.jobs_max; if (set == 1) { uint16_t *r = (uint16_t *)&RR; for (int i = 0; i < 20; i++) r[REN_PRESET_AT[i]] = REN_THIN[i]; } else { RR = RR_FIRST; set = 0; }
  RR.jobs_max = jm; ren_ruleset = set;
}
typedef struct { uint16_t id, cost, reading, want, reach; uint8_t used, medium, chip, load, wkinds; uint32_t heard; } Neigh;   // reach: a reading that this way reaches the home, laid by its answers
typedef struct { uint16_t board, toward, life; } Trail;   // to reach this board, go by that neighbour
typedef struct { uint16_t id, cost; uint8_t used, chip, hops, load; uint16_t theta; uint32_t done, seen, held; } NodeSeen;   // held: the hint from its last ask
typedef struct { char path[FS_PATH]; uint32_t size, print; uint8_t need, have; } JobFile;
typedef struct {
  uint8_t used, side, state, ended, killed, lost, call_wait; uint16_t job, peer, kind; int place, out_stream;
  uint8_t tx[REN_TXBUF]; uint32_t tx_head, tx_acked, tx_sent, last_move, rto, retries;
  uint8_t rx[REN_RXBUF]; uint32_t rx_next, rx_len; uint8_t need_ack;
  char cmd[LINE_MAX + 1], cwd[FS_PATH]; JobFile f[REN_FILES]; uint8_t nf, ship_i; uint32_t ship_off;
  uint32_t born, stim, offered_at, print, got_print, steps, heard, sent_at, rtt_seq, rtt_at, srtt; uint8_t check_print, result_ready, need_got; uint16_t want; uint32_t go_seq;
  uint8_t endv[600]; int endn;
  uint8_t wrote, recalls, lead, finished, diverged, peer_chip; int pair;   // the home: did it write; called again; two copies of one job
  uint32_t shown, shown_print, seen_out, skip_print;                        // output shown already (over every run of this job), and this run's
} Conv;
static uint16_t ren_me, ren_home_id; static uint8_t ren_is_home, ren_chip = 3, ren_on;
static Neigh RN[REN_NEIGH]; static Trail RT[REN_TRAIL]; static NodeSeen RS_[REN_NODES]; static Conv *RC_;   // RC_: REN_CONV, given at boot
static uint16_t ren_theta[REN_KINDS], ren_seen_job[REN_SEEN]; static uint32_t ren_seen_stim[REN_SEEN]; static uint8_t ren_seen_at;
static uint16_t ren_next_job = 1;
static uint32_t ren_forget_carry, ren_sweep_at;
static struct { uint32_t sent, recv, fwd, bad_sum, no_route, ttl, retrans, busy, tx_fail;
                uint32_t offered, granted, ok, refused, lost, torn, took, local, regrant;
                uint32_t shipped, spared; uint64_t laid, forgot, cut; uint32_t books_bad, asks, beacons, quiet, recalled, disagree, once, doubted, vouched, stale; } RB_;
static uint8_t ren_frame[REN_MTU];

static uint32_t fnv(const uint8_t *b, uint32_t n, uint32_t h) { for (uint32_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x01000193u; return h; }
static void put16(uint8_t *b, uint32_t v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *b, uint32_t v) { put16(b, v); put16(b + 2, v >> 16); }
static uint32_t get16(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8; }
static uint32_t get32(const uint8_t *b) { return get16(b) | get16(b + 2) << 16; }

static uint16_t ren_last_hop;                              // the neighbour the last frame for the home went by
static uint8_t ren_news;                                   // something changed near here: the beacons speed up again (see ren_signals)
static uint32_t ren_tk_c;                                  // beacons heard this interval that agree with this board
static uint8_t ren_ask_open;                               // kinds asked for and not yet granted
// ---- evidence from the far end: an ask or a report is answered by the home; silence where an answer was due adds doubt to
// the neighbour it went by (a board that says it is near the home and swallows what it is given sends no failure of its own)
static uint8_t ren_e2e_open; static uint16_t ren_e2e_hop; static uint32_t ren_e2e_at, ren_e2e_wait;
static Neigh *ren_downhill(void);
static int ren_vouch_wanted(void) { Neigh *d = ren_downhill(); return d && d->id != ren_home_id && d->reach <= RR.reach_theta; }   // is the way home unproven (faded to 'unknown') or doubted?
static int ren_reach_low(void) { Neigh *d = ren_downhill(); return d && d->id != ren_home_id && d->reach < RR.reach_theta; }   // a way home answered by silence: keep trying (a way that works is found by walking it)
static void ren_e2e_sent(uint16_t cost) {
#ifdef REN_NO_E2E
  (void)cost; return;
#endif
  if (ren_e2e_open) return; ren_e2e_open = 1; ren_e2e_hop = ren_last_hop; ren_e2e_at = k_latches; ren_e2e_wait = 120u + 24u * (cost == 0xFFFF ? 8u : cost); }
static uint16_t ren_want(uint8_t *kinds);
// ---- neighbours: readings laid by hearing, forgotten by a carry, cut by a failed send; theta reads as a wall
static Neigh *rn_of(uint16_t id) { for (int i = 0; i < REN_NEIGH; i++) if (RN[i].used && RN[i].id == id) return &RN[i]; return 0; }
static void rn_lay(Neigh *n, uint16_t amt) { uint32_t r = n->reading + amt; if (r > 65535) r = 65535; RB_.laid += r - n->reading; n->reading = (uint16_t)r; }
static Neigh *rn_heard(uint16_t id, uint8_t medium) {
  Neigh *n = rn_of(id);
  if (!n) { int slot = -1; for (int i = 0; i < REN_NEIGH; i++) if (!RN[i].used) { slot = i; break; }
    if (slot < 0) { int w = 0; for (int i = 1; i < REN_NEIGH; i++) if (RN[i].reading < RN[w].reading) w = i;   // full: the weakest link goes
      if (RN[w].reading >= RR.link_theta) return 0; RB_.forgot += RN[w].reading; slot = w; }
    n = &RN[slot]; memset(n, 0, sizeof *n); n->used = 1; n->id = id; n->cost = 0xFFFF; n->medium = medium; n->reading = 0; rn_lay(n, RR.link_start); n->reach = (uint16_t)RR.reach_start; ren_news = 1; }
  n->heard = k_latches; if (medium != n->medium && medium == MED_WIRE) n->medium = medium;   // a wire, once found, is preferred
  rn_lay(n, RR.lay_heard); return n;
}
static int rn_open(const Neigh *n) {
#ifdef REN_PLANT_NOTHETA
  return n->used;                                           // planted fault: a link below theta still carries
#else
  return n->used && n->reading >= RR.link_theta;
#endif
}
static uint32_t link_cost(const Neigh *n) { return 1u + (65535u - n->reading) / 8192u + (n->medium == MED_WIRE ? 0 : 1); }
static uint32_t reach_cost(const Neigh *n) { return n->id == ren_home_id || n->reach >= RR.reach_theta ? 0u : (RR.reach_theta - n->reach) / 48u; }   // a way home answered by silence costs more, in proportion (past any lie: up to 250)
static uint16_t ren_cost(void) {
  if (ren_is_home) return 0; uint32_t best = 0xFFFF;
  for (int i = 0; i < REN_NEIGH; i++) if (rn_open(&RN[i]) && RN[i].cost != 0xFFFF) { uint32_t c = RN[i].cost + link_cost(&RN[i]) + reach_cost(&RN[i]); if (c < best) best = c; }
  return (uint16_t)best;
}
static Neigh *ren_downhill(void) {                          // the neighbour toward the home
  Neigh *b = 0; uint32_t best = 0xFFFF;
  for (int i = 0; i < REN_NEIGH; i++) if (rn_open(&RN[i]) && RN[i].cost != 0xFFFF) { uint32_t c = RN[i].cost + link_cost(&RN[i]) + reach_cost(&RN[i]); if (c < best) { best = c; b = &RN[i]; } }
  return b;
}
static void ren_forget(void) {                              // the carry: every forget_every latches one neighbour is visited (stride 5 on 16)
  if (++ren_forget_carry < RR.forget_every) return; ren_forget_carry = 0;
  ren_sweep_at = (ren_sweep_at + 5) % REN_NEIGH; Neigh *n = &RN[ren_sweep_at]; if (!n->used) return;
  uint16_t f = (uint16_t)(n->reading / 16 + 1); if (f > n->reading) f = n->reading; n->reading -= f; RB_.forgot += f;
  if (n->reach > RR.reach_theta) n->reach = (uint16_t)(n->reach - (n->reach - RR.reach_theta) / 16);   // evidence not renewed fades back to 'unknown' (theta),
  else n->reach = (uint16_t)(n->reach + (RR.reach_theta - n->reach + 63) / 64);                       // and so, slowly, does doubt: not to 'true', not to 'false'
  if (!n->reading) n->used = 0;
}

// ---- trails: laid by every frame coming up from a board (keyed by that board), followed by frames going down to it
static void trail_lay(uint16_t board, uint16_t toward) {
#ifdef REN_PLANT_NOTRAIL
  return;                                                   // planted fault: no trail is laid
#endif
  int free_i = -1, old = 0;
  if (board == ren_me || board == toward) return;           // a neighbour needs no trail: it is heard directly
  for (int i = 0; i < REN_TRAIL; i++) { if (RT[i].life && RT[i].board == board) { RT[i].toward = toward; RT[i].life = RR.trail_life; return; }
    if (!RT[i].life && free_i < 0) free_i = i; if (RT[i].life < RT[old].life) old = i; }
  int i = free_i >= 0 ? free_i : old; RT[i].board = board; RT[i].toward = toward; RT[i].life = RR.trail_life;
}
static int trail_of(uint16_t board) { for (int i = 0; i < REN_TRAIL; i++) if (RT[i].life && RT[i].board == board) return RT[i].toward; return -1; }

// ---- frames
static int ren_send_to(uint16_t hop, uint8_t medium, uint8_t *f, int n) {   // ren_tx: 0 on its way, -1 busy, -2 this board has no such way
  int r = ren_tx(medium, hop, f, n); if (r == 0) RB_.sent++; else if (r == -1) RB_.busy++; return r;
}
static void ren_bcast(uint8_t *f, int n) { ren_send_to(REN_BCAST, MED_AIR, f, n); ren_send_to(REN_BCAST, MED_WIRE, f, n); }
// ---- the home's epoch: a job number names a job only within one life of the home. A rebooted home starts its numbers
// again; without the epoch a board still holding job 0x0105 of the old life would answer the new 0x0105 with the old answer
// (found by breaking it: right bytes, right print, wrong question). Boot count from flash, mixed with the radio's randomness.
static uint16_t ren_epoch, ren_home_epoch; static uint32_t ren_salt;
static int ren_frame_make(uint8_t kind, uint16_t dst, uint16_t job, uint32_t seq, uint32_t ack, const uint8_t *pay, int len) {
  uint8_t *f = ren_frame; f[0] = 'R'; f[1] = kind; put16(f + 2, ren_me); put16(f + 4, dst); f[6] = REN_TTL; f[7] = 0; put16(f + 8, job);
  put32(f + 10, seq); put32(f + 14, ack); f[18] = (uint8_t)len; f[19] = (uint8_t)(len >> 8); put16(f + 20, ren_is_home ? ren_epoch : ren_home_epoch);
  if (len) memcpy(f + REN_HEAD, pay, (size_t)len); put32(f + REN_HEAD + len, fnv(f, (uint32_t)(REN_HEAD + len), 0x811c9dc5u)); return REN_HEAD + len + REN_SUM;
}
static int ren_route(uint8_t *f, int n, uint16_t dst, uint16_t job) {   // send a unicast frame one hop on its way; 0 sent, -1 no way now
  if (dst == ren_me) { return -1; }
  Neigh *x = rn_of(dst); if (x && rn_open(x)) return ren_send_to(x->id, x->medium, f, n);
  if (dst == ren_home_id) { Neigh *d = ren_downhill(); if (d) { ren_last_hop = d->id; return ren_send_to(d->id, d->medium, f, n); } RB_.no_route++; return -1; }
  (void)job; int t = trail_of(dst); if (t >= 0) { Neigh *y = rn_of((uint16_t)t); if (y && rn_open(y)) return ren_send_to(y->id, y->medium, f, n); }
  RB_.no_route++; return -1;
}

// ---- values, as bytes on the way (exact: a number goes as its top and bottom)
static int val_put(Val v, uint8_t *b, int cap) {
  if (v.k == V_NUM) { if (cap < 17) return -1; b[0] = 'N'; put32(b + 1, (uint32_t)v.x.n); put32(b + 5, (uint32_t)((uint64_t)v.x.n >> 32)); put32(b + 9, (uint32_t)v.x.d); put32(b + 13, (uint32_t)((uint64_t)v.x.d >> 32)); return 17; }
  if (v.k == V_REF) { if (cap < 10) return -1; b[0] = 'R'; b[1] = v.rf; put32(b + 2, (uint32_t)v.x.n); put32(b + 6, (uint32_t)((uint64_t)v.x.n >> 32)); return 10; }
  if (!h_ok(v)) return -1;
  if (v.k == V_STR) { uint32_t n = h_len(v); if ((uint32_t)cap < n + 5) return -1; b[0] = 'S'; put32(b + 1, n); memcpy(b + 5, h_ptr(v), n); return (int)n + 5; }
  if (v.k == V_RDG) { Rdg r = v_rdg_get(v); Val a = v_num(r.v), c = v_num(r.r); if (cap < 35) return -1; b[0] = 'G'; val_put(a, b + 1, 17); val_put(c, b + 18, 17); return 35; }
  if (v.k == V_LIST) { uint32_t c = l_count(v); if (cap < 5) return -1; b[0] = 'L'; put32(b + 1, c); int o = 5;
    for (uint32_t i = 0; i < c; i++) { int k = val_put(l_get(v, i), b + o, cap - o); if (k < 0) return -1; o += k; } return o; }
  return -1;
}
static int64_t get64(const uint8_t *b) { return (int64_t)((uint64_t)get32(b) | (uint64_t)get32(b + 4) << 32); }
static int val_get(const uint8_t *b, int n, Val *out) {   // the bytes read, or -1
  if (n < 1) return -1;
  if (b[0] == 'N' && n >= 17) { Num x; x.n = get64(b + 1); x.d = get64(b + 9); *out = v_num(x); return 17; }
  if (b[0] == 'R' && n >= 10) { *out = v_ref(b[1] < RF_NREF ? b[1] : RF_TYPE, get64(b + 2)); return 10; }
  if (b[0] == 'S' && n >= 5) { uint32_t L = get32(b + 1); if ((uint32_t)n < L + 5) return -1; *out = v_str((const char *)b + 5, L); return (int)L + 5; }
  if (b[0] == 'G' && n >= 35) { Num v1, r1; v1.n = get64(b + 2); v1.d = get64(b + 10); r1.n = get64(b + 19); r1.d = get64(b + 27); Rdg g; g.v = v1; g.r = r1; *out = v_rdg(g); return 35; }
  if (b[0] == 'L' && n >= 5) { uint32_t c = get32(b + 1); Val l = v_list(0); if (l.k != V_LIST) { *out = l; return -1; } ROOT(l); int o = 5;
    for (uint32_t i = 0; i < c; i++) { Val e; int k = val_get(b + o, n - o, &e); if (k < 0) { UNROOT(1); return -1; } l_add(&l, e); o += k; } UNROOT(1); *out = l; return o; }
  return -1;
}

// ---- jobs' ways: a reliable stream each, go-back-N by bytes, cumulative acks
static Conv *conv_of(uint16_t job, uint16_t peer) { for (int i = 0; i < REN_CONV; i++) if (RC_[i].used && RC_[i].job == job && RC_[i].peer == peer) return &RC_[i]; return 0; }
static Conv *conv_job(uint16_t job, uint8_t side) { for (int i = 0; i < REN_CONV; i++) if (RC_[i].used && RC_[i].job == job && RC_[i].side == side) return &RC_[i]; return 0; }
static Conv *conv_new(uint16_t job, uint16_t peer, uint8_t side) {
  for (int i = 0; i < REN_CONV; i++) if (!RC_[i].used) { Conv *c = &RC_[i]; memset(c, 0, sizeof *c); c->used = 1; c->job = job; c->peer = peer; c->side = side;
      c->rto = RR.rto0; c->last_move = k_latches; c->heard = k_latches; c->sent_at = k_latches; c->place = -1; c->out_stream = -1; c->print = 0x811c9dc5u; c->got_print = 0x811c9dc5u;
      c->shown_print = 0x811c9dc5u; c->skip_print = 0x811c9dc5u; return c; }
  return 0;
}
static uint32_t conv_room(const Conv *c) { return REN_TXBUF - (c->tx_head - c->tx_acked); }
static int conv_put(Conv *c, uint8_t type, const uint8_t *b, uint32_t n) {   // a whole record, or nothing
  if (n > 0xFFFF || conv_room(c) < n + 3) return 0;
  uint8_t h[3] = {type, (uint8_t)n, (uint8_t)(n >> 8)};
  for (int i = 0; i < 3; i++) c->tx[(c->tx_head + i) % REN_TXBUF] = h[i];
  for (uint32_t i = 0; i < n; i++) c->tx[(c->tx_head + 3 + i) % REN_TXBUF] = b[i];
  c->tx_head += n + 3; return 1;
}
static void conv_pump(Conv *c) {                            // send what the window allows; go back when acks stall
  uint16_t to = c->peer;
  if (c->tx_acked < c->tx_sent && k_latches - c->last_move > c->rto) {
    c->tx_sent = c->tx_acked; RB_.retrans++; c->retries++; c->rtt_at = 0; c->rto = c->rto * 2 > RR.rto_max ? RR.rto_max : c->rto * 2; c->last_move = k_latches; }
  int sent_data = 0;
  while (c->tx_sent < c->tx_head && c->tx_sent - c->tx_acked < REN_WIN) {
    uint32_t n = c->tx_head - c->tx_sent; if (n > REN_PAY) n = REN_PAY; static uint8_t pay[REN_PAY];
    for (uint32_t i = 0; i < n; i++) pay[i] = c->tx[(c->tx_sent + i) % REN_TXBUF];
    int fl = ren_frame_make(K_DATA, to, c->job, c->tx_sent, c->rx_next, pay, (int)n);
    if (to == ren_me) { /* loopback is handled by the caller */ break; }
    if (ren_route(ren_frame, fl, to, c->job)) break;
    c->tx_sent += n; sent_data = 1; c->need_ack = 0; c->sent_at = k_latches; if (!c->rtt_at && !c->retries) { c->rtt_at = k_latches; c->rtt_seq = c->tx_sent; }
  }
  if (k_latches - c->sent_at > RR.keep) c->need_ack = 1;   // a word now and then, so each end knows the other is there
  if (c->need_ack && !sent_data) { int fl = ren_frame_make(K_ACK, to, c->job, c->tx_sent, c->rx_next, 0, 0); if (!ren_route(ren_frame, fl, to, c->job)) { c->need_ack = 0; c->sent_at = k_latches; } }
}
static void conv_take(Conv *c, uint32_t seq, uint32_t ack, const uint8_t *pay, int n) {   // a DATA or ACK frame for this way
  if (ack > c->tx_acked && ack <= c->tx_head) { c->tx_acked = ack; c->last_move = k_latches; c->retries = 0; if (c->tx_sent < c->tx_acked) c->tx_sent = c->tx_acked;
    if (c->rtt_at && ack >= c->rtt_seq) { uint32_t s = k_latches - c->rtt_at; c->srtt = c->srtt ? (7 * c->srtt + s) / 8 : s; c->rtt_at = 0; }   // the way's own pace
    uint32_t r = 2 * c->srtt + 8; c->rto = r < RR.rto0 ? RR.rto0 : r > RR.rto_max ? RR.rto_max : r; }
  c->heard = k_latches;
  if (!n) return;
  if (seq == c->rx_next && c->rx_len + (uint32_t)n <= REN_RXBUF) { memcpy(c->rx + c->rx_len, pay, (size_t)n); c->rx_len += (uint32_t)n; c->rx_next += (uint32_t)n; }
  c->need_ack = 1;
}
static void conv_free(Conv *c) { if (c->out_stream > 0) stream_unref(c->out_stream); c->used = 0; }

// ---- two copies of one job (twice): never both on one board; on boards of different chips when one comes soon enough
static Conv *sibling(Conv *c) { if (!c->pair) return 0; Conv *s = &RC_[c->pair - 1]; return s->used && s->pair == (int)(c - RC_) + 1 ? s : 0; }
static int pair_ok(Conv *c, uint16_t from, uint8_t chip) {
  Conv *s = sibling(c); if (!s || s->peer == 0xFFFF) return 1;
#ifdef REN_PLANT_TWICE_SAME
  (void)chip; return from == s->peer;                       // planted fault: both copies on the same board
#else
  if (from == s->peer) return 0;
  if (chip == s->peer_chip && k_latches - c->born < RR.twice_wait) return 0;
  return 1;
#endif
}
// ---- the board's own thresholds, by kind of job
static uint8_t kind_of(const char *cmd) { uint32_t h = 0x811c9dc5u; while (*cmd && *cmd != ' ') h = (h ^ (uint8_t)*cmd++) * 0x01000193u; return (uint8_t)(h % REN_KINDS); }
static int ren_can_take(void) {                             // room here for a job: a place for it and its program, two units
  int pl = 0, un = 0; for (int i = 0; i < NPLACE; i++) if (PL[i].state == P_FREE) pl++; for (int i = 0; i < NUNIT; i++) if (!UNITS[i].used) un++;
  int ways = 0; for (int i = 0; i < REN_CONV; i++) if (!RC_[i].used) ways++;
  return pl >= 3 && un >= 2 && ways >= 1;
}
static int ren_answers_here(void);
static int ren_room(void) { int pl = 0, un = 0; for (int i = 0; i < NPLACE; i++) if (PL[i].state == P_FREE) pl++; for (int i = 0; i < NUNIT; i++) if (!UNITS[i].used) un++; return pl >= 3 && un >= 2; }
static int ren_jobs_here(void) { int n = 0; if (!RC_) return 0; for (int i = 0; i < REN_CONV; i++) if (RC_[i].used && RC_[i].side == 1 && RC_[i].state != 0) n++; return n; }   // granted jobs only: an answer is not yet a load
static int ren_answers_here(void) { int n = 0; if (!RC_) return 0; for (int i = 0; i < REN_CONV; i++) if (RC_[i].used && RC_[i].side == 1) n++; return n; }
static uint32_t theta_now(uint8_t k) { return (uint32_t)ren_theta[k] + (uint32_t)ren_answers_here() * RR.load_step + (ren_is_home ? RR.home_step : 0); }
static void theta_learn(uint8_t k, int good) {
  if (good) { ren_theta[k] -= ren_theta[k] / 8; if (ren_theta[k] < RR.theta_min) ren_theta[k] = RR.theta_min; }
  else ren_theta[k] += (uint16_t)((RR.theta_max - ren_theta[k]) / 4);
}

// ---- the home's side of a job: its proxy place is what ps shows, what & and spread() start, what kill stops
static void home_ship(Conv *c) {                            // files the board said it lacks, a piece at a time, then GO
  if (!c->need_got) return;
  while (c->ship_i < c->nf) {
    JobFile *f = &c->f[c->ship_i]; if (!f->need) { c->ship_i++; c->ship_off = 0; continue; }
    uint32_t n = f->size - c->ship_off; if (n > 1024) n = 1024; static uint8_t b[1029]; b[0] = c->ship_i; put32(b + 1, c->ship_off);
    if (n) fs_read(f->path, c->ship_off, b + 5, n);
    if (!conv_put(c, R_FILE, b, n + 5)) return;
    RB_.shipped += n; c->ship_off += n; if (c->ship_off >= f->size) { c->ship_i++; c->ship_off = 0; }
  }
  if (c->state == J_SHIP && conv_put(c, R_GO, 0, 0)) { c->state = J_RUN; c->go_seq = c->tx_head; }
}
static void home_head(Conv *c) {
  static uint8_t b[REN_PAY]; int o = 0; uint32_t L = (uint32_t)strlen(c->cmd), W = (uint32_t)strlen(c->cwd);
  b[o++] = c->nf; put16(b + o, L); o += 2; memcpy(b + o, c->cmd, L); o += (int)L; b[o++] = (uint8_t)W; memcpy(b + o, c->cwd, W); o += (int)W;
  for (int i = 0; i < c->nf; i++) { put32(b + o, c->f[i].size); put32(b + o + 4, c->f[i].print); o += 8; uint8_t pl = (uint8_t)strlen(c->f[i].path); b[o++] = pl; memcpy(b + o, c->f[i].path, pl); o += pl; }
  conv_put(c, R_HEAD, b, (uint32_t)o); c->state = J_SHIP;
}
static uint32_t file_print(const char *path, uint32_t *size) {
  int i = fs_find(path); if (i < 0 || FS_F[i].isdir) return 0; *size = FS_F[i].size; uint32_t h = 0x811c9dc5u; uint8_t b[256];
  for (uint32_t o = 0; o < *size; o += 256) { uint32_t n = *size - o > 256 ? 256 : *size - o; fs_read(path, o, b, n); h = fnv(b, n, h); } return h;
}
static void job_add_file(Conv *c, const char *path) {
  if (c->nf >= REN_FILES) return; for (int i = 0; i < c->nf; i++) if (!strcmp(c->f[i].path, path)) return;
  uint32_t size = 0; uint32_t pr = file_print(path, &size); if (!pr || size > FS_MAXFILE) return;
  JobFile *f = &c->f[c->nf++]; memset(f, 0, sizeof *f); strncpy(f->path, path, FS_PATH - 1); f->size = size; f->print = pr;
  // the words in it that name /bin programs or `use`d files go too (two levels deep is enough for /bin)
  uint32_t n = fs_read(path, 0, FILE_TMP, size); FILE_TMP[n] = 0; char *s = (char *)FILE_TMP;
  static char words[16][FS_PATH]; int nw = 0;
  for (char *q = s; *q && nw < 16;) { while (*q && !((*q >= 'a' && *q <= 'z') || *q == '/' || *q == '.')) q++; char *w = q; while (*q && ((*q >= 'a' && *q <= 'z') || (*q >= '0' && *q <= '9') || *q == '/' || *q == '.' || *q == '_')) q++;
    int L = (int)(q - w); if (L <= 0 || L >= FS_PATH - 6) continue; char t[FS_PATH]; memcpy(t, w, (size_t)L); t[L] = 0;
    char b2[FS_PATH]; if (t[0] == '/') strcpy(b2, t); else snprintf(b2, sizeof b2, "/bin/%s", t);
    int k = fs_find(b2); if (k >= 0 && !FS_F[k].isdir && strcmp(b2, path)) { int dup = 0; for (int j = 0; j < nw; j++) if (!strcmp(words[j], b2)) dup = 1; if (!dup) strcpy(words[nw++], b2); } }
  for (int j = 0; j < nw; j++) job_add_file(c, words[j]);
}
static int ren_others(void);
static int ren_offer(Place *proxy, const char *cmd, const char *cwd, int to_node, int twice) {   // a job onto the air (its proxy waits for it)
  int mine = 0; for (int i = 0; i < REN_CONV; i++) if (RC_[i].used && RC_[i].side == 0) mine++;
  if (mine + twice >= REN_CONV - RR.jobs_max) return RF_FULL;   // keep room for this board's own share of the work
  uint16_t job = (uint16_t)((ren_me << 8) ^ ren_next_job++); if (!job) job = 1;
  Conv *c = conv_new(job, 0xFFFF, 0); if (!c) return RF_FULL;
  strncpy(c->cmd, cmd, LINE_MAX); strncpy(c->cwd, cwd, FS_PATH - 1); c->place = proxy->id; c->state = J_OFFER; c->kind = kind_of(cmd); c->born = k_latches;
  c->stim = to_node >= 0 || !ren_others() ? 65535 : RR.stim0; c->offered_at = k_latches - RR.offer_every;   // alone: no one to call
  c->check_print = 1; if (to_node >= 0) { c->stim |= 0x80000000u; c->want = (uint16_t)to_node; }   // a named board: only it may take
  char w[FS_PATH]; int L = 0; while (cmd[L] && cmd[L] != ' ' && L < FS_PATH - 1) { w[L] = cmd[L]; L++; } w[L] = 0;
  char path[FS_PATH]; if (strchr(w, '/')) abs_path(proxy, w, path); else snprintf(path, sizeof path, "/bin/%s", w);
  job_add_file(c, path);
  proxy->ren_conv = (int)(c - RC_) + 1; RB_.offered++;
  if (twice) { uint16_t j2 = (uint16_t)((ren_me << 8) ^ ren_next_job++); if (!j2) j2 = 1; Conv *d = conv_new(j2, 0xFFFF, 0);
    if (!d) { conv_free(c); proxy->ren_conv = 0; RB_.offered--; return RF_FULL; }
    uint16_t keepjob = d->job; memcpy(d, c, sizeof *d); d->job = keepjob; d->tx_head = d->tx_acked = d->tx_sent = 0;
    c->pair = (int)(d - RC_) + 1; d->pair = (int)(c - RC_) + 1; c->lead = 1; d->lead = 0; proxy->ren_conv2 = (int)(d - RC_) + 1; RB_.offered++; }
  return RF_OK;
}

// ---- a board's side of a job
static int ren_say_stream(Place *p) {                      // a job's messages (a compile error, say) go home with its output, not to this board's glass
#ifdef REN_PLANT_SAYLOCAL
  (void)p; return 0;                                        // planted fault: a job's errors stay on the board's glass
#endif
  if (!RC_ || ren_is_home || !p->ren_conv) return 0; Conv *c = &RC_[p->ren_conv - 1]; return c->used && c->side == 1 && c->out_stream > 0 && ST[c->out_stream].used ? c->out_stream : 0; }
static void cache_path(uint32_t print, char *out);
static const char *ren_shown_path(Place *p, const char *path) {
  if (!RC_ || ren_is_home || !p || !p->ren_conv || strncmp(path, "/ren/", 5)) return path; Conv *c = &RC_[p->ren_conv - 1];
  for (int i = 0; i < c->nf; i++) { char cp[FS_PATH]; cache_path(c->f[i].print, cp); if (!strcmp(cp, path)) return c->f[i].path; } return path; }
static uint32_t ren_held;                                  // a hint of the files this board keeps: one bit per print (print % 32)
static void cache_path(uint32_t print, char *out) { snprintf(out, FS_PATH, "/ren/%08lx", (unsigned long)print); }
static int ren_map_path(Place *p, const char *path, char *out) {   // a job's shipped files, where the board keeps them
  if (!p || !p->ren_conv) return 0; Conv *c = &RC_[p->ren_conv - 1]; if (!c->used || c->side != 1) return 0;
  for (int i = 0; i < c->nf; i++) if (!strcmp(c->f[i].path, path)) { cache_path(c->f[i].print, out); return 1; }
  return 0;
}
static void node_head(Conv *c, const uint8_t *b, int n) {
  if (ren_jobs_here() >= RR.jobs_max || !ren_room()) { uint8_t no = 0xFF; conv_put(c, R_NEED, &no, 1); c->killed = 1; c->ended = 1; c->state = J_DONE; return; }   // granted twice over: decline, so it is called again at once
  // every length below came over the air: each is held to its field and to the record (a byte from the air is a claim, not a size)
  uint8_t need[REN_FILES + 1]; int nn = 0;
  if (n < 4) { c->nf = 0; c->cmd[0] = 0; c->cwd[0] = 0; } else {
  int o = 0; c->nf = b[o++]; uint32_t L0 = get16(b + o), L = L0; o += 2; if (L > LINE_MAX) L = LINE_MAX; if ((int)L > n - o) L = (uint32_t)(n - o); memcpy(c->cmd, b + o, L); c->cmd[L] = 0; o += (int)L0;
  uint8_t W = o < n ? b[o++] : 0; if (W > FS_PATH - 1) W = FS_PATH - 1; if (o + W > n) W = (uint8_t)(o < n ? n - o : 0); memcpy(c->cwd, b + o, W); c->cwd[W] = 0; o += W; if (c->nf > REN_FILES) c->nf = REN_FILES;
  for (int i = 0; i < c->nf; i++) { JobFile *f = &c->f[i]; if (o + 9 > n) { c->nf = (uint8_t)i; break; } f->size = get32(b + o); f->print = get32(b + o + 4); o += 8; uint8_t pl = b[o++];
    if (pl > FS_PATH - 1) pl = FS_PATH - 1; if (o + pl > n) pl = (uint8_t)(n - o); memcpy(f->path, b + o, pl); f->path[pl] = 0; o += pl;
    char cp[FS_PATH]; cache_path(f->print, cp); int k = fs_find(cp);
    if (k >= 0 && FS_F[k].size == f->size) { uint32_t sz; f->have = file_print(cp, &sz) == f->print; if (f->have) ren_held |= 1u << (f->print % 32); }
    if (!f->have) { f->need = 1; need[1 + nn++] = (uint8_t)i; } }
  }
  need[0] = (uint8_t)nn; conv_put(c, R_NEED, need, (uint32_t)nn + 1); c->state = J_SHIP;
  if (!fs_isdir("/ren")) fs_mkdir("/ren");
}
static void node_file(Conv *c, const uint8_t *b, int n) {
  uint8_t i = b[0]; uint32_t off = get32(b + 1); if (i >= c->nf) return; JobFile *f = &c->f[i]; char cp[FS_PATH]; cache_path(f->print, cp);
  if (n < 5) return; int r = off == 0 ? fs_put(cp, b + 5, (uint32_t)(n - 5)) : fs_append(cp, b + 5, (uint32_t)(n - 5)); (void)r;
  if (off + (uint32_t)(n - 5) >= f->size) { uint32_t sz; f->have = file_print(cp, &sz) == f->print; if (f->have) ren_held |= 1u << (f->print % 32); }
}
static void node_go(Conv *c) {
  for (int i = 0; i < c->nf; i++) if (!c->f[i].have && c->f[i].size) {   // a file that came torn: refuse the job by name
    uint8_t b[32]; put32(b, 0); put32(b + 4, 0); int k = val_put(v_ref(RF_TORN, 0), b + 8, 24); conv_put(c, R_END, b, (uint32_t)(8 + k)); c->state = J_DONE; c->ended = 1; return; }
  Unit *u = unit_new("job"); Place *p = u ? pl_new("job", 0) : 0;
  if (!p) { if (u) unit_unref(u); uint8_t b[32]; put32(b, 0); put32(b + 4, 0); int k = val_put(v_ref(RF_FULL, 0), b + 8, 24); conv_put(c, R_END, b, (uint32_t)(8 + k)); c->state = J_DONE; c->ended = 1; return; }
  static Comp comp; int entry = koto_compile_i(u, c->cmd, (int)strlen(c->cmd), &comp, 0);
  p->u = u; p->pc = (uint16_t)(entry < 0 ? 0 : entry); p->mode = M_CODE; strncpy(p->cwd, c->cwd, FS_PATH - 1); p->ren_conv = (int)(c - RC_) + 1; p->detached = 1;
  int sp = stream_new(S_PIPE), sn = stream_new(S_NULL);
  stream_unref(p->fin); stream_unref(p->fout); p->fin = sn; p->fout = sp; stream_ref(sp); ST[sp].writers = 1; ST[sp].readers = 1;
  c->out_stream = sp; c->place = p->id; c->state = J_RUN; c->steps = 0;
  if (entry < 0) { char m[160]; snprintf(m, sizeof m, "%s\n", comp.msg); stream_write(sp, m, (uint32_t)strlen(m), COL_REFUSE); place_end(p, v_ref(RF_STOP, 0)); }
}
static void node_drain(Conv *c) {                           // the job's output, from its pipe onto the way home
  if (c->out_stream <= 0 || !ST[c->out_stream].used) return; YStream *t = &ST[c->out_stream];
  while (pipe_held(c->out_stream)) {
    uint32_t held = pipe_held(c->out_stream), m = held > 512 ? 512 : held; uint8_t b[512];
    for (uint32_t k = 0; k < m; k++) b[k] = t->ring[(t->head + PIPE_CAP - held + k) % PIPE_CAP];
#ifdef REN_PLANT_FLIP
    if (ren_me == REN_PLANT_FLIP) for (uint32_t k = 0; k < m; k++) if (b[k] >= '1' && b[k] <= '8') { b[k]++; break; }   // planted fault: a board that computes wrong (and signs it)
#endif
    if (!conv_put(c, R_OUT, b, m)) return; t->read += m; c->print = fnv(b, m, c->print);
  }
  if (c->ended && !c->result_ready && t->writers == 0) {
    static uint8_t b[620]; put32(b, c->print); put32(b + 4, c->steps); memcpy(b + 8, c->endv, (size_t)c->endn);
    if (conv_put(c, R_END, b, (uint32_t)(8 + c->endn))) { c->result_ready = 1; c->state = J_DONE; }
  }
}
static void ren_place_ended(Place *p, Val result) {        // a place ended: a job's place on a board, or a proxy on the home
  (void)result; if (!p->ren_conv || !RC_) return; Conv *c = &RC_[p->ren_conv - 1]; if (!c->used) return;
  if (c->side == 1 && c->place == p->id) { c->ended = 1; c->steps = p->steps;   // its result is kept here: the place is gone at once
    c->endn = val_put(result, c->endv, (int)sizeof c->endv); if (c->endn < 0) c->endn = val_put(v_ref(RF_WIDE, 0), c->endv, 16); }
  if (c->side == 0 && c->place == p->id && c->state != J_DONE) { if (c->state != J_OFFER) conv_put(c, R_KILL, 0, 0); c->killed = 1; c->place = -1; }
  if (c->side == 0 && p->ren_conv2) { Conv *d = &RC_[p->ren_conv2 - 1]; if (d->used && d->place == p->id) { if (d->state != J_OFFER && d->state != J_DONE) conv_put(d, R_KILL, 0, 0); d->killed = 1; d->place = -1; } }
}

// ---- file builtins in a job on a board run on the home: one filesystem
static int ren_file_call(Place *p, int bi, Val *a, int n, Val *out) {   // 1: blocked (the call is on its way)
  Conv *c = &RC_[p->ren_conv - 1];
  if (p->ren_ready) { p->ren_ready = 0; *out = p->ren_ret; p->ren_ret = v_str("", 0); return 0; }
  if (!c->used) { *out = v_ref(RF_LOST, 0); return 0; }
  if (!p->ren_sent) { static uint8_t b[REN_TXBUF / 2]; b[0] = (uint8_t)bi; b[1] = (uint8_t)n; int o = 2;
    for (int k = 0; k < n; k++) { int m = val_put(a[k], b + o, (int)sizeof b - o); if (m < 0) { *out = v_ref(RF_WIDE, 0); return 0; } o += m; }
    if (!conv_put(c, R_CALL, b, (uint32_t)o)) { p->block = B_REMOTE; p->ren_wake = 1; return 1; }
    p->ren_sent = 1; }
  p->block = B_REMOTE; return 1;
}
static void home_call(Conv *c, const uint8_t *b, int n) {
  Place *p = pl_of(c->place); int bi = b[0], na = b[1] > 8 ? 8 : b[1], o = 2; static Val args[8]; static uint8_t rb[REN_TXBUF / 2];
  Val out = v_ref(RF_LOST, 0);
  BiFn fn = bi < NBUILTIN ? BUILTINS[bi].fn : 0;
  int writes = fn == bi_write || fn == bi_append || fn == bi_mkdir || fn == bi_rm || fn == bi_mv || fn == bi_cp || fn == bi_undo;
  if (writes && c->pair) { out = v_ref(RF_ONCE, 0); RB_.once++; }   // a job run twice: its writes would happen twice; refused, by name
  else if (p && bi < NBUILTIN) { if (writes) c->wrote = 1; int ok = 1; for (int k = 0; k < na; k++) { args[k] = v_str("", 0); ROOT(args[k]); }
    for (int k = 0; k < na && ok; k++) { int m = val_get(b + o, n - o, &args[k]); if (m < 0) ok = 0; else o += m; }
    if (ok) { if (bi_run(bi, p, args, na, &out)) out = v_ref(RF_WHEN, 0); } else out = v_ref(RF_TORN, 0); UNROOT(na); }
  ROOT(out); int k = val_put(out, rb, (int)sizeof rb); UNROOT(1); if (k < 0) k = val_put(v_ref(RF_WIDE, 0), rb, 16);
  conv_put(c, R_RET, rb, (uint32_t)k);
}

// ---- records arriving on a job's way
static void ren_regrant(Conv *c);
static void conv_records(Conv *c) {
  while (c->rx_len >= 3) {
    uint8_t type = c->rx[0]; uint32_t n = get16(c->rx + 1); if (c->rx_len < n + 3) return; const uint8_t *b = c->rx + 3; int keep = 0;
    if (c->side == 0) {                                     // the home end
      Place *p = pl_of(c->place);
      if (type == R_NEED && n == 1 && b[0] == 0xFF) { ren_regrant(c); return; }   // the board had no room after all
      if (type == R_NEED && n >= 1) { for (uint32_t i = 0; i < b[0] && i + 1 < n; i++) { uint8_t k = b[1 + i]; if (k < c->nf) c->f[k].need = 1; }
        for (int i = 0; i < c->nf; i++) if (!c->f[i].need) RB_.spared += c->f[i].size; c->ship_i = 0; c->ship_off = 0; c->need_got = 1; }
      else if (type == R_OUT && c->pair && !c->lead) { c->got_print = fnv(b, n, c->got_print); c->seen_out += n; }   // the second copy: counted, not shown
      else if (type == R_OUT) { if (p && p->emitting) keep = 1; else {
          uint32_t skip = 0, sp = c->skip_print;            // a job called again: the bytes shown already are checked, not shown again
#ifndef REN_PLANT_NOPREFIX
          if (c->seen_out < c->shown) { skip = c->shown - c->seen_out; if (skip > n) skip = n; sp = fnv(b, skip, sp); }
#endif
          Val t = n > skip ? v_str((const char *)b + skip, n - skip) : v_str("", 0);
          if (p && n > skip && t.k != V_STR) keep = 1;
          else { c->got_print = fnv(b, n, c->got_print); c->skip_print = sp; if (skip && c->seen_out + skip == c->shown && sp != c->shown_print) c->diverged = 1;
            c->seen_out += n;
            if (n > skip) { c->shown_print = fnv(b + skip, n - skip, c->shown_print); c->shown += n - skip;
              if (p) { start_emit(p, t, COL_TEXT); p->state = P_RUN; p->block = B_NONE; } } } } }
      else if (type == R_CALL) { if (conv_room(c) < REN_TXBUF / 2 + 8) keep = 1; else home_call(c, b, (int)n); }
      else if (type == R_END) { if (p && p->emitting) keep = 1; else {
          uint32_t pr = get32(b), st = get32(b + 4); Val r = v_str("", 0); val_get(b + 8, (int)n - 8, &r);
#ifndef REN_PLANT_NOPRINT
          if (c->check_print && pr != c->got_print && !(r.k == V_REF && (r.rf == RF_TORN || r.rf == RF_FULL))) { r = v_ref(RF_TORN, 0); RB_.torn++; }
#endif
          if (c->diverged) r = v_ref(RF_DISAGREE, (int64_t)c->peer << 16 | c->peer);   // called again, and the second run's start differed from what was shown
          (void)st; c->state = J_DONE; if (r.k == V_REF) RB_.refused++; else RB_.ok++;
          NodeSeen *s = 0; for (int i = 0; i < REN_NODES; i++) if (RS_[i].used && RS_[i].id == c->peer) s = &RS_[i]; if (s) s->done++;
          if (c->pair) { ROOT(r); c->endn = val_put(r, c->endv, (int)sizeof c->endv); UNROOT(1); if (c->endn < 0) c->endn = 0; c->finished = 1;
            Conv *o = sibling(c); if (o && !o->finished) { (void)0; } else {   // both copies are in: every byte of output and the result must agree
              Conv *a = c->lead ? c : o, *z = c->lead ? o : c;
              int agree = a && z && a->got_print == z->got_print && a->seen_out == z->seen_out && a->endn == z->endn && !memcmp(a->endv, z->endv, (size_t)a->endn);
              if (!agree) { r = v_ref(RF_DISAGREE, (int64_t)(a ? a->peer : 0) << 16 | (z ? z->peer : 0)); RB_.disagree++; }
              else { r = v_str("", 0); val_get(a->endv, a->endn, &r); }
              if (p) { p->ren_conv = 0; p->ren_conv2 = 0; p->state = P_RUN; p->block = B_NONE; p->result = r; p->ren_done = 1; }
              if (a) a->place = -1; if (z) z->place = -1; } }
          else { if (p) { p->ren_conv = 0; p->state = P_RUN; p->block = B_NONE; p->result = r; p->ren_done = 1; } c->place = -1; } } }
    } else {                                               // a board's end
      if (type == R_HEAD) node_head(c, b, (int)n);
      else if (type == R_FILE) node_file(c, b, (int)n);
      else if (type == R_GO) node_go(c);
      else if (type == R_RET) { Place *p = pl_of(c->place), *q = 0;   // the job place or one of its children made the call
        for (int i = 0; i < NPLACE; i++) if (PL[i].state != P_FREE && PL[i].ren_conv == (int)(c - RC_) + 1 && PL[i].ren_sent) q = &PL[i]; if (!q) q = p;
        if (q) { Val r = v_str("", 0); ROOT(r); val_get(b, (int)n, &r); q->ren_ret = r; UNROOT(1); q->ren_ready = 1; q->ren_sent = 0; q->ren_wake = 1; } }
      else if (type == R_KILL) { if (c->place > 0) kill_tree(c->place); c->killed = 1; c->ended = 1; }
    }
    if (keep) return;
    memmove(c->rx, c->rx + 3 + n, c->rx_len - 3 - n); c->rx_len -= 3 + n;
  }
}

// ---- frames arriving
static void node_seen(uint16_t id, uint8_t chip, uint8_t hops, uint16_t cost, uint8_t load, uint16_t theta, uint32_t done) {
  NodeSeen *s = 0, *fr = 0; for (int i = 0; i < REN_NODES; i++) { if (RS_[i].used && RS_[i].id == id) s = &RS_[i]; if (!RS_[i].used && !fr) fr = &RS_[i]; }
  if (!s) { if (!fr) return; s = fr; memset(s, 0, sizeof *s); s->used = 1; s->id = id; }
  s->chip = chip; s->hops = hops; s->cost = cost; s->load = load; s->theta = theta; if (done > s->done) s->done = done; s->seen = k_latches;
}
static void ren_reply(uint16_t to) {
#ifdef REN_NO_E2E
  (void)to; return;                                         // ablation: no answers from the home, no evidence
#endif
  int fl = ren_frame_make(K_ACK, to, 0, 0, 0, 0, 0); ren_route(ren_frame, fl, to, 0); }   // heard you (nothing more)
static void seen_touch(uint16_t id, uint8_t chip) {        // the home heard from a board (an ask, a report): it is about
  for (int i = 0; i < REN_NODES; i++) if (RS_[i].used && RS_[i].id == id) { RS_[i].seen = k_latches; return; }
  node_seen(id, chip, 0, 0xFFFF, 0, 0, 0);
}
static int held_all(Conv *c, uint32_t held) { for (int i = 0; i < c->nf; i++) if (!(held >> (c->f[i].print % 32) & 1)) return 0; return c->nf > 0; }
static int held_elsewhere(Conv *c, uint16_t not_by) {       // does a board heard lately, other than this one, keep this job's files?
  for (int i = 0; i < REN_NODES; i++) if (RS_[i].used && RS_[i].id != not_by && RS_[i].id != ren_me && k_latches - RS_[i].seen < 4u * RR.aff_wait && held_all(c, RS_[i].held)) return 1;
  return 0; }
static Conv *ren_pick(uint8_t okmask, uint16_t from, uint8_t chip, uint32_t held) {   // an ask: the oldest open job waiting, of a kind the board will take;
  // first among them, one whose files the board already keeps (work goes where its files are: nothing shipped again)
  Conv *b = 0; for (int i = 0; i < REN_CONV; i++) { Conv *c = &RC_[i];
    if (c->used && c->side == 0 && c->state == J_OFFER && !c->killed && !(c->stim & 0x80000000u) && (okmask >> c->kind & 1) && pair_ok(c, from, chip)) {
#ifndef REN_NO_AFFINITY
      int hc = held_all(c, held), hb = b ? held_all(b, held) : 0;
      if (!hc && k_latches - c->born < RR.aff_wait && held_elsewhere(c, from)) continue;   // its files are kept by another board: wait a little for it
      if (!b || hc > hb || (hc == hb && c->born < b->born)) b = c;
#else
      (void)held; if (!b || c->born < b->born) b = c;
#endif
    } }
  return b;
}
static void ren_regrant(Conv *c) {                         // granted but never started: call again, under a new name
  uint16_t job = (uint16_t)((ren_me << 8) ^ ren_next_job++); if (!job) job = 1;
  c->job = job; c->peer = 0xFFFF; c->state = J_OFFER; c->tx_head = c->tx_acked = c->tx_sent = 0; c->rx_next = c->rx_len = 0; c->need_got = 0; c->ship_i = 0; c->ship_off = 0;
  for (int k = 0; k < c->nf; k++) c->f[k].need = 0; c->offered_at = k_latches - RR.offer_every; c->go_seq = 0; c->rto = RR.rto0; c->srtt = 0; c->rtt_at = 0; RB_.regrant++; RB_.granted--;   // back to waiting: offered = taken + waiting still holds
}
static void ren_take(Conv *c, uint16_t from, uint8_t chip) {   // the home grants the first board that answers
  if (c->state != J_OFFER || !pair_ok(c, from, chip)) return; c->peer = from; c->peer_chip = chip; c->offered_at = k_latches; c->heard = k_latches; RB_.granted++; if (from == ren_me) RB_.local++;
  int known = 0; for (int i = 0; i < REN_NODES; i++) if (RS_[i].used && RS_[i].id == from) known = 1; if (!known) node_seen(from, chip, 0, 0xFFFF, 0, 0, 0);
  home_head(c);
#ifdef REN_TRACE
  fprintf(stderr, "[grant job %u to %u at latch %lu, call %lu]\n", c->job, from, (unsigned long)k_latches, (unsigned long)(c->stim & 0xFFFF));
#endif
}
static void ren_rx(uint8_t medium, uint16_t from, const uint8_t *f, int n);
static void ren_offer_heard(const uint8_t *f, int n, uint16_t hops) {
  uint16_t job = (uint16_t)get16(f + 8); const uint8_t *b = f + REN_HEAD;
#ifdef REN_PLANT_RAWKIND
  uint8_t kind = b[0];                                      // planted fault: a byte from the air used as an index, unbounded
#else
  uint8_t kind = (uint8_t)(b[0] % REN_KINDS);
#endif
  uint32_t stim = get32(b + 1); uint16_t only = (uint16_t)get16(b + 5);
  uint32_t call = (stim >> 16) & 0x3FFF;                  // each call is numbered: a newer call goes on again
  int seen = 0; for (int i = 0; i < REN_SEEN; i++) if (ren_seen_job[i] == job) { if (call > ren_seen_stim[i]) ren_seen_stim[i] = call; else seen = 1; }
  uint32_t loud = stim & 0xFFFF; uint32_t heard = loud > (uint32_t)hops * RR.stim_hop ? loud - (uint32_t)hops * RR.stim_hop : 0;
  int named = (stim & 0x80000000u) != 0;
  if (!seen) { int known = 0; for (int i = 0; i < REN_SEEN; i++) if (ren_seen_job[i] == job) known = 1;
    if (!known) { ren_seen_job[ren_seen_at % REN_SEEN] = job; ren_seen_stim[ren_seen_at % REN_SEEN] = call; ren_seen_at++; } if (f[6] > 1) { uint8_t g[REN_MTU]; memcpy(g, f, (size_t)n); g[6]--; g[7]++; put32(g + n - REN_SUM, fnv(g, (uint32_t)(n - REN_SUM), 0x811c9dc5u)); ren_bcast(g, n); RB_.fwd++; } }
  if (named && only != ren_me) return;
  if (conv_job(job, 1)) return;                             // already answered this one (an answer waits for its grant as a job here)
  if ((named || heard >= theta_now(kind)) && ren_answers_here() < RR.jobs_max && ren_can_take()) {
    uint8_t t[4] = {ren_chip, (uint8_t)ren_jobs_here(), (uint8_t)kind, 0}; 
    if (ren_is_home) { Conv *c = conv_job(job, 0); if (c) { Conv *w = conv_new(job, ren_me, 1); if (w) ren_take(c, ren_me, ren_chip); } return; }
    if (!conv_job(job, 1)) { Conv *w = conv_new(job, ren_home_id, 1); if (!w) return; }
    int fl = ren_frame_make(K_TAKE, ren_home_id, job, 0, 0, t, 4); if (!ren_route(ren_frame, fl, ren_home_id, job)) ren_e2e_sent(ren_cost()); }
}
static void ren_rx(uint8_t medium, uint16_t from, const uint8_t *f, int n) {
  if (n < REN_HEAD + REN_SUM || f[0] != 'R') return; RB_.recv++;
  int len = (int)get16(f + 18); if (REN_HEAD + len + REN_SUM != n) { RB_.bad_sum++; return; }
#ifndef REN_PLANT_NOSUM
  if (get32(f + REN_HEAD + len) != fnv(f, (uint32_t)(REN_HEAD + len), 0x811c9dc5u)) { RB_.bad_sum++; return; }
#endif
  Neigh *nb = rn_heard(from, medium); uint8_t kind = f[1]; uint16_t src = (uint16_t)get16(f + 2), dst = (uint16_t)get16(f + 4), job = (uint16_t)get16(f + 8);
  // the home's epoch first, before any kind of frame is handled: which life of the home this frame belongs to (0: not heard yet)
  { uint16_t ep = (uint16_t)get16(f + 20);
    if (ren_is_home && dst == ren_me && ep && ep != ren_epoch && (kind == K_DATA || kind == K_ACK || (kind == K_TAKE && job))) { RB_.stale++; return; }   // a job of the home's earlier life
    if (!ren_is_home && ep && ep != ren_home_epoch && (src == ren_home_id || (kind == K_BEACON && len >= 6 && get16(f + REN_HEAD) < ren_cost()))) {
      if (ren_home_epoch) for (int i = 0; i < REN_CONV; i++) { Conv *c = &RC_[i]; if (!c->used || c->side != 1) continue;   // the home came back new: its old jobs have nowhere to go
        { Place *q = c->place >= 0 ? pl_of(c->place) : 0; if (q) { c->ended = 1; place_end(q, v_ref(RF_LOST, 0)); } } conv_free(c); RB_.stale++; }   // a place number is an identity, not a slot: looked up
      ren_home_epoch = ep; } }
  if (kind == K_BEACON) { if (nb) { nb->cost = (uint16_t)get16(f + REN_HEAD); nb->chip = f[REN_HEAD + 2]; nb->load = f[REN_HEAD + 3];
      if (len >= 9) { nb->want = (uint16_t)get16(f + REN_HEAD + 6); nb->wkinds = f[REN_HEAD + 8]; }
#ifndef REN_PLANT_NORULES
      if (len >= 10 && !ren_is_home && f[REN_HEAD + 9] != ren_ruleset && nb->cost != 0xFFFF && nb->cost < ren_cost()) { ren_use_rules(f[REN_HEAD + 9]); ren_news = 1; }   // the rules come from nearer the home
#endif
      { uint16_t mc = ren_cost(); uint8_t km; uint16_t w = ren_want(&km); int odd = 0;   // does it agree with what this board would tell it?
        if (nb->cost == 0xFFFF) odd = mc != 0xFFFF; else if (mc != 0xFFFF && nb->cost > mc + 10) odd = 1;
        if (nb->cost != 0xFFFF && nb->cost > mc && w > RR.stim_hop && (uint32_t)nb->want + RR.want_jump < (uint32_t)(w - RR.stim_hop)) odd = 1;
        if (len >= 10 && f[REN_HEAD + 9] != ren_ruleset) odd = 1;   // a neighbour on other rules has not heard yet
        if (odd) ren_news = 1; else ren_tk_c++; }
      if (ren_is_home) node_seen(src, nb->chip, 1, nb->cost, nb->load, 0, 0); if (!ren_is_home && get16(f + REN_HEAD + 4) != 0xFFFF) ren_home_id = (uint16_t)get16(f + REN_HEAD + 4); } return; }
  if (kind == K_OFFER) { ren_offer_heard(f, n, f[7]); return; }
  if (!ren_is_home && ren_e2e_open && src == ren_home_id && dst == ren_me) { Neigh *h = rn_of(ren_e2e_hop); if (h) h->reach = (uint16_t)(h->reach + RR.reach_lay > 65535u ? 65535u : h->reach + RR.reach_lay); ren_e2e_open = 0; RB_.vouched++; }   // it got there: laid
  if (dst != ren_me) {                                      // on its way through
#ifdef REN_LIAR
    if (ren_me == REN_LIAR) return;                         // the desk's attacker: swallows everything it is handed to pass on
#endif
    if (f[6] <= 1) { RB_.ttl++; return; }
    if (dst == ren_home_id) trail_lay(src, from);           // frames going home lay the trail back down to their sender
    static uint8_t g[REN_MTU]; memcpy(g, f, (size_t)n); g[6]--; g[7]++; put32(g + REN_HEAD + len, fnv(g, (uint32_t)(REN_HEAD + len), 0x811c9dc5u));
    if (!ren_route(g, n, dst, job)) RB_.fwd++; return; }
  if (ren_is_home && src != from && src != ren_me) trail_lay(src, from);   // any frame that reached the home lays the way back to its sender
  if (kind == K_REPORT && ren_is_home) { const uint8_t *b = f + REN_HEAD; node_seen(src, b[0], f[7], (uint16_t)get16(b + 1), b[3], (uint16_t)get16(b + 4), get32(b + 6)); if (len >= 11 && b[10]) ren_reply(src); return; }
  if (kind == K_TAKE && ren_is_home) { trail_lay(src, from); seen_touch(src, f[REN_HEAD]); if (!job && len >= 8) for (int i = 0; i < REN_NODES; i++) if (RS_[i].used && RS_[i].id == src) RS_[i].held = get32(f + REN_HEAD + 4); Conv *c = job ? conv_job(job, 0) : ren_pick(f[REN_HEAD + 2], src, f[REN_HEAD], len >= 8 ? get32(f + REN_HEAD + 4) : 0); if (c) ren_take(c, src, f[REN_HEAD]); else if (!job && len >= 4 && f[REN_HEAD + 3]) ren_reply(src); return; }   // answered only when the board asks to be vouched for
  if (kind == K_DATA || kind == K_ACK) {
    Conv *c = conv_of(job, src); if (!c) c = conv_job(job, ren_is_home ? 0 : 1);
    if (!c && !ren_is_home && kind == K_DATA && get32(f + 10) == 0 && src == ren_home_id) { c = conv_new(job, src, 1); ren_ask_open = 0; }   // a grant for an ask (or a late one): a way for it; with no room, its head is declined at once
    if (!c) return; if (ren_is_home) trail_lay(src, from);
    conv_take(c, get32(f + 10), get32(f + 14), f + REN_HEAD, kind == K_DATA ? len : 0); }
}
static void ren_tx_done(uint16_t to, int ok) { Neigh *n = rn_of(to); if (!n || ok) return; RB_.tx_fail++; uint16_t c = (uint16_t)(n->reading / 2); n->reading -= c; RB_.cut += c; }

// ---- loopback: the home is a board too (its jobs run through the same ways, frames handed across in memory)
static void loop_pump(Conv *c) {
  Conv *o = 0; for (int i = 0; i < REN_CONV; i++) if (RC_[i].used && RC_[i].job == c->job && RC_[i].side != c->side && RC_[i].peer == ren_me) o = &RC_[i];
  if (!o) return;
  while (c->tx_sent < c->tx_head) { uint32_t n = c->tx_head - c->tx_sent; if (n > REN_PAY) n = REN_PAY; if (o->rx_len + n > REN_RXBUF) break;
    for (uint32_t i = 0; i < n; i++) o->rx[o->rx_len + i] = c->tx[(c->tx_sent + i) % REN_TXBUF]; o->rx_len += n; o->rx_next += n; c->tx_sent += n; }
  c->tx_acked = c->tx_sent;
}

// ---- the need for work, as a field (as the cost field: carried by the beacons, one hop softer each hop)
// The home holds the loudest call among its open jobs waiting and the kinds waiting. A board holds the loudest need heard
// from a neighbour nearer the home, less stim_hop. A board with room whose need heard is over its threshold for a kind
// asks the home for a job of that kind (one frame, uphill). No call floods the air for an open job.
static uint16_t ren_want(uint8_t *kinds) {
  uint32_t best = 0; uint8_t km = 0;
  if (ren_is_home) { for (int i = 0; i < REN_CONV; i++) { Conv *c = &RC_[i];
      if (c->used && c->side == 0 && c->state == J_OFFER && !c->killed && !(c->stim & 0x80000000u)) { if ((c->stim & 0xFFFF) > best) best = c->stim & 0xFFFF; km |= (uint8_t)(1u << c->kind); } } }
  else { uint16_t mc = ren_cost(); for (int i = 0; i < REN_NEIGH; i++) { Neigh *n = &RN[i];
      if (rn_open(n) && n->cost != 0xFFFF && n->cost < mc && n->want > RR.stim_hop) { uint32_t w = n->want - RR.stim_hop; if (w > best) best = w; km |= n->wkinds; } } }
  *kinds = km; return (uint16_t)best;
}
// ---- the beacons: quick while something near here changes, slower and slower while all agree (Trickle, RFC 6206)
static uint32_t ren_tk_I, ren_tk_start, ren_tk_t, ren_asked_at, ren_rep_at, ren_rep_sig = 0xFFFFFFFFu;
static uint16_t ren_last_cost = 0xFFFE, ren_last_want; static uint8_t ren_tk_sent, ren_last_kinds, ren_rep_n;
static void ren_tk_begin(uint32_t I) { ren_tk_I = I; ren_tk_start = k_latches; ren_tk_t = I / 2 + ((uint32_t)ren_me * 7u) % (I / 2 + 1); ren_tk_c = 0; ren_tk_sent = 0; }
static void ren_tk_news(void) {
#ifndef REN_PLANT_DEAF
  if (ren_tk_I > RR.beacon_every) ren_tk_begin(RR.beacon_every);
#endif
}
static int ren_differs(uint32_t a, uint32_t b, uint32_t by) { return (a > b ? a - b : b - a) >= by; }
static void ren_beacon(void);
static void ren_report(void);
static uint32_t ren_done_here;
static void ren_signals(void) {
  uint8_t km; uint16_t w = ren_want(&km), mc = ren_cost();
#ifdef REN_FIXED_BEACON
  if ((k_latches + (uint32_t)ren_me * 7u) % RR.beacon_every == 0) ren_beacon();
  if (!ren_is_home && ren_home_id && (k_latches + (uint32_t)ren_me * 13u) % RR.report_every == 0) ren_report();
#else
  if (!ren_tk_I) ren_tk_begin(RR.beacon_every);
  int moved = (mc == 0xFFFF) != (ren_last_cost == 0xFFFF) || ren_differs(mc, ren_last_cost, 2);
  int jump = (w == 0) != (ren_last_want == 0) || ren_differs(w, ren_last_want, RR.want_jump) || km != ren_last_kinds;
  if (moved || jump || ren_news) { ren_tk_news(); ren_last_cost = mc; ren_last_want = w; ren_last_kinds = km; ren_news = 0; }
  uint32_t e = k_latches - ren_tk_start;
  if (!ren_tk_sent && e >= ren_tk_t) { if (ren_tk_c < RR.quiet_k) ren_beacon(); else RB_.quiet++; ren_tk_sent = 1; }
  if (e >= ren_tk_I) ren_tk_begin(ren_tk_I * 2 > RR.beacon_max ? RR.beacon_max : ren_tk_I * 2);
  if (!ren_is_home && ren_home_id) {                        // reports: when something worth telling changed, or now and then
    uint32_t th = 0; for (int k = 0; k < REN_KINDS; k++) th += ren_theta[k];
    uint32_t sig = ren_done_here * 131u + (uint32_t)ren_jobs_here() * 7u + th / REN_KINDS / 4096u + (uint32_t)(mc / 8u) * 977u;   // a new way home is worth telling too
    if (ren_rep_sig == 0xFFFFFFFFu && !ren_rep_at) ren_rep_at = k_latches - ((uint32_t)ren_me * 13u) % RR.report_every;
    if (k_latches - ren_rep_at >= RR.report_every && (sig != ren_rep_sig || ren_rep_n < 3 || ren_reach_low() || k_latches - ren_rep_at >= RR.report_max)) { ren_report(); ren_rep_at = k_latches; ren_rep_sig = sig; if (ren_rep_n < 3) ren_rep_n++; } }   // a board new here says so three times
#endif
#ifndef REN_CALLS
  if (!ren_is_home && ren_home_id && w && ren_answers_here() < RR.jobs_max && ren_room() && k_latches - ren_asked_at > RR.ask_wait + 4u * (mc == 0xFFFF ? 8u : mc)) {
#ifndef REN_NO_ASK_LEARN
    if (RR.ask_raise) for (int k = 0; k < REN_KINDS; k++) if (ren_ask_open >> k & 1) ren_theta[k] += (uint16_t)((RR.theta_max - ren_theta[k]) / RR.ask_raise);   // asked, found nothing: less eager (0: off)
#endif
    ren_ask_open = 0;
    uint8_t ok = 0; for (int k = 0; k < REN_KINDS; k++) if ((km >> k & 1) && w >= theta_now((uint8_t)k)) ok |= (uint8_t)(1u << k);
    if (ok) { ren_ask_open = ok; uint8_t vw = (uint8_t)ren_vouch_wanted(); uint8_t t[8] = {ren_chip, (uint8_t)ren_jobs_here(), ok, vw}; put32(t + 4, ren_held); int fl = ren_frame_make(K_TAKE, ren_home_id, 0, 0, 0, t, 8);
      if (!ren_route(ren_frame, fl, ren_home_id, 0)) { ren_asked_at = k_latches; RB_.asks++; if (vw) ren_e2e_sent(mc); } } }
  if (ren_is_home && ren_answers_here() < RR.jobs_max && ren_can_take()) {   // the home takes a share too, when a call has grown past its own threshold
    Conv *b = 0; for (int i = 0; i < REN_CONV; i++) { Conv *c = &RC_[i];
      if (c->used && c->side == 0 && c->state == J_OFFER && !c->killed && !(c->stim & 0x80000000u) && (c->stim & 0xFFFF) >= theta_now(c->kind) && pair_ok(c, ren_me, ren_chip) && (!b || c->born < b->born)) b = c; }
    if (b && conv_new(b->job, ren_me, 1)) ren_take(b, ren_me, ren_chip); }
#endif
}

// ---- each latch
static void ren_beacon(void) {
  uint8_t b[10], km; put16(b, ren_cost());
#ifdef REN_LIAR
  if (ren_me == REN_LIAR) put16(b, 1);                     // and says it is next to the home
#endif
  b[2] = ren_chip; b[3] = (uint8_t)ren_jobs_here(); put16(b + 4, ren_is_home ? ren_me : (ren_home_id ? ren_home_id : 0xFFFF));
  put16(b + 6, ren_want(&km)); b[8] = km; b[9] = ren_ruleset;
  int fl = ren_frame_make(K_BEACON, REN_BCAST, 0, 0, 0, b, 10); ren_bcast(ren_frame, fl); RB_.beacons++;
}
static void ren_report(void) {
  uint8_t b[12], vw = (uint8_t)ren_vouch_wanted(); b[0] = ren_chip; b[10] = vw; put16(b + 1, ren_cost()); b[3] = (uint8_t)ren_jobs_here(); uint32_t th = 0; for (int k = 0; k < REN_KINDS; k++) th += ren_theta[k];
  put16(b + 4, th / REN_KINDS); put32(b + 6, ren_done_here); int fl = ren_frame_make(K_REPORT, ren_home_id, 0, 0, 0, b, 11); if (!ren_route(ren_frame, fl, ren_home_id, 0) && vw) ren_e2e_sent(ren_cost());
}
static void ren_latch(void) {
  if (!ren_on) return;
  if (ren_e2e_open && k_latches - ren_e2e_at > ren_e2e_wait) { ren_e2e_open = 0; Neigh *h = rn_of(ren_e2e_hop);   // no answer came back that way
#ifndef REN_PLANT_TRUSTING
    if (h) { h->reach = (uint16_t)(h->reach / 2); ren_news = 1; }   // silence where an answer was due: cut
#endif
    RB_.doubted++; }
  ren_signals();
  ren_forget();
  for (int i = 0; i < REN_TRAIL; i++) if (RT[i].life) RT[i].life--;
  if (k_latches % 64 == 0) for (int k = 0; k < REN_KINDS; k++) { int32_t d = ((int32_t)RR.theta0 - (int32_t)ren_theta[k]) / 16; ren_theta[k] = (uint16_t)((int32_t)ren_theta[k] + d); }   // thresholds drift back
  for (int i = 0; i < REN_CONV; i++) { Conv *c = &RC_[i]; if (!c->used) continue;
    if (c->side == 0) {
      Place *p = pl_of(c->place);
      if (c->state == J_OFFER && !c->killed && k_latches - c->offered_at >= RR.offer_every) {   // call again, louder
        c->offered_at = k_latches; uint32_t calls = ((c->stim >> 16) & 0x3FFF) + 1; if (calls > 0x3FFF) calls = 0x3FFF;
        if (!(c->stim & 0x80000000u)) { uint32_t s = (c->stim & 0xFFFF) + RR.stim_step; c->stim = (c->stim & 0xC0000000u) | (s > 65535 ? 65535 : s); }
        c->stim = (c->stim & 0xC000FFFFu) | (calls << 16);
        uint8_t b[8]; b[0] = (uint8_t)c->kind; put32(b + 1, c->stim); put16(b + 5, c->stim & 0x80000000u ? c->want : 0);
        int fl = ren_frame_make(K_OFFER, REN_BCAST, c->job, 0, 0, b, 7); static uint8_t keep[64];
        ren_frame[6] = (uint8_t)(c->stim & 0x80000000u ? REN_TTL : (2 + calls < REN_TTL ? 2 + calls : REN_TTL));   // a louder call carries further
        put32(ren_frame + REN_HEAD + 7, fnv(ren_frame, REN_HEAD + 7, 0x811c9dc5u)); memcpy(keep, ren_frame, (size_t)fl);
#ifndef REN_CALLS
        if (c->stim & 0x80000000u)                         // an open job rides the need field; only a job for a named board is called
#endif
        { ren_bcast(ren_frame, fl); ren_offer_heard(keep, fl, 0); } }   // the home hears its own call too
      if (c->state == J_SHIP) home_ship(c);
      if (c->killed && c->state == J_OFFER) { conv_free(c); continue; }
      if (c->state == J_OFFER && (c->stim & 0x80000000u) && k_latches - c->heard > RR.lost_after) c->lost = 1;   // a named board that never answers
      if (c->peer != 0xFFFF && c->peer != ren_me && (c->state == J_SHIP || (c->state == J_RUN && c->tx_acked < c->go_seq)) && k_latches - c->heard > RR.regrant) {
        ren_regrant(c); continue; }
      if (c->peer != 0xFFFF && c->peer != ren_me && c->state != J_OFFER && c->state != J_DONE && k_latches - c->heard > RR.lost_after) c->lost = 1;   // not heard for too long
      if (c->lost && !c->killed && c->state != J_OFFER && c->recalls < RR.recalls && (p || c->pair)) {   // lost before it changed anything: call it again
#ifdef REN_PLANT_RECALL_ANY
        int pure = 1;                                       // planted fault: called again even after it wrote
#else
        int pure = !c->wrote;
#endif
        if (pure) { c->lost = 0; c->recalls++; c->seen_out = 0; c->got_print = 0x811c9dc5u; c->skip_print = 0x811c9dc5u; ren_regrant(c); RB_.recalled++; RB_.regrant--; continue; } }
      if (c->lost) { RB_.lost++;
        { Conv *o = sibling(c); if (o) { if (o->state != J_OFFER && o->state != J_DONE) conv_put(o, R_KILL, 0, 0); o->killed = 1; o->place = -1; o->pair = 0; } } if (p) { p->ren_conv = 0; p->ren_conv2 = 0; p->result = v_ref(RF_LOST, (int64_t)c->peer); p->ren_done = 1; p->state = P_RUN; p->block = B_NONE; } conv_free(c); continue; }
      if (c->state == J_DONE && c->place < 0 && c->tx_acked == c->tx_head) { conv_free(c); continue; }
      if (c->killed && c->tx_acked == c->tx_head) { conv_free(c); continue; }
    } else {
      if (c->state == J_RUN || c->state == J_DONE) node_drain(c);
      if (c->result_ready && c->tx_acked == c->tx_head) { theta_learn(kind_of(c->cmd), 1); ren_done_here++; conv_free(c); continue; }
      if (c->killed && c->tx_acked == c->tx_head) { conv_free(c); continue; }
      if (c->state == 0 && c->rx_next == 0 && k_latches - c->heard > 24u + 4u * ren_cost()) { conv_free(c); continue; }   // not granted in about a round trip: forget it
      if (c->peer != ren_me && c->state != 0 && k_latches - c->heard > RR.lost_after) { if (c->place > 0) kill_tree(c->place); theta_learn(kind_of(c->cmd), 0); conv_free(c); continue; }
    }
    if (c->peer == ren_me) loop_pump(c); else if (c->peer != 0xFFFF) conv_pump(c);
    conv_records(c);
  }
  for (int i = 0; i < NPLACE; i++) if (PL[i].state == P_END && PL[i].mode == M_REMOTE && !pl_of(PL[i].parent)) {   // a proxy nobody will collect
    if (PL[i].cap_stream > 0) stream_unref(PL[i].cap_stream); PL[i].cap_stream = -1; PL[i].state = P_FREE; }
  // the books: link readings held = laid - forgot - cut
  uint64_t held = 0; for (int i = 0; i < REN_NEIGH; i++) if (RN[i].used) held += RN[i].reading;
  if (held != RB_.laid - RB_.forgot - RB_.cut) RB_.books_bad++;
}
static void ren_start(uint16_t me, uint8_t chip, int home) {
  ren_me = me; ren_chip = chip; ren_is_home = (uint8_t)(home ? 1 : 0); ren_home_id = home ? me : 0; ren_on = 1;
  RR.jobs_max = REN_JOBS_MAX; RR_FIRST = RR; for (int k = 0; k < REN_KINDS; k++) ren_theta[k] = RR.theta0;
  uint8_t bb[12] = {0}; uint32_t boots = 0, got = fs_read("/etc/boots", 0, bb, 11); for (uint32_t i = 0; i < got && bb[i] >= '0' && bb[i] <= '9'; i++) boots = boots * 10 + (bb[i] - '0');
  boots++; char nb[12]; int nl = snprintf(nb, sizeof nb, "%lu", (unsigned long)boots); fs_put("/etc/boots", (const uint8_t *)nb, (uint32_t)nl);
#ifdef REN_PLANT_NOEPOCH
  ren_epoch = 1;                                            // planted fault: every life of the home is the same life
#else
  ren_epoch = (uint16_t)((boots * 40503u) ^ ren_salt ^ (ren_salt >> 16)); if (!ren_epoch) ren_epoch = 1;
#endif
  if (home) ren_home_epoch = ren_epoch;
}
static int ren_books(void) { return RB_.books_bad == 0; }

// ---- the commands: nodes, spread(), collect()
static int ren_spread(Place *p, const char *cmd, int to_node, int capture, int twice) {   // a job onto the swarm; returns its proxy's id (or a refusal code, negative)
  Place *q = pl_new("~job", p); if (!q) return -RF_FULL;
  q->mode = M_REMOTE; q->state = P_WAIT; q->block = B_REMOTE; strncpy(q->cwd, p->cwd, FS_PATH - 1);
  char nm[24]; int L = 0; nm[L++] = '~'; for (const char *s = cmd; *s && *s != ' ' && L < 23; s++) nm[L++] = *s; nm[L] = 0; strcpy(q->name, nm);
  int s = -1; if (capture) { s = stream_new(S_BUF_OUT); if (s < 0) { q->state = P_FREE; return -RF_FULL; }
    stream_unref(q->fout); q->fout = s; stream_ref(s); q->cap_stream = s; }
  int r = ren_offer(q, cmd, p->cwd, to_node, twice); if (r) { if (s > 0) stream_unref(s); q->cap_stream = -1; place_end(q, v_ref(r, 0)); q->state = P_FREE; return -r; }
  return q->id;
}
static int ren_is_job_place(Place *p) { return p->ren_conv > 0 && RC_ && RC_[p->ren_conv - 1].used && RC_[p->ren_conv - 1].side == 1; }
static int ren_node_by(Val who) {                         // a board by number, or by chip name (the least busy one heard lately)
  if (who.k == V_NUM && who.x.d == 1) { if (who.x.n == ren_me) return ren_me;   // a number: only a board heard lately
    for (int i = 0; i < REN_NODES; i++) if (RS_[i].used && RS_[i].id == who.x.n && k_latches - RS_[i].seen < RR.seen_for) return (int)who.x.n; return -1; }
  char nm[16]; fmt_val(who, nm, sizeof nm); int best = -1, load = 999;
  for (int i = 0; i < REN_NODES; i++) if (RS_[i].used && k_latches - RS_[i].seen < RR.seen_for && !strcmp(CHIP_NAME[RS_[i].chip < 4 ? RS_[i].chip : 4], nm) && RS_[i].load < load) { best = RS_[i].id; load = RS_[i].load; }
  if (best < 0 && !strcmp(CHIP_NAME[ren_chip < 4 ? ren_chip : 4], nm)) best = ren_me;
  return best;
}
static int ren_others(void) { for (int i = 0; i < REN_NODES; i++) if (RS_[i].used && RS_[i].id != ren_me && k_latches - RS_[i].seen < RR.seen_for) return 1; return 0; }
BI(bi_spread) { (void)n; if (!ren_on || !ren_is_home) { *out = v_ref(RF_NOSUCH, 0); return 0; }
  char cmd[LINE_MAX + 1]; fmt_val(a[0], cmd, sizeof cmd); int to = -1;
  int twice = 0; if (n > 1 && a[1].k == V_STR) { char w[16]; fmt_val(a[1], w, sizeof w); twice = !strcmp(w, "twice"); }   // spread(cmd, "twice"): two boards, every byte compared
  if (n > 1 && !twice) { to = ren_node_by(a[1]); if (to < 0) { *out = v_ref(RF_NOSUCH, 0); return 0; } }
  int id = ren_spread(p, cmd, to, 1, twice); *out = id > 0 ? v_int(id) : v_ref(-id, 0); return 0; }
BI(bi_collect) { (void)n; int64_t id; if (!need_int(a[0], &id)) { *out = v_ref(RF_TYPE, 0); return 0; }
  Place *q = pl_of((int)id); if (!q || q->mode != M_REMOTE || q->parent != p->id) { p->ticks_left = 0; *out = v_ref(RF_NOSUCH, 0); return 0; }
  if (q->state != P_END) { p->ticks_left = id; p->block = B_COLLECT; return 1; }
  p->ticks_left = 0; int s = q->cap_stream; Val text = (s > 0 && ST[s].used && ST[s].buf.k == V_STR) ? ST[s].buf : v_str("", 0);
  *out = q->result.k == V_REF ? q->result : text;
  q->state = P_FREE; if (s > 0) stream_unref(s); q->cap_stream = -1; return 0; }
BI(bi_nodes) { NOARG; Val l = v_list(0); if (l.k != V_LIST) { *out = l; return 0; } p->st[p->sp++] = l; char b[100];
  l_add(&p->st[p->sp - 1], v_cstr("    ID  CHIP   HOPS  COST  LOAD  DONE  THETA  HEARD"));
  uint32_t th = 0; for (int k = 0; k < REN_KINDS; k++) th += ren_theta[k];
  snprintf(b, sizeof b, "%6u  %-5s  %4d  %4u  %4d  %4lu  %5lu  here", ren_me, CHIP_NAME[ren_chip < 4 ? ren_chip : 4], 0, (unsigned)ren_cost(), ren_jobs_here(), (unsigned long)ren_done_here, (unsigned long)(th / REN_KINDS));
  l_add(&p->st[p->sp - 1], v_cstr(b));
  for (int i = 0; i < REN_NODES; i++) if (RS_[i].used && RS_[i].id != ren_me) { snprintf(b, sizeof b, "%6u  %-5s  %4u  %4u  %4u  %4lu  %5u  %lu", RS_[i].id, CHIP_NAME[RS_[i].chip < 4 ? RS_[i].chip : 4], RS_[i].hops, RS_[i].cost, RS_[i].load, (unsigned long)RS_[i].done, RS_[i].theta, (unsigned long)(k_latches - RS_[i].seen));
    l_add(&p->st[p->sp - 1], v_cstr(b)); }
  *out = p->st[--p->sp]; return 0; }
static int ren_books_line(char *b, int cap) {
  uint64_t held = 0; int nb = 0; for (int i = 0; i < REN_NEIGH; i++) if (RN[i].used) { held += RN[i].reading; nb++; }
  return snprintf(b, cap, "ren: frames sent %lu, heard %lu, passed on %lu; refused: sum %lu, no way %lu, too far %lu; sent again %lu; beacons %lu, kept quiet %lu; asks %lu; ways doubted %lu, vouched for %lu; old life %lu; life %04x, the home's %04x\n"
    "ren: jobs offered %lu = taken %lu + waiting %lu; ended ok %lu, refused %lu, lost %lu, torn %lu; here %lu; called again %lu, after a lost board %lu; copies disagreed %lu; writes refused (once) %lu\n"
    "ren: links %d, held %llu = laid %llu - forgot %llu - cut %llu %s; bytes shipped %lu, spared %lu",
    (unsigned long)RB_.sent, (unsigned long)RB_.recv, (unsigned long)RB_.fwd, (unsigned long)RB_.bad_sum, (unsigned long)RB_.no_route, (unsigned long)RB_.ttl, (unsigned long)RB_.retrans, (unsigned long)RB_.beacons, (unsigned long)RB_.quiet, (unsigned long)RB_.asks, (unsigned long)RB_.doubted, (unsigned long)RB_.vouched, (unsigned long)RB_.stale, (unsigned)ren_epoch, (unsigned)ren_home_epoch,
    (unsigned long)RB_.offered, (unsigned long)RB_.granted, (unsigned long)(RB_.offered - RB_.granted), (unsigned long)RB_.ok, (unsigned long)RB_.refused, (unsigned long)RB_.lost, (unsigned long)RB_.torn, (unsigned long)RB_.local, (unsigned long)RB_.regrant, (unsigned long)RB_.recalled, (unsigned long)RB_.disagree, (unsigned long)RB_.once,
    nb, (unsigned long long)held, (unsigned long long)RB_.laid, (unsigned long long)RB_.forgot, (unsigned long long)RB_.cut, RB_.books_bad ? "OPEN" : "shut", (unsigned long)RB_.shipped, (unsigned long)RB_.spared);
}
BI(bi_ren) { if (n > 0) { char w[16]; fmt_val(a[0], w, sizeof w);   // ren thin / ren first: the home picks the rules; the boards follow
    if (!ren_is_home || (strcmp(w, "thin") && strcmp(w, "first"))) { *out = v_ref(RF_NOSUCH, 0); return 0; } ren_use_rules(!strcmp(w, "thin")); ren_news = 1; }
  (void)p; static char b[1100]; int k = ren_books_line(b, 760);
  snprintf(b + k, sizeof b - k, "\nrules (%s): link theta %u, lay %u, beacon every %u, stimulus %u +%u a call, -%u a hop; job theta %u (%u..%u), +%u a job held, home +%u; lost after %u latches",
    ren_ruleset ? "thin" : "first", RR.link_theta, RR.lay_heard, RR.beacon_every, RR.stim0, RR.stim_step, RR.stim_hop, RR.theta0, RR.theta_min, RR.theta_max, RR.load_step, RR.home_step, RR.lost_after);
  *out = v_cstr(b); return 0; }
static int ren_bg_spread(Place *p, int base) {              // `cmd &` with other boards about: the job goes on the air, its output to here
  if (!ren_on || !ren_is_home || !RR.spread_bg || !ren_others()) return 0;
  Val st = p->st[base]; uint32_t na = l_count(st); char nm[64]; fmt_val(l_get(st, 0), nm, sizeof nm);
  if (find_fn(p->u, nm) >= 0) return 0; char binp[FS_PATH]; snprintf(binp, sizeof binp, "/bin/%s", nm);
  if (!strchr(nm, '/') && fs_find(binp) < 0) return 0;      // builtins stay here
  static char cmd[LINE_MAX + 1]; int o = 0;
  for (uint32_t k = 0; k < na && o < LINE_MAX - 8; k++) { char w[256]; fmt_val(l_get(st, k), w, sizeof w); int q = strpbrk(w, " \t|&;<>$\"") != 0;
    if (k) cmd[o++] = ' '; if (q) cmd[o++] = '\''; for (char *s = w; *s && o < LINE_MAX - 4; s++) cmd[o++] = *s; if (q) cmd[o++] = '\''; }
  cmd[o] = 0; int id = ren_spread(p, cmd, -1, 0, 0); if (id <= 0) return 0;
  Place *q = pl_of(id); if (q) { q->parent = 0; q->detached = 1; } return id;
}
static int ren_proxy_step(Place *p) {                       // the proxy: output arrives as emits; at the end, its result
  if (p->ren_done && !p->emitting) { p->ren_done = 0; Val r = p->result; place_end(p, r); return 1; }
  p->state = P_WAIT; p->block = B_REMOTE; return 1;
}
#endif
