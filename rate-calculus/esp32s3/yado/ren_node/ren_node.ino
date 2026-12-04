// ren_node.ino  YADO on a board with no screen (an ESP32, an ESP32-D, a C3, or another S3): it joins the home over the radio,
// takes the jobs it is called for, and is a whole YADO of its own on its USB serial port (115200) as well.
// The headers here are copies of ../yado/ made by tools/make_node.sh; edit those, not these.
//
// Arduino IDE (esp32 core 3.x or 4.x): pick the board ("ESP32 Dev Module" or "ESP32C3 Dev Module"), Partition Scheme with a
// SPIFFS or FAT data partition: on a 4 MB board pick "Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)", the radio needs the room, USB CDC On Boot "Enabled" on a C3. Upload. Nothing else to set.
// A wire instead of (or as well as) the radio: set REN_WIRE to 1 below; WIRE_TX/WIRE_RX are in y_radio.h.
#define REN_WIRE 0
#define HEAP_BYTES (32 * 1024)                             // no PSRAM here: everything from the board's own 300-odd KB
#define HEAP_OBJS 1000
#define NUNIT 4
#define UNIT_CODE 4096
#define UNIT_GLOBALS 64
#define NPLACE 5
#define STACK 96
#define NSTREAM 16
#define REN_CONV 3
#define REN_TXBUF 3072
#define REN_RXBUF 1536
#define REN_JOBS_MAX 1                                    // one job at a time: one core, and memory for one
#define FS_MAXFILE (4u * 1024u)
#define FS_FILES 96
#define FS_EXTS 768
#define FS_MAXSECT 1024
#define RADIO_SLOTS 6
#define HIST 4                                            // lines kept for Up and Down
#define REN_NODES 32
#include <Arduino.h>
#include <esp_partition.h>
static void serial_out(const char *s, int n);
#include "yado_core.h"
#include "y_radio.h"
static const esp_partition_t *PART;
static void fl_read(uint32_t off, void *buf, uint32_t n) { esp_partition_read(PART, off, buf, n); }
static void fl_write(uint32_t off, const void *buf, uint32_t n) { esp_partition_write(PART, off, buf, n); }
static void fl_erase(uint32_t s) { esp_partition_erase_range(PART, (size_t)s * FS_SECTOR, FS_SECTOR); }
#define SER_RING 2048
static char ser_ring[SER_RING]; static uint32_t ser_head, ser_tail, ser_dropped;
static void serial_out(const char *s, int n) { for (int i = 0; i < n; i++) { if (ser_head - ser_tail >= SER_RING) { ser_tail++; ser_dropped++; } ser_ring[ser_head++ % SER_RING] = s[i]; } }
static void serial_drain(void) {
  int room = Serial.availableForWrite();
  while (room > 0 && ser_tail != ser_head) { uint32_t at = ser_tail % SER_RING, run = ser_head - ser_tail; if (run > SER_RING - at) run = SER_RING - at; if (run > (uint32_t)room) run = (uint32_t)room;
    size_t put = Serial.write((const uint8_t *)ser_ring + at, run); if (!put) break; ser_tail += (uint32_t)put; room -= (int)put; }
}
static uint32_t tty_room(void) { if (!Serial) return 1u << 30; uint32_t used = ser_head - ser_tail, fr = used < SER_RING ? SER_RING - used : 0; return fr > 32 ? (fr - 32) / 2 : 0; }
static void say(const char *s) { serial_out(s, (int)strlen(s)); serial_out("\r\n", 2); serial_drain(); }
static int any_running(void) { for (int i = 0; i < NPLACE; i++) if (PL[i].state == P_RUN) return 1; return 0; }
void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);
#endif
  delay(200);
  char line[140];
  UNIT_MEM = (Unit *)malloc(sizeof(Unit) * NUNIT); HEAP_MEM = (uint8_t *)malloc(HEAP_BYTES); H_TABLES = (uint8_t *)malloc(HEAP_TABLE_BYTES);   // largest first, before the radio takes its share
  BIG_MEM = (uint8_t *)malloc(BIG_BYTES); REN_MEM = malloc(REN_BYTES); PLACE_MEM = (Place *)malloc(PLACE_BYTES);
  PART = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, NULL);
  if (!PART) PART = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, NULL);
  if (!UNIT_MEM || !HEAP_MEM || !BIG_MEM || !H_TABLES || !PLACE_MEM || !REN_MEM || !PART) {
    for (;;) { snprintf(line, sizeof line, "YADO node: cannot start: %s", PART ? "not enough memory" : "no data partition (pick a scheme with SPIFFS or FAT)"); say(line); delay(2000); } }
  FL_SIZE = PART->size; if (FL_SIZE > (uint32_t)FS_MAXSECT * FS_SECTOR) FL_SIZE = (uint32_t)FS_MAXSECT * FS_SECTOR;
  int boot = yado_boot();
  uint16_t me = radio_begin();
  if (me) ren_start(me, chip_code(), 0);
  snprintf(line, sizeof line, "YADO node %u (%s): files %lu KB on '%s'%s; radio %s; %lu bytes of heap left", me, CHIP_NAME[chip_code()], (unsigned long)(FL_SIZE / 1024), PART->label,
           boot > 0 ? ", first start" : "", me ? "on" : "OFF", (unsigned long)ESP.getFreeHeap()); say(line);
}
void loop() {
  int budget = 256; while (budget-- > 0 && Serial.available() > 0) tty_serial_byte((uint8_t)Serial.read());
  radio_poll();
  if (any_running()) for (int i = 0; i < 16; i++) { yado_latch(); serial_drain(); radio_poll(); }
  else { yado_latch(); delay(1); }
  serial_drain();
}
