// y_radio.h  REN's two ways across, on a real board: the radio (ESP-NOW, no access point, one channel) and, if wanted, a wire
// (a UART, two wires and a ground). Board only; the desk has swarm.cpp instead. Every board runs this same file.
//
// Two voices, as calls in nature: beacons and job calls go out by broadcast at 1 Mbps, the slow voice that carries furthest;
// a job's own frames go to one board at a rate chosen by that link's reading (26 Mbps when it reads strong, 11 when middling,
// 1 when weak), so near work is fast and far work still arrives. A unicast that fails cuts the reading, which lowers the rate.
//
// The receive callback runs in the radio's task: it only copies the frame into a ring. Everything else happens in loop().
// Imports, fenced: WiFi.mode, esp_wifi_set_channel, esp_wifi_get_mac, esp_now_init/send/add_peer/del_peer/set_peer_rate_config,
// and the two callbacks; HardwareSerial for the wire (written only as far as it has room).
#ifndef Y_RADIO_H
#define Y_RADIO_H
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#ifndef RADIO_CHANNEL
#define RADIO_CHANNEL 1
#endif
#ifndef RADIO_SLOTS
#define RADIO_SLOTS 12
#endif
#define RADIO_PEERS 16                                     // ESP-NOW keeps at most 20; the broadcast address takes one
typedef struct { uint8_t mac[6]; int16_t len; int8_t rssi; uint8_t data[REN_MTU]; } RxSlot;
typedef struct { uint16_t id; uint8_t mac[6], peer, band; uint32_t used; } MacEnt;
static RxSlot *RXR; static uint32_t rx_w, rx_r, rx_drop, tx_err;
static uint8_t done_mac[32][6], done_ok[32]; static uint32_t done_w, done_r;
static MacEnt MACS[48]; static uint32_t mac_clock;
static const uint8_t BCAST_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static uint16_t id_of_mac(const uint8_t *m) { uint16_t id = (uint16_t)(m[4] << 8 | m[5]); if (id == 0 || id == 0xFFFF) id ^= 0x5A5A; return id; }
static MacEnt *mac_ent(uint16_t id) { for (int i = 0; i < 48; i++) if (MACS[i].id == id) return &MACS[i]; return 0; }
static void mac_learn(const uint8_t *m) {
  uint16_t id = id_of_mac(m); MacEnt *e = mac_ent(id); if (e) { e->used = ++mac_clock; return; }
  int w = 0; for (int i = 1; i < 48; i++) if (MACS[i].used < MACS[w].used) w = i;
  if (MACS[w].peer) esp_now_del_peer(MACS[w].mac);
  memset(&MACS[w], 0, sizeof MACS[w]); MACS[w].id = id; memcpy(MACS[w].mac, m, 6); MACS[w].used = ++mac_clock; MACS[w].band = 255;
}
static void on_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {   // the radio's task: copy, nothing more
  uint32_t w = __atomic_load_n(&rx_w, __ATOMIC_RELAXED), r = __atomic_load_n(&rx_r, __ATOMIC_ACQUIRE);
  if (len > REN_MTU || len <= 0 || w - r >= RADIO_SLOTS) { rx_drop++; return; }
  RxSlot *s = &RXR[w % RADIO_SLOTS]; memcpy(s->mac, info->src_addr, 6); s->len = (int16_t)len; s->rssi = info->rx_ctrl ? (int8_t)info->rx_ctrl->rssi : 0; memcpy(s->data, data, (size_t)len);
  __atomic_store_n(&rx_w, w + 1, __ATOMIC_RELEASE);
}
static void on_sent(const esp_now_send_info_t *info, esp_now_send_status_t status) {
  uint32_t w = __atomic_load_n(&done_w, __ATOMIC_RELAXED); if (w - __atomic_load_n(&done_r, __ATOMIC_ACQUIRE) >= 32) return;
  if (!info || !info->des_addr || !memcmp(info->des_addr, BCAST_MAC, 6)) return;
  memcpy(done_mac[w % 32], info->des_addr, 6); done_ok[w % 32] = status == ESP_NOW_SEND_SUCCESS; __atomic_store_n(&done_w, w + 1, __ATOMIC_RELEASE);
}
static int radio_peer(MacEnt *e) {                          // a board we send to directly: a peer, at the rate its reading earns
  if (!e->peer) {
    int n = 0; for (int i = 0; i < 48; i++) if (MACS[i].peer) n++;
    if (n >= RADIO_PEERS) { int w = -1; for (int i = 0; i < 48; i++) if (MACS[i].peer && (w < 0 || MACS[i].used < MACS[w].used)) w = i; esp_now_del_peer(MACS[w].mac); MACS[w].peer = 0; }
    esp_now_peer_info_t p; memset(&p, 0, sizeof p); memcpy(p.peer_addr, e->mac, 6); p.channel = RADIO_CHANNEL; p.ifidx = WIFI_IF_STA;
    if (esp_now_add_peer(&p) != ESP_OK) return -1; e->peer = 1; e->band = 255; }
  Neigh *nb = rn_of(e->id); uint8_t band = !nb ? 0 : nb->reading >= 50000 ? 2 : nb->reading >= 30000 ? 1 : 0;
  if (band != e->band) { esp_now_rate_config_t rc; memset(&rc, 0, sizeof rc);
    if (band == 2) { rc.phymode = WIFI_PHY_MODE_HT20; rc.rate = WIFI_PHY_RATE_MCS3_LGI; } else if (band == 1) { rc.phymode = WIFI_PHY_MODE_11B; rc.rate = WIFI_PHY_RATE_11M_L; }
    else { rc.phymode = WIFI_PHY_MODE_11B; rc.rate = WIFI_PHY_RATE_1M_L; }
    if (esp_now_set_peer_rate_config(e->mac, &rc) == ESP_OK) e->band = band; }
  e->used = ++mac_clock; return 0;
}
// ---- the wire: SLIP frames (0xC0 ends one, 0xDB escapes), each led by the sender's own number so the far end knows who sent it
#ifndef REN_WIRE
#define REN_WIRE 0                                          // set to 1, and join TX to the other board's RX (and RX to TX, and GND)
#endif
#if REN_WIRE
#ifndef WIRE_TX
#if CONFIG_IDF_TARGET_ESP32S3
#define WIRE_TX 17
#define WIRE_RX 18
#elif CONFIG_IDF_TARGET_ESP32C3
#define WIRE_TX 21
#define WIRE_RX 20
#else
#define WIRE_TX 17
#define WIRE_RX 16
#endif
#endif
static uint8_t wire_in[REN_MTU + 4]; static int wire_n, wire_esc; static uint32_t wire_bad;
static int wire_tx(uint16_t to, const uint8_t *b, int n) {
  (void)to; static uint8_t o[2 * REN_MTU + 16]; int k = 0; uint8_t hd[2] = {(uint8_t)ren_me, (uint8_t)(ren_me >> 8)};
  o[k++] = 0xC0; for (int i = 0; i < n + 2; i++) { uint8_t c = i < 2 ? hd[i] : b[i - 2]; if (c == 0xC0) { o[k++] = 0xDB; o[k++] = 0xDC; } else if (c == 0xDB) { o[k++] = 0xDB; o[k++] = 0xDD; } else o[k++] = c; }
  o[k++] = 0xC0; if (Serial1.availableForWrite() < k) return -1; Serial1.write(o, (size_t)k); return 0;
}
static void wire_poll(void) {
  int budget = 2048; while (budget-- > 0 && Serial1.available() > 0) { uint8_t c = (uint8_t)Serial1.read();
    if (c == 0xC0) { if (wire_n > 2) ren_rx(MED_WIRE, (uint16_t)(wire_in[0] | wire_in[1] << 8), wire_in + 2, wire_n - 2); wire_n = 0; wire_esc = 0; continue; }
    if (c == 0xDB) { wire_esc = 1; continue; } if (wire_esc) { c = c == 0xDC ? 0xC0 : c == 0xDD ? 0xDB : c; wire_esc = 0; }
    if (wire_n < (int)sizeof wire_in) wire_in[wire_n++] = c; else { wire_bad++; wire_n = 0; } }
}
#endif
static int ren_tx(uint8_t medium, uint16_t to, const uint8_t *b, int n) {
#if REN_WIRE
  if (medium == MED_WIRE) return wire_tx(to, b, n);
#endif
  if (medium != MED_AIR) return -2;
  const uint8_t *mac = BCAST_MAC;
  if (to != REN_BCAST) { MacEnt *e = mac_ent(to); if (!e || radio_peer(e)) return -2; mac = e->mac; }
  esp_err_t r = esp_now_send(mac, b, (size_t)n); if (r == ESP_OK) return 0; tx_err++; return -1;
}
static uint16_t radio_begin(void) {                         // the radio on, on one channel, no access point; returns this board's number
  RXR = (RxSlot *)malloc(sizeof(RxSlot) * RADIO_SLOTS); ren_salt = esp_random();   // the epoch's randomness (see y_ren.h)
  WiFi.mode(WIFI_STA); WiFi.disconnect(); esp_wifi_set_channel(RADIO_CHANNEL, WIFI_SECOND_CHAN_NONE);
  uint8_t mac[6]; esp_wifi_get_mac(WIFI_IF_STA, mac);
  if (!RXR || esp_now_init() != ESP_OK) return 0;
  esp_now_register_recv_cb(on_recv); esp_now_register_send_cb(on_sent);
  esp_now_peer_info_t p; memset(&p, 0, sizeof p); memcpy(p.peer_addr, BCAST_MAC, 6); p.channel = RADIO_CHANNEL; p.ifidx = WIFI_IF_STA; esp_now_add_peer(&p);
#if REN_WIRE
  Serial1.setRxBufferSize(4096); Serial1.setTxBufferSize(4096); Serial1.begin(2000000, SERIAL_8N1, WIRE_RX, WIRE_TX);
#endif
  return id_of_mac(mac);
}
static void radio_poll(void) {                              // frames heard since last time, and how our sends went
  for (int k = 0; k < RADIO_SLOTS; k++) {
    uint32_t r = __atomic_load_n(&rx_r, __ATOMIC_RELAXED); if (r == __atomic_load_n(&rx_w, __ATOMIC_ACQUIRE)) break;
    RxSlot *s = &RXR[r % RADIO_SLOTS]; mac_learn(s->mac); ren_rx(MED_AIR, id_of_mac(s->mac), s->data, s->len);
    __atomic_store_n(&rx_r, r + 1, __ATOMIC_RELEASE); }
  for (;;) { uint32_t r = __atomic_load_n(&done_r, __ATOMIC_RELAXED); if (r == __atomic_load_n(&done_w, __ATOMIC_ACQUIRE)) break;
    ren_tx_done(id_of_mac(done_mac[r % 32]), done_ok[r % 32]); __atomic_store_n(&done_r, r + 1, __ATOMIC_RELEASE); }
#if REN_WIRE
  wire_poll();
#endif
}
static uint8_t chip_code(void) {
#if CONFIG_IDF_TARGET_ESP32S3
  return 0;
#elif CONFIG_IDF_TARGET_ESP32C3
  return 2;
#else
  return 1;
#endif
}
#endif
