// yado.ino  YADO on the board: ESP32-S3 N16R8 + the 2.8" 8-bit parallel shield (XC4630 type).
// Everything YADO does is in the headers; this file is the board's side of the fence: the flash partition, PSRAM,
// the USB serial port (never waits), the screen and touch, the BOOT button, the RGB light.
//
// Arduino IDE (esp32 core 3.x): Board "ESP32S3 Dev Module", Flash Size 16MB, PSRAM "OPI PSRAM",
//   Partition Scheme "16M Flash (3MB APP/9.9MB FATFS)", USB CDC On Boot "Enabled". Upload, open a terminal at 115200.
// arduino-cli: --fqbn esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=cdc
//
// The imports this file brings in, each fenced (DESIGN.md has the ledger):
//   esp_partition_read / write / erase_range  the files' flash, one partition, nothing else touched
//   ps_malloc                                  PSRAM for the heap, the program units and the scratch buffers, once at boot
//   Serial (USB CDC)                           read when bytes are there; written only as far as there is room
//   REG_WRITE / REG_READ / pinMode / analogRead the screen bus and the touch plates
//   millis                                     reports, and how long a finger or BOOT has been held; never enters a result
//   rgbLedWrite                                the light
#define HEAP_BYTES (1024 * 1024)                          // in PSRAM: room for many 64 KB files as strings at once
#define NSTREAM 48                                        // a stream for each job out
#define REN_CONV 48                                       // job ways through the home (in PSRAM, about 8 KB each)
#define REN_TRAIL 128                                     // a way down to each board in the swarm
#define NPLACE 40                                         // the home holds a proxy for each job out on the boards
#define HEAP_OBJS 32768                                   // the object tables sit in PSRAM too (about 700 KB)
#include <Arduino.h>
#include <esp_partition.h>
#include "soc/gpio_reg.h"
static void serial_out(const char *s, int n);
#include "yado_core.h"
#include "y_screen.h"
#ifndef YADO_NO_RADIO
#include "y_radio.h"
#else
static int ren_tx(uint8_t medium, uint16_t to, const uint8_t *b, int n) { (void)medium; (void)to; (void)b; (void)n; return -2; }   // no radio in this build
#endif

// ---- the flash: one data partition (FAT or SPIFFS subtype), used raw. A sector that is not YADO's is erased before use.
static const esp_partition_t *PART;
static void fl_read(uint32_t off, void *buf, uint32_t n) { esp_partition_read(PART, off, buf, n); }
static void fl_write(uint32_t off, const void *buf, uint32_t n) { esp_partition_write(PART, off, buf, n); }
static void fl_erase(uint32_t s) { esp_partition_erase_range(PART, (size_t)s * FS_SECTOR, FS_SECTOR); }

// ---- the serial port: a ring that is drained as far as the port has room. Full ring: the oldest bytes go, and are counted.
#define SER_RING 4096
static char ser_ring[SER_RING]; static uint32_t ser_head, ser_tail, ser_dropped, ser_waits;
static void serial_out(const char *s, int n) {
  for (int i = 0; i < n; i++) { if (ser_head - ser_tail >= SER_RING) { ser_tail++; ser_dropped++; } ser_ring[ser_head++ % SER_RING] = s[i]; }
}
static void serial_drain(void) {
  int room = Serial.availableForWrite();
  while (room > 0 && ser_tail != ser_head) {
    uint32_t at = ser_tail % SER_RING, run = ser_head - ser_tail; if (run > SER_RING - at) run = SER_RING - at; if (run > (uint32_t)room) run = (uint32_t)room;
    size_t put = Serial.write((const uint8_t *)ser_ring + at, run); if (!put) break; ser_tail += (uint32_t)put; room -= (int)put;
  }
}
static uint32_t tty_room(void) {                          // a terminal reading: what the ring can take (a line end is two bytes, a colour five)
  if (!Serial) return 1u << 30; uint32_t used = ser_head - ser_tail, fr = used < SER_RING ? SER_RING - used : 0; return fr > 32 ? (fr - 32) / 2 : 0;
}
static void say(const char *s) { serial_out(s, (int)strlen(s)); serial_out("\r\n", 2); serial_drain(); }
static void led(uint8_t r, uint8_t g, uint8_t b) { rgbLedWrite(PIN_LED, r, g, b); }

// ---- setup cards: plain screens of words before the terminal is up. Lines of at most 26 letters.
static int boot_wait(int ms) {                            // wait for a BOOT tap, up to ms
  uint32_t t0 = millis(); while (millis() - t0 < (uint32_t)ms) { if (digitalRead(PIN_BOOT) == LOW) { while (digitalRead(PIN_BOOT) == LOW) delay(10); return 1; } delay(10); }
  return 0;
}
static void view_setup(void) {                            // turn the picture until the words read right, then tap
  char num[27];
  for (;;) {
    snprintf(num, sizeof num, "VIEW %d OF 16", view + 1);
    card_show("YADO SETUP", "WORDS THE RIGHT WAY?", "BACKGROUND DARK BLUE?", "NO: HOLD BOOT 1 SECOND", "YES: TAP BOOT", num);
    while (digitalRead(PIN_BOOT) != LOW) delay(10);
    uint32_t t0 = millis(); while (digitalRead(PIN_BOOT) == LOW && millis() - t0 < 1000) delay(10);
    if (millis() - t0 >= 1000) { view = (uint8_t)((view + 1) & 15); while (digitalRead(PIN_BOOT) == LOW) delay(10); continue; }
    return;
  }
}
static void calibrate(void) {
  int32_t raw[3][2];
  for (int tries = 0; tries < 3; tries++) {
    for (int n = 0; n < 3; n++) {
      card_cx = CAL_T[n][0]; card_cy = CAL_T[n][1];
      card_show("", "", "", "TOUCH THE CROSS", "WITH A FINGERNAIL", "TAP BOOT: NO TOUCH");
      int32_t a = 0, b = 0; int got = 0;
      while (got < 8) {
        if (digitalRead(PIN_BOOT) == LOW) { while (digitalRead(PIN_BOOT) == LOW) delay(10); touch_on = 0; card_cx = -1; pins_out(); return; }
        int32_t r0, r1; if (touch_read(&r0, &r1)) { a += r0; b += r1; got++; } else { a = b = 0; got = 0; } delay(15);
      }
      raw[n][0] = a / 8; raw[n][1] = b / 8;
      int32_t r0, r1; while (touch_read(&r0, &r1)) delay(15);
      delay(200);
    }
    if (cal_solve(&cal, raw)) { card_cx = -1; touch_on = 1; return; }
  }
  touch_on = 0; card_cx = -1;
}
static void stop_card(const char *a, const char *b, const char *c) {   // something the board needs is missing: say so, both ways, and stay
  char line[120]; snprintf(line, sizeof line, "YADO: %s %s %s", a, b, c);
  for (;;) { led(32, 12, 0); if (fam) card_show("YADO CANNOT START", a, b, c, "", ""); say(line); delay(2000); }
}

// ---- the BOOT button and the finger, timed in milliseconds (a report clock, never a result)
static uint32_t boot_down_at; static uint8_t boot_was, boot_used;
static void boot_poll(void) {                             // tap: keyboard on/off. Hold 1 s: the next view (kept in /etc/screen)
  int down = digitalRead(PIN_BOOT) == LOW; uint32_t now = millis();
  if (down && !boot_was) { boot_down_at = now; boot_used = 0; }
  if (down && !boot_used && now - boot_down_at >= 1000) { view = (uint8_t)((view + 1) & 15); boot_used = 1; all_dirty = 1; kb_dirty = 1; screen_save(); }
  if (!down && boot_was && !boot_used && now - boot_down_at > 20) kb_toggle();
  boot_was = (uint8_t)down;
}
static uint8_t finger; static uint32_t finger_at, repeat_at; static int finger_x, finger_y;
static void touch_poll(void) {
  if (!touch_on) return;
  int32_t r0, r1; int down = touch_read(&r0, &r1), x = 0, y = 0; uint32_t now = millis();
  if (down) cal_map(&cal, r0, r1, &x, &y);
  if (down && !finger) {                                  // a new press
    finger = 1; finger_at = now; repeat_at = now + 450; finger_x = x; finger_y = y;
    if (kb_shown && y >= KB_Y0) kb_press(x, y);
    else if (y < CH || !kb_shown) kb_toggle();            // the bar toggles the keyboard; with it hidden, any tap shows it
  } else if (down && finger && kb_shown && finger_y >= KB_Y0 && now >= repeat_at) {   // held key: repeat (not the modifiers)
    int r, c; if (kb_key_at(finger_x, finger_y, &r, &c)) { int code = KB[r][c].code[kb_layer]; if (code < 0x200 && code) { kb_press(finger_x, finger_y); repeat_at = now + 70; } else repeat_at = now + 100000; }
  } else if (!down && finger) { finger = 0; kb_release(); }
}

static Unit *units_ps; static uint8_t *heap_ps, *big_ps, *tab_ps; static Place *place_ps; static void *ren_ps;
static int any_running(void) { for (int i = 0; i < NPLACE; i++) if (PL[i].state == P_RUN) return 1; return 0; }

void setup() {
  Serial.begin(115200); Serial.setTxTimeoutMs(0);
  pinMode(PIN_BOOT, INPUT_PULLUP); led(8, 8, 8);
  pins_out(); lcd_reset();
  uint16_t seen[3] = {0, 0, 0}; uint8_t f = id_family(seen); fam = f; if (f != F_NONE && f < F_COUNT) lcd_init(f);   // early, so a missing part can be shown
  char line[140];
  if (!psramFound()) stop_card("NO PSRAM FOUND.", "SET PSRAM: OPI PSRAM", "IN THE BOARD MENU");
  units_ps = (Unit *)ps_malloc(sizeof(Unit) * NUNIT); heap_ps = (uint8_t *)ps_malloc(HEAP_BYTES); big_ps = (uint8_t *)ps_malloc(BIG_BYTES); tab_ps = (uint8_t *)ps_malloc(HEAP_TABLE_BYTES);
  place_ps = (Place *)ps_malloc(PLACE_BYTES); ren_ps = ps_malloc(REN_BYTES);
  if (!units_ps || !heap_ps || !big_ps || !tab_ps || !place_ps || !ren_ps) stop_card("PSRAM TOO SMALL", "FOR THE HEAP.", "N16R8 HAS 8 MB");
  PART = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, NULL);
  if (!PART) PART = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, NULL);
  if (!PART) stop_card("NO DATA PARTITION.", "PARTITION SCHEME:", "3MB APP / 9.9MB FATFS");
  FL_SIZE = PART->size; if (FL_SIZE > (uint32_t)FS_MAXSECT * FS_SECTOR) FL_SIZE = (uint32_t)FS_MAXSECT * FS_SECTOR;
  UNIT_MEM = units_ps; HEAP_MEM = heap_ps; BIG_MEM = big_ps; H_TABLES = tab_ps; PLACE_MEM = place_ps; REN_MEM = ren_ps;
  int boot = yado_boot();                                 // mount the files (first start: install them), start the shell
#ifndef YADO_NO_RADIO
  { uint16_t me = radio_begin(); if (me) { ren_start(me, chip_code(), 1); snprintf(line, sizeof line, "YADO: on the air as board %u (home), channel %d", me, RADIO_CHANNEL); say(line); } else say("YADO: the radio did not start; this board works alone"); }
#endif
  snprintf(line, sizeof line, "YADO: files on partition '%s', %lu KB; %s", PART->label, (unsigned long)(FL_SIZE / 1024), boot < 0 ? "a torn write was found and set aside" : boot ? "first start: factory files installed" : "mounted"); say(line);
  // hold BOOT for 3 seconds within the first 2 after reset: the screen is set up again (/etc/screen is removed)
  int held = 0; for (int i = 0; i < 100 || held; i++) { if (digitalRead(PIN_BOOT) == LOW) held++; else held = 0; if (held == 150) { fs_rm("/etc/screen"); led(32, 0, 32); while (digitalRead(PIN_BOOT) == LOW) delay(10); break; } delay(20); }
  screen_load();
  snprintf(line, sizeof line, "YADO: screen ID reads %04X %04X %04X -> %s", seen[0], seen[1], seen[2], FAM_NAME[f]); say(line);
  if (f == F_NONE && screen_fam_saved > 0 && screen_fam_saved < F_COUNT) f = (uint8_t)screen_fam_saved;
  if (f == F_NONE || f >= F_COUNT) {                      // the ID could not be read: try each controller, the user taps BOOT at the readable one
    for (uint8_t t = 1;; t = (uint8_t)(t % (F_COUNT - 1) + 1)) {
      fam = t; lcd_init(t); char num[27]; snprintf(num, sizeof num, "SCREEN TEST %d OF %d", t, F_COUNT - 1);
      card_show("YADO", num, "CAN YOU READ THIS?", "THEN TAP BOOT", "", "");
      snprintf(line, sizeof line, "YADO: trying %s... tap BOOT if the screen shows words", FAM_NAME[t]); say(line);
      if (boot_wait(6000)) { f = t; break; }
    }
  } else { if (fam != f) lcd_init(f); fam = f; }          // the saved family, when the ID could not be read
  if (screen_view_saved >= 0) view = (uint8_t)(screen_view_saved & 15); else view_setup();
  touch_find();
  if (has_touch) {
    snprintf(line, sizeof line, "YADO: touch wires found: GPIO %d-%d and GPIO %d-%d", pl_a[0], pl_d[0], pl_a[1], pl_d[1]); say(line);
    int32_t lvl; touch_press(&lvl); open_lvl[0] = lvl; pins_out();
    if (screen_cal_saved) touch_on = 1; else calibrate();
  } else say("YADO: no touch wires found: type on the serial terminal (BOOT tap still shows the keyboard)");
  screen_save();
  card_on = 0; all_dirty = 1; pins_out();
  snprintf(line, sizeof line, "YADO: screen %s, view %d, touch %s. The terminal is here too.", FAM_NAME[fam], view, touch_on ? "on" : "off"); say(line);
}

static uint32_t loops, said_at;
void loop() {
  int budget = 256; while (budget-- > 0 && Serial.available() > 0) tty_serial_byte((uint8_t)Serial.read());
  boot_poll();
#ifndef YADO_NO_RADIO
  radio_poll();
#endif
  if ((loops & 3) == 0) touch_poll();
  if (any_running()) for (int i = 0; i < 16; i++) { yado_latch(); serial_drain(); }   // busy: sixteen latches (a writer the terminal can't keep up with waits, B_TTY_W)
  else { yado_latch(); delay(2); }                                  // idle: one latch, and rest (a wait counts latches)
  screen_update();
  serial_drain();
  if ((loops & 63) == 0) { int ok = k_books() && !h_books_bad && !fs_books_bad && !k_pipe_books_bad; if (ok) led(0, 6, 2); else led(24, 8, 0); }
  loops++;
  (void)said_at;
}
