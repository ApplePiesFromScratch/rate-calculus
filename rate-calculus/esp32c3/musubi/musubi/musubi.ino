// MUSUBI (結び, knot): is it knotted? ESP32-C3 SuperMini + 2.0" ST7789 (320 x 240), bare metal, whole numbers only.
// Five closed curves, each a polygon of about 120 points in whole-number 3D, relax on the glass. Every move of every point is
// checked exactly (integer orientation tests) and refused if a strand would pass through another: that rule is what knotted means.
// Live, from the picture: the crossings, the determinant |A(-1)| (Alexander at -1, modulo two primes) and a Fox colouring of the arcs.
//   1 TREFOIL         determinant 3, three colours: knotted, and the colouring survives every move.
//   2 FIGURE EIGHT    determinant 5, five colours.
//   3 FAKE TREFOIL    one crossing changed: determinant 1 cannot decide; the chip searches 220 directions until it sees it with 0 crossings.
//   4 GOERITZ         the hard unknot of 1934 (Gauss code from Burton et al., "Hard Diagrams of the Unknot"): determinant 1; the flow stalls.
//   5 4D              the trefoil again, strands now allowed to pass: the determinant changes, and it unties.
// The knots were laid out on the desk from their Gauss codes (tools/gauss_embed.py: planar search, Tutte drawing, lift).
// Hands: A next knot, B let strands pass (or not), C hold, press: start this knot again.
// Wiring: SCK 4, MOSI 6, RST 10, DC 5, CS 7, BL 3V3. Stick press 2. Buttons A 3, B 20, C 21 (to ground).
// Arduino IDE: "ESP32C3 Dev Module", core 3.x, USB CDC On Boot: Enabled. Serial Monitor 115200: the boot checks and real frame times.
// ---- fixes (uncomment):
//#define RGB_ORDER
//#define NO_INVERT
//#define ROT180
//#define SAFE_SPI
// Bench builds only (set by the tools): DESK, MOUTH_FIFO, NULL_WIRE, FRAMES=n.
#define NO_FB
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

#ifndef DESK
#include <Arduino.h>
#include "esp_cpu.h"
#include "esp_heap_caps.h"
#ifdef MOUTH_FIFO
#include <SPI.h>
#else
#include "driver/spi_master.h"
#include "driver/gpio.h"
#endif
#endif
#pragma GCC optimize("O2")
#ifndef FRAMES
#define FRAMES 0
#endif
#if !defined(DESK) && !defined(MOUTH_FIFO) && FRAMES == 0
#define ON_BOARD 1
#endif
#define PIN_SCK 4
#define PIN_MOSI 6
#define PIN_RST 10
#define PIN_DC 5
#define PIN_CS 7
#define PIN_JSW 2
#define PIN_A 3
#define PIN_B 20
#define PIN_C 21
#ifdef SAFE_SPI
#define WIRE_HZ 20000000
#else
#define WIRE_HZ 40000000
#endif
#define SW 320
#define SH 240
#define TH 16
#define NTY (SH / TH)
#define STRIP (SW * TH)
// ---------------------------------------------------------------- the shapes of things (first, for the IDE's prototypes)
typedef struct { int16_t x, y; uint16_t c; char s[60]; } Txt;
#if defined(DESK)
#define STAGE(...) do {} while (0)
#elif FRAMES > 0
#define STAGE(...) Serial0.printf(__VA_ARGS__)
#else
#define STAGE(...) Serial.printf(__VA_ARGS__)
#endif

// ---------------------------------------------------------------- the mouths (DESK stream, FIFO for the emulator, a DMA queue for the board)
#ifdef DESK
static void m_cmd(uint8_t c, const uint8_t *p, int n) { desk_cmd(c, p, n); }
static void m_data(const void *p, int nb) { desk_data((const uint8_t *)p, nb); }
static void m_fence(int s) { (void)s; }
static void m_wait(int s) { (void)s; }
static void m_wait_all(void) {}
static void m_begin(void) {}
static void hold_ms(int ms) { (void)ms; }
static uint32_t cyc(void) { return 0; }
#elif defined(MOUTH_FIFO)
static void m_cmd(uint8_t c, const uint8_t *p, int n) {
#ifndef NULL_WIRE
  digitalWrite(PIN_DC, LOW); SPI.write(c); digitalWrite(PIN_DC, HIGH); if (n) SPI.writeBytes(p, n);
#else
  (void)c; (void)p; (void)n;
#endif
}
static void m_data(const void *p, int nb) {
#ifndef NULL_WIRE
  SPI.writeBytes((const uint8_t *)p, nb);
#else
  (void)p; (void)nb;
#endif
}
static void m_fence(int s) { (void)s; }
static void m_wait(int s) { (void)s; }
static void m_wait_all(void) {}
static void m_begin(void) {
#ifndef NULL_WIRE
  pinMode(PIN_DC, OUTPUT); pinMode(PIN_CS, OUTPUT); digitalWrite(PIN_CS, HIGH);
  SPI.begin(PIN_SCK, -1, PIN_MOSI, -1); SPI.beginTransaction(SPISettings(WIRE_HZ, MSBFIRST, SPI_MODE0)); digitalWrite(PIN_CS, LOW);
#endif
}
static void hold_ms(int ms) { delay(ms); }
static uint32_t cyc(void) { return esp_cpu_get_cycle_count(); }
#else
#define QN 64
static spi_device_handle_t dev;
static spi_transaction_t TQ[QN];
static uint8_t PRM[QN][8];
static uint32_t q_in, q_done, q_mark[2];
static void IRAM_ATTR dc_cb(spi_transaction_t *t) { gpio_set_level((gpio_num_t)PIN_DC, (int)(intptr_t)t->user); }
static void q_reap(void) { spi_transaction_t *r; spi_device_get_trans_result(dev, &r, portMAX_DELAY); q_done++; }
static spi_transaction_t *q_slot(int *k) { if (q_in - q_done >= QN) q_reap(); *k = (int)(q_in % QN); spi_transaction_t *t = &TQ[*k]; memset(t, 0, sizeof *t); return t; }
static void q_go(spi_transaction_t *t) { spi_device_queue_trans(dev, t, portMAX_DELAY); q_in++; }
static void m_cmd(uint8_t c, const uint8_t *p, int n) {
  int k; spi_transaction_t *t = q_slot(&k); t->length = 8; t->flags = SPI_TRANS_USE_TXDATA; t->tx_data[0] = c; t->user = (void *)0; q_go(t);
  if (n) { t = q_slot(&k); t->length = 8 * n; t->user = (void *)1;
    if (n <= 4) { t->flags = SPI_TRANS_USE_TXDATA; memcpy(t->tx_data, p, n); } else { memcpy(PRM[k], p, n); t->tx_buffer = PRM[k]; }
    q_go(t); }
}
static void m_data(const void *p, int nb) { int k; spi_transaction_t *t = q_slot(&k); t->length = 8 * nb; t->tx_buffer = p; t->user = (void *)1; q_go(t); }
static void m_fence(int s) { q_mark[s] = q_in; }
static void m_wait(int s) { while ((int32_t)(q_done - q_mark[s]) < 0) q_reap(); }
static void m_wait_all(void) { while (q_done != q_in) q_reap(); }
static void m_begin(void) {
  gpio_set_direction((gpio_num_t)PIN_DC, GPIO_MODE_OUTPUT);
  spi_bus_config_t bus; memset(&bus, 0, sizeof bus);
  bus.mosi_io_num = PIN_MOSI; bus.miso_io_num = -1; bus.sclk_io_num = PIN_SCK; bus.quadwp_io_num = -1; bus.quadhd_io_num = -1;
  bus.max_transfer_sz = STRIP * 2 + 64;
  spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
  spi_device_interface_config_t d; memset(&d, 0, sizeof d);
  d.clock_speed_hz = WIRE_HZ; d.mode = 0; d.spics_io_num = PIN_CS; d.queue_size = QN; d.pre_cb = dc_cb;
  spi_bus_add_device(SPI2_HOST, &d, &dev);
}
static void hold_ms(int ms) { m_wait_all(); delay(ms); }
static uint32_t cyc(void) { return esp_cpu_get_cycle_count(); }
#endif

// ---------------------------------------------------------------- the panel
static uint32_t f_bytes;
static int32_t wx0 = -1, wx1 = -1, wy0 = -1, wy1 = -1;
static void cmd(uint8_t c, const uint8_t *p, int n) { f_bytes += 1 + n; m_cmd(c, p, n); }
static void pix(const void *p, int nb) { f_bytes += nb; m_data(p, nb); }
static void window(int x0, int x1, int y0, int y1) {
  if (x0 != wx0 || x1 != wx1) { uint8_t a[4] = {(uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1}; cmd(0x2A, a, 4); wx0 = x0; wx1 = x1; }
  if (y0 != wy0 || y1 != wy1) { uint8_t b[4] = {(uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1}; cmd(0x2B, b, 4); wy0 = y0; wy1 = y1; }
  cmd(0x2C, 0, 0); }
static void panel_begin(void) {
#ifdef ON_BOARD
  pinMode(PIN_RST, OUTPUT); digitalWrite(PIN_RST, HIGH); delay(5); digitalWrite(PIN_RST, LOW); delay(20); digitalWrite(PIN_RST, HIGH); delay(150);
#endif
  m_begin();
  cmd(0x01, 0, 0); hold_ms(150);
  cmd(0x11, 0, 0); hold_ms(120);
  { uint8_t v = 0x55; cmd(0x3A, &v, 1); }
  { uint8_t m = 0x60;
#ifdef ROT180
    m = 0xA0;
#endif
#ifndef RGB_ORDER
    m |= 0x08;
#endif
    cmd(0x36, &m, 1); }
#ifdef NO_INVERT
  cmd(0x20, 0, 0);
#else
  cmd(0x21, 0, 0);
#endif
  cmd(0x13, 0, 0); cmd(0x29, 0, 0);
  wx0 = wx1 = wy0 = wy1 = -1; }
static uint16_t glass(int32_t r, int32_t g, int32_t b) {    // 8-bit channels to 565, in wire order
  r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
  uint16_t v = (uint16_t)(((r * 249 + 1014) >> 11) << 11 | ((g * 253 + 505) >> 10) << 5 | ((b * 249 + 1014) >> 11));
  return (uint16_t)((v >> 8) | (v << 8)); }

// ---------------------------------------------------------------- the knots
// knots.h  grown by tools/gauss_embed.py and tools/make_header.py from the Gauss codes: x, y in 1/32 px about the centre, z the lift (+ over, - under)
static const int16_t K_TREFOIL[360] = {2713,-146,900,2421,-69,780,2130,8,660,1839,85,540,1547,162,420,1291,319,300,1035,477,180,778,636,60,531,807,-60,292,990,-180,52,1173,-300,-185,1358,-420,-360,1603,-540,-536,1848,-660,-711,2093,-780,-886,2338,-900,-1122,2455,-920,-1419,2442,-840,-1716,2430,-760,-1999,2372,-680,-2246,2208,-600,-2472,2015,-520,-2675,1799,-440,-2855,1562,-360,-3003,1305,-280,-3124,1034,-200,-3215,751,-120,-3271,460,-40,-3294,164,40,-3287,-133,120,-3242,-427,200,-3166,-714,280,-3061,-991,360,-2921,-1253,440,-2756,-1500,520,-2563,-1726,600,-2346,-1928,680,-2076,-2031,760,-1785,-2091,840,-1494,-2150,920,-1242,-2073,900,-1030,-1859,780,-818,-1645,660,-605,-1432,540,-393,-1218,420,-129,-1074,300,137,-931,180,402,-789,60,674,-660,-60,952,-544,-180,1230,-429,-300,1509,-315,-420,1809,-286,-540,2109,-257,-660,2409,-228,-780,2708,-199,-900,2927,-53,-920,3065,211,-840,3203,474,-760,3294,748,-680,3275,1044,-600,3222,1336,-520,3136,1621,-440,3021,1894,-360,2872,2152,-280,2698,2392,-200,2499,2612,-120,2274,2806,-40,2030,2975,40,1769,3116,120,1492,3224,200,1206,3302,280,912,3349,360,616,3360,440,320,3340,520,27,3286,600,-256,3199,680,-480,3016,760,-678,2794,840,-875,2572,920,-934,2315,900,-855,2025,780,-776,1734,660,-697,1443,540,-617,1153,420,-625,852,300,-634,551,180,-644,250,60,-668,-50,-60,-707,-349,-180,-746,-648,-300,-787,-946,-420,-912,-1220,-540,-1036,-1495,-660,-1161,-1769,-780,-1286,-2043,-900,-1269,-2306,-920,-1110,-2557,-840,-951,-2808,-760,-759,-3024,-680,-493,-3156,-600,-213,-3255,-520,76,-3323,-440,371,-3360,-360,668,-3360,-280,963,-3329,-200,1253,-3267,-120,1534,-3169,-40,1802,-3042,40,2055,-2886,120,2287,-2701,200,2497,-2492,280,2685,-2262,360,2843,-2010,440,2973,-1743,520,3073,-1464,600,3139,-1174,680,3093,-889,760,2999,-607,840,2905,-325,920};
static const int16_t K_FAKE_TREFOIL[360] = {2927,-53,-920,3065,211,-840,3203,474,-760,3294,748,-680,3275,1044,-600,3222,1336,-520,3136,1621,-440,3021,1894,-360,2872,2152,-280,2698,2392,-200,2499,2612,-120,2274,2806,-40,2030,2975,-40,1769,3116,-120,1492,3224,-200,1206,3302,-280,912,3349,-360,616,3360,-440,320,3340,-520,27,3286,-600,-256,3199,-680,-480,3016,-760,-678,2794,-840,-875,2572,-920,-934,2315,-900,-855,2025,-780,-776,1734,-660,-697,1443,-540,-617,1153,-420,-625,852,-300,-634,551,-180,-644,250,-60,-668,-50,60,-707,-349,180,-746,-648,300,-787,-946,420,-912,-1220,540,-1036,-1495,660,-1161,-1769,780,-1286,-2043,900,-1269,-2306,920,-1110,-2557,840,-951,-2808,760,-759,-3024,680,-493,-3156,600,-213,-3255,520,76,-3323,440,371,-3360,360,668,-3360,280,963,-3329,200,1253,-3267,120,1534,-3169,40,1802,-3042,40,2055,-2886,120,2287,-2701,200,2497,-2492,280,2685,-2262,360,2843,-2010,440,2973,-1743,520,3073,-1464,600,3139,-1174,680,3093,-889,760,2999,-607,840,2905,-325,920,2713,-146,900,2421,-69,780,2130,8,660,1839,85,540,1547,162,420,1291,319,300,1035,477,180,778,636,60,531,807,60,292,990,180,52,1173,300,-185,1358,420,-360,1603,540,-536,1848,660,-711,2093,780,-886,2338,900,-1122,2455,920,-1419,2442,840,-1716,2430,760,-1999,2372,680,-2246,2208,600,-2472,2015,520,-2675,1799,440,-2855,1562,360,-3003,1305,280,-3124,1034,200,-3215,751,120,-3271,460,40,-3294,164,-40,-3287,-133,-120,-3242,-427,-200,-3166,-714,-280,-3061,-991,-360,-2921,-1253,-440,-2756,-1500,-520,-2563,-1726,-600,-2346,-1928,-680,-2076,-2031,-760,-1785,-2091,-840,-1494,-2150,-920,-1242,-2073,-900,-1030,-1859,-780,-818,-1645,-660,-605,-1432,-540,-393,-1218,-420,-129,-1074,-300,137,-931,-180,402,-789,-60,674,-660,-60,952,-544,-180,1230,-429,-300,1509,-315,-420,1809,-286,-540,2109,-257,-660,2409,-228,-780,2708,-199,-900};
static const int16_t K_FIGURE_EIGHT[357] = {2889,-155,864,2651,45,672,2413,245,480,2175,446,288,1901,562,96,1591,594,-96,1322,440,-288,1037,316,-480,748,201,-672,459,85,-864,209,-97,-853,0,-345,-640,-210,-594,-427,-410,-851,-213,-610,-1108,0,-814,-1361,213,-1018,-1615,427,-1222,-1868,640,-1426,-2122,853,-1676,-2189,916,-1972,-2071,829,-2267,-1953,742,-2518,-1765,655,-2732,-1529,567,-2914,-1268,480,-3063,-988,393,-3179,-692,305,-3259,-384,218,-3302,-69,131,-3307,249,44,-3274,564,-44,-3203,874,-131,-3095,1173,-218,-2953,1457,-305,-2778,1723,-393,-2574,1966,-480,-2342,2184,-567,-2084,2370,-655,-1799,2502,-742,-1485,2556,-829,-1172,2610,-916,-941,2492,-853,-794,2201,-640,-648,1911,-427,-501,1621,-213,-354,1330,0,-212,1037,213,-70,745,427,84,458,640,238,171,853,444,-59,864,702,-232,672,961,-405,480,1214,-585,288,1446,-792,96,1755,-825,-96,2047,-768,-288,2322,-621,-480,2596,-475,-672,2871,-329,-864,3061,-104,-916,3169,198,-829,3276,501,-742,3307,816,-655,3275,1135,-567,3203,1447,-480,3094,1749,-393,2949,2035,-305,2772,2302,-218,2564,2546,-131,2329,2763,-44,2069,2950,44,1788,3104,131,1490,3224,218,1181,3307,305,863,3353,393,543,3360,480,224,3327,567,-89,3256,655,-375,3120,742,-631,2927,829,-887,2734,916,-1040,2475,896,-1091,2151,768,-1141,1827,640,-1192,1504,512,-1240,1179,384,-1287,855,256,-1329,530,128,-1369,205,0,-1397,-122,-128,-1424,-449,-256,-1445,-776,-384,-1466,-1103,-512,-1484,-1430,-640,-1502,-1757,-768,-1519,-2085,-896,-1423,-2370,-916,-1213,-2612,-829,-1003,-2854,-742,-751,-3046,-655,-460,-3180,-567,-155,-3279,-480,160,-3339,-393,480,-3360,-305,800,-3343,-218,1116,-3288,-131,1423,-3196,-44,1716,-3067,44,1991,-2903,131,2245,-2708,218,2474,-2484,305,2675,-2234,393,2845,-1962,480,2980,-1671,567,3078,-1365,655,3113,-1051,742,3071,-733,829,3029,-415,916};
static const int16_t K_GOERITZ[354] = {2817,-609,640,2417,-868,0,2149,-562,-640,2132,-154,-640,2182,174,0,2132,-154,640,2017,-542,640,1698,-759,0,1409,-400,-640,1227,-3,-768,1114,376,-384,1102,756,0,1206,1139,-384,1310,1521,-768,1375,1935,-864,1401,2382,-672,1427,2829,-480,1133,3122,-288,722,3293,-96,280,3360,96,-164,3317,288,-531,3124,480,-637,2689,672,-744,2255,864,-804,1839,768,-817,1444,384,-830,1048,0,-953,688,-384,-1173,358,-768,-1464,33,-640,-1845,-224,0,-2087,76,640,-2149,561,640,-2418,867,0,-2818,609,-640,-3102,256,-853,-3284,-139,-640,-3310,-569,-427,-3226,-996,-213,-3047,-1392,0,-2786,-1739,-213,-2433,-1911,-427,-2004,-1831,-640,-1576,-1752,-853,-1169,-1597,-800,-781,-1368,-480,-394,-1138,-160,40,-1203,160,343,-1537,480,645,-1871,800,989,-2139,853,1375,-2341,640,1761,-2543,427,2150,-2484,213,2501,-2229,0,2789,-1903,-213,2996,-1520,-427,3097,-1101,-640,3039,-670,-853,2871,-248,-640,2566,116,0,2219,-97,640,2083,-482,640,2033,-810,0,2083,-482,-640,2087,-76,-640,1846,225,0,1464,-33,640,1173,-358,768,954,-688,384,831,-1048,0,817,-1444,-384,803,-1840,-768,743,-2255,-864,636,-2689,-672,530,-3124,-480,163,-3317,-288,-281,-3360,-96,-723,-3293,96,-1134,-3122,288,-1428,-2828,480,-1402,-2382,672,-1375,-1935,864,-1310,-1521,768,-1206,-1139,384,-1102,-757,0,-1114,-377,384,-1226,3,768,-1408,399,640,-1697,758,0,-2017,542,-640,-2219,97,-640,-2566,-116,0,-2872,249,640,-3040,669,853,-3097,1101,640,-2996,1519,427,-2790,1902,213,-2501,2228,0,-2150,2483,-213,-1761,2543,-427,-1376,2340,-640,-990,2138,-853,-646,1871,-800,-344,1537,-480,-41,1203,-160,393,1138,160,781,1368,480,1168,1597,800,1576,1752,853,2004,1832,640,2432,1911,427,2786,1740,213,3047,1393,0,3226,996,213,3310,569,427,3284,139,640,3101,-256,853};
static const int16_t K_THISTLETHWAITE[396] = {3009,-303,840,3258,100,600,3360,546,360,3296,1013,120,3114,1447,120,2835,1825,360,2432,2050,600,1988,2217,840,1577,2245,640,1199,2132,0,937,1884,-640,866,1488,-640,905,1030,0,976,575,640,998,103,640,867,-373,0,850,-858,640,902,-1381,640,935,-1933,0,897,-2486,-640,683,-2902,-840,279,-3144,-600,-195,-3196,-360,-667,-3144,-120,-1102,-2964,-120,-1494,-2689,-360,-1682,-2251,-600,-1866,-1810,-840,-1918,-1341,-768,-1836,-845,-384,-1975,-400,0,-2288,-9,384,-2655,335,768,-2912,744,823,-3060,1221,549,-2957,1701,274,-2676,2107,0,-2310,2442,-274,-1887,2633,-549,-1493,2328,-823,-1195,2018,-640,-993,1704,0,-791,1390,640,-606,990,720,-462,492,240,-359,-17,-240,-214,-516,-720,34,-816,-640,375,-923,0,712,-1044,-640,1125,-1054,-640,1608,-936,0,1932,-556,640,2147,-155,720,2264,255,240,2630,98,-240,2800,-304,-720,2933,-737,-840,3029,-1200,-600,2973,-1653,-360,2753,-2071,-120,2435,-2416,120,2043,-2676,360,1587,-2751,600,1114,-2759,840,672,-2664,800,263,-2468,480,-96,-2194,160,-354,-1822,160,-581,-1429,480,-814,-1040,800,-1001,-633,768,-1141,-210,384,-1108,234,0,-1047,674,-384,-806,1050,-768,-495,1235,-640,-113,1229,0,257,1148,-640,474,915,-640,544,562,0,865,422,-640,1111,374,-640,1266,445,0,1421,518,640,1641,752,720,1926,1148,240,2033,1619,-240,1856,2073,-720,1634,2500,-840,1341,2871,-600,913,3083,-360,451,3196,-120,-20,3176,120,-483,3052,360,-810,2705,600,-1134,2352,840,-1342,1928,768,-1434,1434,384,-1716,1062,0,-2145,801,-384,-2607,604,-768,-2990,307,-823,-3293,-90,-549,-3360,-577,-274,-3234,-1055,0,-3005,-1495,274,-2672,-1818,549,-2196,-1665,823,-1790,-1461,640,-1453,-1204,0,-1115,-948,-640,-798,-836,-640,-532,-818,0,-266,-794,640,-44,-537,720,131,-82,240,304,375,240,406,849,720,462,1229,640,507,1506,0,704,1663,640,1013,1566,640,1315,1211,0,1479,788,-640,1637,430,-640,1868,148,0,2019,-195,-640,2072,-583,-720,2042,-1007,-240,2440,-985,240,2737,-665,720};
static const int16_t CIRCLE120[240] = {2880,0,2876,151,2864,301,2845,451,2817,599,2782,745,2739,890,2689,1032,2631,1171,2566,1307,2494,1440,2415,1569,2330,1693,2238,1812,2140,1927,2036,2036,1927,2140,1812,2238,1693,2330,1569,2415,1440,2494,1307,2566,1171,2631,1032,2689,890,2739,745,2782,599,2817,451,2845,301,2864,151,2876,0,2880,-151,2876,-301,2864,-451,2845,-599,2817,-745,2782,-890,2739,-1032,2689,-1171,2631,-1307,2566,-1440,2494,-1569,2415,-1693,2330,-1812,2238,-1927,2140,-2036,2036,-2140,1927,-2238,1812,-2330,1693,-2415,1569,-2494,1440,-2566,1307,-2631,1171,-2689,1032,-2739,890,-2782,745,-2817,599,-2845,451,-2864,301,-2876,151,-2880,0,-2876,-151,-2864,-301,-2845,-451,-2817,-599,-2782,-745,-2739,-890,-2689,-1032,-2631,-1171,-2566,-1307,-2494,-1440,-2415,-1569,-2330,-1693,-2238,-1812,-2140,-1927,-2036,-2036,-1927,-2140,-1812,-2238,-1693,-2330,-1569,-2415,-1440,-2494,-1307,-2566,-1171,-2631,-1032,-2689,-890,-2739,-745,-2782,-599,-2817,-451,-2845,-301,-2864,-151,-2876,0,-2880,151,-2876,301,-2864,451,-2845,599,-2817,745,-2782,890,-2739,1032,-2689,1171,-2631,1307,-2566,1440,-2494,1569,-2415,1693,-2330,1812,-2238,1927,-2140,2036,-2036,2140,-1927,2238,-1812,2330,-1693,2415,-1569,2494,-1440,2566,-1307,2631,-1171,2689,-1032,2739,-890,2782,-745,2817,-599,2845,-451,2864,-301,2876,-151};   // the 4D scene pulls toward this circle
typedef struct { const char *name; const int16_t *pts; int n; int crossings; int det; const char *code; } KnotSrc;
static const KnotSrc KNOTS[] = {{"TREFOIL", K_TREFOIL, 120, 3, 3, "1 -2 3 -1 2 -3"},{"FAKE TREFOIL", K_FAKE_TREFOIL, 120, 3, 1, "-1 -2 3 1 2 -3"},{"FIGURE EIGHT", K_FIGURE_EIGHT, 119, 4, 5, "1 -2 3 -4 2 -1 4 -3"},{"GOERITZ", K_GOERITZ, 118, 11, 1, "1 -2 3 -4 -5 6 -7 8 -9 -10 11 -1 2 -3 4 -11 10 7 -8 9 -6 5"},{"THISTLETHWAITE", K_THISTLETHWAITE, 132, 15, 1, "1 2 -3 4 5 -6 -7 8 -9 10 -11 -5 12 -1 6 13 -10 -14 -4 15 -2 9 -8 7 -13 11 14 3 -15 -12"}};
// ---------------------------------------------------------------- whole-number tools, colours, letters
#ifdef DESK
#define HEAP_DMA(n) malloc(n)
#define FAST
#else
#define HEAP_DMA(n) heap_caps_malloc((n), MALLOC_CAP_DMA)
#define FAST IRAM_ATTR
#endif
static void commas(char *o, uint64_t v) { char t[32]; int n = 0; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); int k = 0; for (int i = n - 1; i >= 0; i--) { o[k++] = t[i]; if (i && i % 3 == 0) o[k++] = ','; } o[k] = 0; }
static const char *C1(uint64_t v) { static char b[4][32]; static int i; i = (i + 1) & 3; commas(b[i], v); return b[i]; }
static uint16_t C_GROUND, C_DEEP, C_EX, C_FL, C_BAD, C_OK, C_LIME, C_DIM, C_WHITE, C_INK, C_SOFT, C_RULE;
static uint16_t SHADE[5][64];                                  // five arc colours, each from dim (far) to bright (near)
static void grow_colours(void) {
  C_GROUND = glass(10, 26, 22); C_DEEP = glass(0, 54, 46); C_EX = glass(91, 143, 240); C_FL = glass(232, 112, 60); C_BAD = glass(255, 111, 89); C_OK = glass(95, 211, 166);
  C_LIME = glass(230, 245, 200); C_DIM = glass(40, 64, 58); C_WHITE = glass(255, 255, 255); C_INK = glass(214, 228, 222); C_SOFT = glass(140, 166, 158); C_RULE = glass(26, 52, 46);
  static const int P[5][3] = {{91, 143, 240}, {232, 112, 60}, {230, 245, 200}, {240, 120, 200}, {95, 211, 166}};
  for (int c = 0; c < 5; c++) for (int k = 0; k < 64; k++) { int f = 90 + k * 165 / 63; SHADE[c][k] = glass(P[c][0] * f / 255, P[c][1] * f / 255, P[c][2] * f / 255); } }
static const char FACE_CH[] = "0123456789ABCDEFGHIKLMNOPRSTUVWXY:-!.,/%=+()'?JQZ><*";
static const uint8_t FACE[52][7] = {
  {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31}, {31,2,4,2,1,17,14}, {2,6,10,18,31,2,2},
  {31,16,30,1,1,17,14}, {6,8,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14}, {14,17,17,15,1,2,12},
  {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31},
  {31,16,16,30,16,16,16}, {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14}, {17,18,20,24,20,18,17},
  {16,16,16,16,16,16,31}, {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
  {30,17,17,30,20,18,17}, {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14}, {17,17,17,17,10,10,4},
  {17,17,17,21,21,27,17}, {17,17,10,4,10,17,17}, {17,17,10,4,4,4,4}, {0,12,12,0,12,12,0}, {0,0,0,31,0,0,0}, {4,4,4,4,4,0,4},
  {0,0,0,0,0,12,12}, {0,0,0,0,12,4,8}, {1,1,2,4,8,16,16}, {24,25,2,4,8,19,3}, {0,0,31,0,31,0,0}, {0,4,4,31,4,4,0}, {2,4,8,8,8,4,2},
  {8,4,2,2,2,4,8}, {4,4,8,0,0,0,0}, {14,17,1,2,4,0,4}, {7,2,2,2,2,18,12}, {14,17,17,17,21,18,13}, {31,1,2,4,8,16,31}, {8,4,2,1,2,4,8}, {2,4,8,16,8,4,2}, {0,4,21,14,21,4,0}};
static uint8_t GLYPH[128];
static const char EXTRA_CH[] = "^;_[]|";
static const uint8_t EXTRA[6][7] = {{4, 10, 17, 0, 0, 0, 0}, {0, 12, 12, 0, 12, 4, 8}, {0, 0, 0, 0, 0, 0, 31}, {14, 8, 8, 8, 8, 8, 14}, {14, 2, 2, 2, 2, 2, 14}, {4, 4, 4, 4, 4, 4, 4}};
static const uint8_t *GROW[128];
static void grow_face(void) { for (int i = 0; FACE_CH[i]; i++) GROW[(uint8_t)FACE_CH[i]] = FACE[i]; for (int i = 0; EXTRA_CH[i]; i++) GROW[(uint8_t)EXTRA_CH[i]] = EXTRA[i]; for (int c = 'a'; c <= 'z'; c++) GROW[c] = GROW[c - 32]; }
static uint16_t *OB; static int band_y0;
static void rect(int x0, int y0, int w, int h, uint16_t c) {
  int ya = y0 > band_y0 ? y0 : band_y0, yb = y0 + h < band_y0 + TH ? y0 + h : band_y0 + TH; int xa = x0 < 0 ? 0 : x0, xb = x0 + w > SW ? SW : x0 + w;
  for (int y = ya; y < yb; y++) { uint16_t *o = OB + (y - band_y0) * SW; for (int x = xa; x < xb; x++) o[x] = c; } }
#define NTXT 22
static Txt TXS[NTXT]; static int ntx;
static void say(int x, int y, uint16_t c, const char *fmt, ...) { if (ntx >= NTXT) return; Txt *t = &TXS[ntx++]; t->x = (int16_t)x; t->y = (int16_t)y; t->c = c;
  va_list ap; va_start(ap, fmt); vsnprintf(t->s, sizeof t->s, fmt, ap); va_end(ap);
#ifdef DESK
  if (t->x + 6 * (int)strlen(t->s) - 1 > SW - 2) fprintf(stderr, "WIDE %d: %s\n", (int)strlen(t->s), t->s);
#endif
}
static void draw_text(const Txt *t) { if (t->y > band_y0 + TH || t->y + 7 <= band_y0) return;
  for (int i = 0, x = t->x; t->s[i]; i++, x += 6) { const uint8_t *g = GROW[(uint8_t)t->s[i] & 127]; if (!g) continue;
    for (int r = 0; r < 7; r++) { int y = t->y + r; if (y < band_y0 || y >= band_y0 + TH) continue; uint16_t *o = OB + (y - band_y0) * SW;
      for (int b = 0; b < 5; b++) if ((g[r] >> (4 - b)) & 1) { int xx = x + b; if (xx >= 0 && xx < SW) o[xx] = t->c; } } } }

// ================================================================ the machine (core.h): exact no-pass relaxation and the picture's readings
// core.h  MUSUBI's machine: a closed polygon in whole numbers that relaxes without ever letting a strand pass through another,
// and the readings of its picture (crossings, the determinant, a Fox colouring), all exact. Shared by the sketch and the desk prototype.
#define KMAX 160
static int32_t X[KMAX], Y[KMAX], Z[KMAX], FX[KMAX], FY[KMAX], FZ[KMAX]; static int kn;
static int32_t L0 = 250, KS = 64, KB = 2, KR = 256000, KZ = 0, MAXSTEP = 24;
static int pass_ok, plant_on;                                           // the 4D cut: passing allowed
static int32_t KT_CIRC; static const int16_t *CIRC; static int32_t pass_at = -1, pass_seen;   // a pull toward a circle; where the last pass was
static uint32_t n_moves, n_refused, n_passed;
static int32_t isqrt32u(uint32_t v) { uint32_t r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (int32_t)r; }
static int nx(int i) { return i + 1 == kn ? 0 : i + 1; }
static int pv(int i) { return i ? i - 1 : kn - 1; }
static int64_t orient3(int32_t ax, int32_t ay, int32_t az, int32_t bx, int32_t by, int32_t bz, int32_t cx, int32_t cy, int32_t cz, int32_t dx, int32_t dy, int32_t dz) {
  int64_t ux = bx - ax, uy = by - ay, uz = bz - az, vx = cx - ax, vy = cy - ay, vz = cz - az, wx = dx - ax, wy = dy - ay, wz = dz - az;
  return ux * (vy * wz - vz * wy) - uy * (vx * wz - vz * wx) + uz * (vx * wy - vy * wx); }
// does segment q0-q1 meet triangle A B C? (touching counts as meeting: a refusal is the safe side)
static int seg_tri(int k, const int32_t *A, const int32_t *B, const int32_t *C) {
  int k1 = nx(k);
  int32_t lo, hi;
  lo = X[k] < X[k1] ? X[k] : X[k1]; hi = X[k] ^ X[k1] ^ lo; if (hi < A[0] && hi < B[0] && hi < C[0]) return 0; if (lo > A[0] && lo > B[0] && lo > C[0]) return 0;
  lo = Y[k] < Y[k1] ? Y[k] : Y[k1]; hi = Y[k] ^ Y[k1] ^ lo; if (hi < A[1] && hi < B[1] && hi < C[1]) return 0; if (lo > A[1] && lo > B[1] && lo > C[1]) return 0;
  lo = Z[k] < Z[k1] ? Z[k] : Z[k1]; hi = Z[k] ^ Z[k1] ^ lo; if (hi < A[2] && hi < B[2] && hi < C[2]) return 0; if (lo > A[2] && lo > B[2] && lo > C[2]) return 0;
  int64_t o0 = orient3(A[0], A[1], A[2], B[0], B[1], B[2], C[0], C[1], C[2], X[k], Y[k], Z[k]);
  int64_t o1 = orient3(A[0], A[1], A[2], B[0], B[1], B[2], C[0], C[1], C[2], X[k1], Y[k1], Z[k1]);
  if ((o0 > 0 && o1 > 0) || (o0 < 0 && o1 < 0)) return 0;
  int64_t s1 = orient3(X[k], Y[k], Z[k], X[k1], Y[k1], Z[k1], A[0], A[1], A[2], B[0], B[1], B[2]);
  int64_t s2 = orient3(X[k], Y[k], Z[k], X[k1], Y[k1], Z[k1], B[0], B[1], B[2], C[0], C[1], C[2]);
  int64_t s3 = orient3(X[k], Y[k], Z[k], X[k1], Y[k1], Z[k1], C[0], C[1], C[2], A[0], A[1], A[2]);
  if ((s1 >= 0 && s2 >= 0 && s3 >= 0) || (s1 <= 0 && s2 <= 0 && s3 <= 0)) return 1;
  return 0; }
// may vertex i go to (x, y, z)? Its two edges sweep the triangles (a, p, p') and (b, p, p'); no other edge may meet them
static int move_clear(int i, int32_t x, int32_t y, int32_t z) {
#ifdef MUSUBI_PLANT
  if (plant_on) return 1;                                     // the plant: the no-pass rule switched off
#endif
  int a = pv(i), b = nx(i); int32_t P0[3] = {X[i], Y[i], Z[i]}, P1[3] = {x, y, z}, A[3] = {X[a], Y[a], Z[a]}, B[3] = {X[b], Y[b], Z[b]};
  for (int k = 0; k < kn; k++) { int k1 = nx(k);
    if (k != a && k1 != a && k != i && k1 != i && seg_tri(k, A, P0, P1)) return 0;
    if (k != b && k1 != b && k != i && k1 != i && seg_tri(k, B, P0, P1)) return 0; }
  return 1; }
static int32_t RC = 1600;                                     // repulsion reaches 50 px
static uint32_t n_split, n_merge;
static int32_t WIN = 4;                                       // points closer than this along the curve do not repel (they are the same strand)
static int32_t L_mean; static uint32_t rng = 12345u, HEAT = 0;
static int32_t kick(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (int32_t)(rng % (2 * HEAT + 1)) - (int32_t)HEAT; }
static void relax_forces(void) {
  { int64_t tot = 0; for (int i = 0; i < kn; i++) { int j = nx(i); int32_t dx = X[j] - X[i], dy = Y[j] - Y[i], dz = Z[j] - Z[i]; tot += isqrt32u((uint32_t)(dx * dx + dy * dy + dz * dz)); } L_mean = (int32_t)(tot / kn); }
  for (int i = 0; i < kn; i++) { int a = pv(i), b = nx(i);   // smoothing toward the neighbours' middle, and a weak pull to the plane
    FX[i] = KB * (X[a] + X[b] - 2 * X[i]) / 16; FY[i] = KB * (Y[a] + Y[b] - 2 * Y[i]) / 16; FZ[i] = KB * (Z[a] + Z[b] - 2 * Z[i]) / 16 - KZ * Z[i] / 16; }
  for (int i = 0; i < kn; i++) { int j = nx(i); int32_t dx = X[j] - X[i], dy = Y[j] - Y[i], dz = Z[j] - Z[i];        // springs toward length L0: the length stays
    int32_t len = isqrt32u((uint32_t)(dx * dx + dy * dy + dz * dz)); if (!len) continue; int32_t t = (len - L0) * KS / len;
    int32_t fx = dx * t, fy = dy * t, fz = dz * t; FX[i] += fx; FY[i] += fy; FZ[i] += fz; FX[j] -= fx; FY[j] -= fy; FZ[j] -= fz; }
  for (int i = 0; i < kn; i++) for (int j = i + WIN; j < kn; j++) { if (kn - (j - i) < WIN) continue;               // repulsion, every far pair, falling as the square of the distance
    int32_t dx = X[i] - X[j], dy = Y[i] - Y[j], dz = Z[i] - Z[j];
    int64_t d2 = (int64_t)dx * dx + (int64_t)dy * dy + (int64_t)dz * dz; int32_t d = isqrt32u((uint32_t)(d2 > 0xFFFFFFFF ? 0xFFFFFFFF : d2)); if (d < 8) d = 8;
    int64_t f = ((int64_t)KR << 20) / (d2 * d + 1);                  // KR / d^3, so the force d * f falls as 1/d^2
    int32_t fx = (int32_t)(dx * f >> 10), fy = (int32_t)(dy * f >> 10), fz = (int32_t)(dz * f >> 10);
    FX[i] += fx; FY[i] += fy; FZ[i] += fz; FX[j] -= fx; FY[j] -= fy; FZ[j] -= fz; } }
static int32_t KC = 64, DC = 900;                                // contact: a point pushed from the nearest place on every far segment within DC
static void contact_forces(void) {
  for (int i = 0; i < kn; i++) for (int j = 0; j < kn; j++) { int j1 = nx(j); int dij = i - j; if (dij < 0) dij = -dij; if (dij > kn / 2) dij = kn - dij; if (dij < 3 || (i == j1)) continue;
    int32_t ax = X[j], ay = Y[j], az = Z[j], bx = X[j1] - ax, by = Y[j1] - ay, bz = Z[j1] - az, px = X[i] - ax, py = Y[i] - ay, pz = Z[i] - az;
    int32_t lo, hi; lo = bx < 0 ? bx : 0; hi = bx > 0 ? bx : 0; if (px < lo - DC || px > hi + DC) continue; lo = by < 0 ? by : 0; hi = by > 0 ? by : 0; if (py < lo - DC || py > hi + DC) continue;
    lo = bz < 0 ? bz : 0; hi = bz > 0 ? bz : 0; if (pz < lo - DC || pz > hi + DC) continue;
    int64_t den = (int64_t)bx * bx + (int64_t)by * by + (int64_t)bz * bz; if (!den) continue; int64_t num = (int64_t)px * bx + (int64_t)py * by + (int64_t)pz * bz; if (num < 0) num = 0; if (num > den) num = den;
    int32_t cx = (int32_t)(bx * num / den), cy = (int32_t)(by * num / den), cz = (int32_t)(bz * num / den);   // the nearest place, as an offset from A
    int32_t dx = px - cx, dy = py - cy, dz = pz - cz; uint32_t d2 = (uint32_t)(dx * dx + dy * dy + dz * dz); if (d2 >= (uint32_t)DC * DC) continue;
    int32_t d = isqrt32u(d2); if (d < 4) d = 4; int32_t m = KC * (DC - d) / d;    // grows without bound as the gap closes
    int32_t fx = dx * m / 16, fy = dy * m / 16, fz = dz * m / 16;
    FX[i] += fx; FY[i] += fy; FZ[i] += fz;
    int32_t wb = (int32_t)(num * 256 / den), wa = 256 - wb;                        // the segment takes the push back, shared by where it was met
    FX[j] -= fx * wa / 256; FY[j] -= fy * wa / 256; FZ[j] -= fz * wa / 256; FX[j1] -= fx * wb / 256; FY[j1] -= fy * wb / 256; FZ[j1] -= fz * wb / 256; } }
static int32_t clampm(int32_t v) { return v > MAXSTEP ? MAXSTEP : v < -MAXSTEP ? -MAXSTEP : v; }
// a triangle a-b-c clear of every edge except those touching a, b or c (for splitting an edge or removing a point)
static int tri_clear(int ia, int ib, int ic, const int32_t *A, const int32_t *B, const int32_t *C) {
  for (int k = 0; k < kn; k++) { int k1 = nx(k); if (k == ia || k == ib || k == ic || k1 == ia || k1 == ib || k1 == ic) continue; if (seg_tri(k, A, B, C)) return 0; } return 1; }
static void resample(void) {
  for (int i = 0; i < kn && kn < KMAX - 1; i++) { int j = nx(i); int32_t dx = X[j] - X[i], dy = Y[j] - Y[i], dz = Z[j] - Z[i];
    uint32_t d2 = (uint32_t)(dx * dx + dy * dy + dz * dz); if (d2 <= (uint32_t)(L0 * L0) * 9 / 4) continue;           // longer than 1.5 L0: a new point in the middle
    int32_t mx = X[i] + dx / 2, my = Y[i] + dy / 2, mz = Z[i] + dz / 2;
    int32_t A[3] = {X[i], Y[i], Z[i]}, B[3] = {X[j], Y[j], Z[j]}, M[3] = {mx, my, mz};
    if ((dx | dy | dz) & 1) { if (!tri_clear(i, j, j, A, B, M)) continue; }                     // the bend off the straight edge sweeps (a, b, m)
    memmove(X + i + 2, X + i + 1, (size_t)(kn - i - 1) * 4); memmove(Y + i + 2, Y + i + 1, (size_t)(kn - i - 1) * 4); memmove(Z + i + 2, Z + i + 1, (size_t)(kn - i - 1) * 4);
    X[i + 1] = mx; Y[i + 1] = my; Z[i + 1] = mz; kn++; n_split++; i++; }
  for (int i = 0; i < kn && kn > 12; i++) { int j = nx(i), k = nx(j); int32_t dx = X[j] - X[i], dy = Y[j] - Y[i], dz = Z[j] - Z[i];
    uint32_t d2 = (uint32_t)(dx * dx + dy * dy + dz * dz); if (d2 >= (uint32_t)(L0 * L0) / 4) continue;                // shorter than L0/2: take the point away
    int32_t A[3] = {X[i], Y[i], Z[i]}, B[3] = {X[j], Y[j], Z[j]}, C[3] = {X[k], Y[k], Z[k]};
    if (!tri_clear(i, j, k, A, B, C)) continue;
    memmove(X + j, X + j + 1, (size_t)(kn - j - 1) * 4); memmove(Y + j, Y + j + 1, (size_t)(kn - j - 1) * 4); memmove(Z + j, Z + j + 1, (size_t)(kn - j - 1) * 4); kn--; n_merge++; } }
static void relax_moves(void) {
  for (int i = 0; i < kn; i++) { int32_t kx = kick(), ky = kick(), kz = kick(); int32_t mx = clampm(FX[i] / 64 + kx), my = clampm(FY[i] / 64 + ky), mz = clampm(FZ[i] / 64 + kz); if (!mx && !my && !mz) continue;
    for (int tries = 0; tries < 4; tries++) {
      int32_t x = X[i] + mx, y = Y[i] + my, z = Z[i] + mz;
      if (move_clear(i, x, y, z)) { X[i] = x; Y[i] = y; Z[i] = z; n_moves++; break; }
      if (pass_ok) { X[i] = x; Y[i] = y; Z[i] = z; n_passed++; pass_at = i; pass_seen = 24; break; }
      n_refused++;
      if (tries == 0) {                                      // refused whole: slide, one direction at a time, each checked the same way
        int any = 0; int32_t part[3][3] = {{mx, 0, 0}, {0, my, 0}, {0, 0, mz}};
        for (int q = 0; q < 3; q++) { if (!part[q][0] && !part[q][1] && !part[q][2]) continue; int32_t x2 = X[i] + part[q][0], y2 = Y[i] + part[q][1], z2 = Z[i] + part[q][2];
          if (move_clear(i, x2, y2, z2)) { X[i] = x2; Y[i] = y2; Z[i] = z2; n_moves++; any = 1; } }
        if (any) break; }
      mx /= 2; my /= 2; mz /= 2; if (!mx && !my && !mz) break; } }
  int64_t sx = 0, sy = 0, sz = 0; for (int i = 0; i < kn; i++) { sx += X[i]; sy += Y[i]; sz += Z[i]; }
  int32_t cx = (int32_t)(sx / kn), cy = (int32_t)(sy / kn), cz = (int32_t)(sz / kn); if (cx || cy || cz) for (int i = 0; i < kn; i++) { X[i] -= cx; Y[i] -= cy; Z[i] -= cz; } }
static void circle_forces(void) { if (!KT_CIRC || !CIRC || kn != 120) return;
  for (int i = 0; i < kn; i++) { FX[i] += KT_CIRC * (CIRC[2 * i] - X[i]) / 16; FY[i] += KT_CIRC * (CIRC[2 * i + 1] - Y[i]) / 16; FZ[i] += KT_CIRC * (0 - Z[i]) / 16; } }
static void relax(void) { relax_forces(); contact_forces(); circle_forces(); relax_moves(); }
// ---------------------------------------------------------------- the picture's readings (projection along z: x right, y down; z toward you)
#define CMAX 96
typedef struct { int16_t so, su; int64_t on, od, un, ud; } Cross;   // over and under segment, each with its place along it as on/od, un/ud (od, ud > 0)
static Cross CR[CMAX]; static int ncr, cr_generic, cr_over;
static int64_t orient2(int64_t ax, int64_t ay, int64_t bx, int64_t by, int64_t cx, int64_t cy) { return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax); }
static void read_crossings(void) {
  ncr = 0; cr_generic = 1; cr_over = 0;
  for (int i = 0; i < kn; i++) { int i1 = nx(i);
    for (int j = i + 2; j < kn; j++) { int j1 = nx(j); if (j1 == i) continue;
      int64_t o1 = orient2(X[i], Y[i], X[i1], Y[i1], X[j], Y[j]), o2 = orient2(X[i], Y[i], X[i1], Y[i1], X[j1], Y[j1]);
      if ((o1 > 0 && o2 > 0) || (o1 < 0 && o2 < 0)) continue;
      int64_t o3 = orient2(X[j], Y[j], X[j1], Y[j1], X[i], Y[i]), o4 = orient2(X[j], Y[j], X[j1], Y[j1], X[i1], Y[i1]);
      if ((o3 > 0 && o4 > 0) || (o3 < 0 && o4 < 0)) continue;
      if (!o1 && !o2) {                                                  // on one line: they meet only if their spans overlap
        int ax = X[i] != X[i1]; int32_t a0 = ax ? X[i] : Y[i], a1 = ax ? X[i1] : Y[i1], b0 = ax ? X[j] : Y[j], b1 = ax ? X[j1] : Y[j1];
        if (a0 > a1) { int32_t t = a0; a0 = a1; a1 = t; } if (b0 > b1) { int32_t t = b0; b0 = b1; b1 = t; } if (a1 < b0 || b1 < a0) continue; }
      if (!o1 || !o2 || !o3 || !o4) { cr_generic = 0; continue; }        // touching in the picture: not a generic view; read again next time
      // along i the meeting is at t = o3/D, along j at s = o1/(-D), with D = o3 - o4 = -(o1 - o2), the one cross product
      int64_t D = o3 - o4;
      int64_t h = (int64_t)(Z[i] - Z[j]) * D + (int64_t)(Z[i1] - Z[i]) * o3 + (int64_t)(Z[j1] - Z[j]) * o1;   // (zi - zj) * D
      if (!h) { cr_generic = 0; continue; }
      int i_over = (h > 0) == (D > 0);
      if (ncr >= CMAX) { cr_over = 1; continue; }
      int64_t tn = o3, td = D, sn = o1, sd = -D; if (td < 0) { tn = -tn; td = -td; } if (sd < 0) { sn = -sn; sd = -sd; }
      Cross *c = &CR[ncr++];
      if (i_over) { c->so = (int16_t)i; c->on = tn; c->od = td; c->su = (int16_t)j; c->un = sn; c->ud = sd; }
      else { c->so = (int16_t)j; c->on = sn; c->od = sd; c->su = (int16_t)i; c->un = tn; c->ud = td; } } } }
// places along the curve: (segment, n/d); compare exactly
static int place_cmp(int sa, int64_t na, int64_t da, int sb, int64_t nb, int64_t db) { if (sa != sb) return sa < sb ? -1 : 1; int64_t l = na * db, r = nb * da; return l < r ? -1 : l > r ? 1 : 0; }
// arcs run from under-place to under-place. Each crossing c: over arc, the arc coming in under it, the arc going out.
static int U[CMAX], c_over[CMAX], c_in[CMAX], c_out[CMAX], det_val, det_ok, col_p, col_count, n_reads; static uint8_t arc_col[CMAX], seg_col[KMAX];
static int arc_after(int seg, int64_t n, int64_t d) {          // the arc that contains this place = the first under-place at or after it (cyclic)
  for (int k = 0; k < ncr; k++) { Cross *c = &CR[U[k]]; if (place_cmp(seg, n, d, c->su, c->un, c->ud) <= 0) return k; } return 0; }
static int32_t modp(int64_t v, int32_t p) { int64_t r = v % p; return (int32_t)(r < 0 ? r + p : r); }
static int32_t inv_mod(int32_t a, int32_t p) { int32_t r = 1, e = p - 2, b = a; while (e) { if (e & 1) r = (int32_t)((int64_t)r * b % p); b = (int32_t)((int64_t)b * b % p); e >>= 1; } return r; }
static int32_t MM[CMAX][CMAX];
static void fill_matrix(int32_t p) { int m = ncr; for (int r = 0; r < m; r++) for (int k = 0; k < m; k++) MM[r][k] = 0;
  for (int c = 0; c < m; c++) { MM[c][c_over[c]] = modp(MM[c][c_over[c]] + 2, p); MM[c][c_in[c]] = modp(MM[c][c_in[c]] - 1, p); MM[c][c_out[c]] = modp(MM[c][c_out[c]] - 1, p); } }
static int32_t det_mod(int32_t p) {                          // the determinant of the matrix without its last row and column, mod p
  int m = ncr - 1; if (m <= 0) return 1; fill_matrix(p); int32_t d = 1;
  for (int c = 0; c < m; c++) { int piv = -1; for (int r = c; r < m; r++) if (MM[r][c]) { piv = r; break; } if (piv < 0) return 0;
    if (piv != c) { for (int k = 0; k < m; k++) { int32_t t = MM[c][k]; MM[c][k] = MM[piv][k]; MM[piv][k] = t; } d = p - d; if (d == p) d = 0; }
    d = (int32_t)((int64_t)d * MM[c][c] % p); int32_t iv = inv_mod(MM[c][c], p);
    for (int r = c + 1; r < m; r++) if (MM[r][c]) { int32_t f = (int32_t)((int64_t)MM[r][c] * iv % p); for (int k = c; k < m; k++) MM[r][k] = modp(MM[r][k] - (int64_t)f * MM[c][k], p); } }
  return d; }
static void colour_mod(int32_t p) {                          // a Fox colouring mod p: arcs labelled so that 2*over = in + out at every crossing
  int m = ncr; for (int k = 0; k < m; k++) arc_col[k] = 0; col_count = p; if (m < 2) return;
  int n = m - 1; fill_matrix(p);                              // drop the last row (they depend), fix the last arc's colour at 0
  int pivcol[CMAX], rank = 0; int is_piv[CMAX]; for (int k = 0; k < n; k++) is_piv[k] = -1;
  for (int c = 0; c < n && rank < n; c++) { int piv = -1; for (int r = rank; r < n; r++) if (MM[r][c]) { piv = r; break; } if (piv < 0) continue;
    if (piv != rank) for (int k = 0; k < n; k++) { int32_t t = MM[rank][k]; MM[rank][k] = MM[piv][k]; MM[piv][k] = t; }
    int32_t iv = inv_mod(MM[rank][c], p); for (int k = 0; k < n; k++) MM[rank][k] = (int32_t)((int64_t)MM[rank][k] * iv % p);
    for (int r = 0; r < n; r++) if (r != rank && MM[r][c]) { int32_t f = MM[r][c]; for (int k = 0; k < n; k++) MM[r][k] = modp(MM[r][k] - (int64_t)f * MM[rank][k], p); }
    pivcol[rank] = c; is_piv[c] = rank; rank++; }
  int free_n = n - rank; col_count = p; for (int k = 0; k < free_n; k++) col_count *= p;
  int f0 = -1; for (int c = 0; c < n; c++) if (is_piv[c] < 0) { f0 = c; break; } if (f0 < 0) return;
  int32_t xv[CMAX]; for (int c = 0; c < n; c++) xv[c] = 0; xv[f0] = 1;
  for (int r = 0; r < rank; r++) xv[pivcol[r]] = modp(-(int64_t)MM[r][f0], p);
  for (int c = 0; c < n; c++) arc_col[c] = (uint8_t)xv[c]; arc_col[n] = 0; }
static void read_invariants(void) {
  read_crossings(); if (!cr_generic || cr_over) return;
  n_reads++;
  // under-places in order along the curve
  for (int k = 0; k < ncr; k++) U[k] = k;
  for (int a = 1; a < ncr; a++) { int v = U[a], b = a - 1; while (b >= 0 && place_cmp(CR[U[b]].su, CR[U[b]].un, CR[U[b]].ud, CR[v].su, CR[v].un, CR[v].ud) > 0) { U[b + 1] = U[b]; b--; } U[b + 1] = v; }
  for (int k = 0; k < ncr; k++) { int c = U[k]; c_in[c] = k; c_out[c] = (k + 1) % ncr; c_over[c] = arc_after(CR[c].so, CR[c].on, CR[c].od); }
  if (ncr == 0) { det_val = 1; det_ok = 1; } else {
    int32_t d1 = det_mod(32749), d2 = det_mod(32719); int32_t s1 = d1 > 32749 / 2 ? d1 - 32749 : d1, s2 = d2 > 32719 / 2 ? d2 - 32719 : d2;
    det_ok = s1 == s2; det_val = s1 < 0 ? -s1 : s1; }
  col_p = 0; if (det_ok && det_val > 1) { for (int q = 3; q <= det_val; q += 2) if (det_val % q == 0) { col_p = q; break; } if (!col_p && det_val % 2 == 0) col_p = 2; }
  if (col_p) colour_mod(col_p); else { for (int k = 0; k < ncr; k++) arc_col[k] = 0; col_count = det_val == 1 ? 1 : 0; }
  // each segment takes the colour of the arc at its middle
  for (int s = 0; s < kn; s++) seg_col[s] = ncr ? arc_col[arc_after(s, 1, 2)] : 0; }

// ---------------------------------------------------------------- views: the fewest crossings over 220 whole-number directions, a few tried each frame
static int64_t VU[KMAX], VV[KMAX];
static void view_basis(int a, int b, int c, int64_t *u, int64_t *v) { if (!a && !b) { u[0] = 1; u[1] = 0; u[2] = 0; v[0] = 0; v[1] = 1; v[2] = 0; return; }
  u[0] = b; u[1] = -a; u[2] = 0; v[0] = (int64_t)a * c; v[1] = (int64_t)b * c; v[2] = -((int64_t)a * a + (int64_t)b * b); }
static int crossings_dir(int a, int b, int c) {
  int64_t u[3], v[3]; view_basis(a, b, c, u, v);
  for (int i = 0; i < kn; i++) { VU[i] = u[0] * X[i] + u[1] * Y[i] + u[2] * Z[i]; VV[i] = v[0] * X[i] + v[1] * Y[i] + v[2] * Z[i]; }
  int n = 0;
  for (int i = 0; i < kn; i++) { int i1 = nx(i); for (int j = i + 2; j < kn; j++) { int j1 = nx(j); if (j1 == i) continue;
    int64_t o1 = orient2(VU[i], VV[i], VU[i1], VV[i1], VU[j], VV[j]), o2 = orient2(VU[i], VV[i], VU[i1], VV[i1], VU[j1], VV[j1]); if ((o1 > 0 && o2 > 0) || (o1 < 0 && o2 < 0)) continue;
    int64_t o3 = orient2(VU[j], VV[j], VU[j1], VV[j1], VU[i], VV[i]), o4 = orient2(VU[j], VV[j], VU[j1], VV[j1], VU[i1], VV[i1]); if ((o3 > 0 && o4 > 0) || (o3 < 0 && o4 < 0)) continue;
    if (!o1 && !o2) continue; if (!o1 || !o2 || !o3 || !o4) { n += 1000; continue; }       // touching: not a clean view
    n++; } }
  return n; }
#define NDIRS_MAX 420
static int8_t DIRS[NDIRS_MAX][3]; static int ndirs, dir_i, best_n, best_a, best_b, best_c, best_round_n;
static void grow_dirs(void) { ndirs = 0; for (int a = -4; a <= 4; a++) for (int b = -4; b <= 4; b++) for (int c = 0; c <= 4; c++) { if (!a && !b && !c) continue; if (c == 0 && (b < 0 || (b == 0 && a < 0))) continue;
    int g = a < 0 ? -a : a, h = b < 0 ? -b : b; while (h) { int t = g % h; g = h; h = t; } h = c; while (h) { int t = g % h; g = h; h = t; } if (g != 1 || ndirs >= NDIRS_MAX) continue;   // one per line through the centre
    DIRS[ndirs][0] = (int8_t)a; DIRS[ndirs][1] = (int8_t)b; DIRS[ndirs][2] = (int8_t)c; ndirs++; } }
static int round_best;
static void views_step(int k) { for (int q = 0; q < k; q++) { int a = DIRS[dir_i][0], b = DIRS[dir_i][1], c = DIRS[dir_i][2]; int n = crossings_dir(a, b, c);
    if (n < round_best) { round_best = n; if (n <= best_n) { best_n = n; best_a = a; best_b = b; best_c = c; } }
    if (++dir_i >= ndirs) { dir_i = 0; best_round_n = round_best; best_n = round_best; round_best = 1 << 30; } } }

// ================================================================ the scenes
enum { S_TREFOIL, S_EIGHT, S_FAKE, S_GOERITZ, S_FOURD, NS };
static const int SC_KNOT[NS] = {0, 2, 1, 3, 0};             // index into KNOTS: TREFOIL, FAKE TREFOIL, FIGURE EIGHT, GOERITZ, THISTLETHWAITE
static int show_best;
static const int SC_ITERS[NS] = {900, 900, 1400, 3200, 1400};
static int scene, sc_it, sc_hold, held, ghost = 1, iters_per_frame = 2; static uint32_t frame_n;
static int det0, ncr0, nudged, nudge_refused, solved_at, passed_at_change, det_changed_at; static int lamp[4];
static int32_t dscale = 1, dcx, dcy;                          // the glass's own fit (display only)
static void load_knot(int which) {
  const KnotSrc *k = &KNOTS[which]; kn = k->n; for (int i = 0; i < kn; i++) { X[i] = k->pts[3 * i]; Y[i] = k->pts[3 * i + 1]; Z[i] = k->pts[3 * i + 2]; }
  nudged = nudge_refused = 0;                                 // a one-unit nudge breaks exact coincidences in the picture; each nudge is a move, checked like any other
  for (int i = 0; i < kn; i++) { int32_t x = X[i] + (i * 7 % 3) - 1, y = Y[i] + (i * 5 % 3) - 1; if (move_clear(i, x, y, Z[i])) { X[i] = x; Y[i] = y; nudged++; } else nudge_refused++; }
  n_moves = n_refused = n_passed = 0; rng = 12345u + (uint32_t)which; }
static void scene_begin(int s) {
  scene = s; sc_it = 0; sc_hold = 0; pass_ok = s == S_FOURD; KT_CIRC = s == S_FOURD ? 24 : 0;
#ifdef MUSUBI_PLANT
  plant_on = s == S_TREFOIL; if (plant_on) KT_CIRC = 24;
#endif
 CIRC = CIRCLE120; pass_at = -1; pass_seen = 0; load_knot(SC_KNOT[s]);
  read_invariants(); det0 = det_val; ncr0 = ncr; solved_at = -1; det_changed_at = -1;
  dir_i = 0; best_n = 1 << 30; round_best = 1 << 30; best_round_n = -1; best_a = 0; best_b = 0; best_c = 1; }
static void scene_frame(void) {
  if (sc_it < SC_ITERS[scene]) { for (int k = 0; k < iters_per_frame && sc_it < SC_ITERS[scene]; k++, sc_it++) { HEAT = sc_it < SC_ITERS[scene] * 3 / 4 ? 32 : 0; relax(); } }
  else sc_hold++;
  read_invariants();
  if (scene == S_FOURD && det_ok && det_val != det0 && det_changed_at < 0) det_changed_at = sc_it;
  views_step(scene == S_GOERITZ ? 3 : 4);
  if ((scene == S_FAKE) && best_n == 0 && solved_at < 0) solved_at = sc_it;
  if (scene == S_FOURD && best_n == 0 && solved_at < 0) solved_at = sc_it; }
static int scene_done(void) { return sc_it >= SC_ITERS[scene] && sc_hold >= 120; }

// ================================================================ the glass: the knot as a tube with gaps at the crossings, coloured by its arcs
#define KY0 14
#define KY1 172
static int16_t ZB[SW * TH];
typedef struct { int32_t x0, y0, x1, y1, z; uint8_t c; } Seg;     // screen sixteenths, depth in px
static Seg SG[KMAX];
static int32_t PX[KMAX], PY[KMAX], PZ[KMAX];
static void fit_display(void) {
  show_best = (scene == S_FAKE || scene == S_FOURD) && solved_at >= 0 && best_n == 0;
  if (show_best) { int64_t u[3], v[3]; view_basis(best_a, best_b, best_c, u, v); int32_t ul = isqrt32u((uint32_t)(u[0] * u[0] + u[1] * u[1] + u[2] * u[2])), vl = isqrt32u((uint32_t)(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])), dl = isqrt32u((uint32_t)(best_a * best_a + best_b * best_b + best_c * best_c));
    if (!ul) ul = 1; if (!vl) vl = 1; if (!dl) dl = 1;
    for (int i = 0; i < kn; i++) { PX[i] = (int32_t)((u[0] * X[i] + u[1] * Y[i] + u[2] * Z[i]) / ul); PY[i] = (int32_t)((v[0] * X[i] + v[1] * Y[i] + v[2] * Z[i]) / vl); PZ[i] = (int32_t)(((int64_t)best_a * X[i] + (int64_t)best_b * Y[i] + (int64_t)best_c * Z[i]) / dl); } }
  else for (int i = 0; i < kn; i++) { PX[i] = X[i]; PY[i] = Y[i]; PZ[i] = Z[i]; }
  int32_t lo_x = 1 << 30, hi_x = -(1 << 30), lo_y = 1 << 30, hi_y = -(1 << 30);
  for (int i = 0; i < kn; i++) { if (PX[i] < lo_x) lo_x = PX[i]; if (PX[i] > hi_x) hi_x = PX[i]; if (PY[i] < lo_y) lo_y = PY[i]; if (PY[i] > hi_y) hi_y = PY[i]; }
  int32_t w = hi_x - lo_x + 1, h = hi_y - lo_y + 1, s1 = w * 16 / 296, s2 = h * 16 / (KY1 - KY0 - 12), s = s1 > s2 ? s1 : s2; if (s < 1) s = 1;
  dscale = dscale + (s - dscale) / 4 + (s > dscale ? 1 : s < dscale ? -1 : 0); if (dscale < 1) dscale = 1; dcx = (lo_x + hi_x) / 2; dcy = (lo_y + hi_y) / 2;
  int32_t zlo = 1 << 30, zhi = -(1 << 30); for (int i = 0; i < kn; i++) { if (PZ[i] < zlo) zlo = PZ[i]; if (PZ[i] > zhi) zhi = PZ[i]; } int32_t zr = zhi - zlo + 1;
  if (zr < 6400) { zlo -= (6400 - zr) / 2; zr = 6400; }       // a nearly flat curve keeps nearly one shade (so its own halos do not cut it)
  for (int i = 0; i < kn; i++) { int j = nx(i); Seg *g = &SG[i];
    g->x0 = 160 * 16 + (PX[i] - dcx) * 256 / dscale; g->y0 = ((KY0 + KY1) / 2) * 16 + (PY[i] - dcy) * 256 / dscale; g->x1 = 160 * 16 + (PX[j] - dcx) * 256 / dscale; g->y1 = ((KY0 + KY1) / 2) * 16 + (PY[j] - dcy) * 256 / dscale;
    g->z = (int32_t)(((int64_t)(PZ[i] + PZ[j]) / 2 - zlo) * 63 / zr); g->c = (uint8_t)(scene == S_GOERITZ || col_p == 0 ? 0 : seg_col[i] % 5); } }
static void knot_band(void) {
  for (int k = 0; k < SW * TH; k++) ZB[k] = -32768;
  for (int s = 0; s < kn; s++) { const Seg *g = &SG[s];
    int32_t ya = (g->y0 < g->y1 ? g->y0 : g->y1) / 16 - 5, yb = (g->y0 > g->y1 ? g->y0 : g->y1) / 16 + 5; if (yb < band_y0 || ya >= band_y0 + TH) continue;
    int32_t xa = (g->x0 < g->x1 ? g->x0 : g->x1) / 16 - 5, xb = (g->x0 > g->x1 ? g->x0 : g->x1) / 16 + 5;
    int32_t dx = g->x1 - g->x0, dy = g->y1 - g->y0; int64_t l2 = (int64_t)dx * dx + (int64_t)dy * dy;
    int y0 = ya < band_y0 ? band_y0 : ya, y1 = yb >= band_y0 + TH ? band_y0 + TH - 1 : yb; if (y0 < KY0) y0 = KY0; if (y1 >= KY1) y1 = KY1 - 1;
    for (int y = y0; y <= y1; y++) { uint16_t *o = OB + (y - band_y0) * SW; int16_t *zb = ZB + (y - band_y0) * SW;
      for (int x = xa < 0 ? 0 : xa; x <= xb && x < SW; x++) { int32_t px = x * 16 + 8 - g->x0, py = y * 16 + 8 - g->y0; int64_t t = l2 ? ((int64_t)px * dx + (int64_t)py * dy) : 0; if (t < 0) t = 0; if (t > l2) t = l2;
        int32_t ex = px - (int32_t)(l2 ? dx * t / l2 : 0), ey = py - (int32_t)(l2 ? dy * t / l2 : 0); int32_t d2 = ex * ex + ey * ey;
        if (d2 < 36 * 16 * 16 / 4 * 4 / 4 * 4 / 4) { }
        if (d2 < 5 * 5 * 256) {                               // within the halo
          int16_t depth = (int16_t)(d2 < 2 * 2 * 256 + 128 ? g->z * 4 : g->z * 4 - 24);
          if (depth > zb[x]) { zb[x] = depth; o[x] = d2 < 2 * 2 * 256 + 128 ? SHADE[g->c][g->z] : C_GROUND; } } } } } }
// the best view, small: thin lines in the corner, the exact projection scaled to fit
#define IX 236
#define IY 16
#define IW 80
#define IH 56
static int16_t IVX[KMAX], IVY[KMAX];
static void fit_inset(void) { int64_t u[3], v[3]; view_basis(best_a, best_b, best_c, u, v); int64_t lu = 1LL << 62, hu = -(1LL << 62), lv = 1LL << 62, hv = -(1LL << 62);
  for (int i = 0; i < kn; i++) { VU[i] = u[0] * X[i] + u[1] * Y[i] + u[2] * Z[i]; VV[i] = v[0] * X[i] + v[1] * Y[i] + v[2] * Z[i]; if (VU[i] < lu) lu = VU[i]; if (VU[i] > hu) hu = VU[i]; if (VV[i] < lv) lv = VV[i]; if (VV[i] > hv) hv = VV[i]; }
  int64_t w = hu - lu + 1, h = hv - lv + 1; for (int i = 0; i < kn; i++) { IVX[i] = (int16_t)(IX + 4 + (VU[i] - lu) * (IW - 8) / w); IVY[i] = (int16_t)(IY + 4 + (VV[i] - lv) * (IH - 8) / h); } }
static void inset_band(void) { if (band_y0 + TH <= IY || band_y0 >= IY + IH) return;
  rect(IX, IY, IW, IH, C_DEEP);
  for (int i = 0; i < kn; i++) { int j = nx(i); int x0 = IVX[i], y0 = IVY[i], x1 = IVX[j], y1 = IVY[j]; int n = (x1 > x0 ? x1 - x0 : x0 - x1) + (y1 > y0 ? y1 - y0 : y0 - y1) + 1;
    for (int k = 0; k <= n; k++) { int x = x0 + (x1 - x0) * k / n, y = y0 + (y1 - y0) * k / n; if (y >= band_y0 && y < band_y0 + TH && x >= 0 && x < SW) OB[(y - band_y0) * SW + x] = best_n == 0 ? C_OK : C_INK; } } }
static void strip_band(void) {
  rect(0, 228, SW, 12, C_DEEP);
  for (int i = 0; i < NS; i++) rect(6 + i * 14, 231, 10, 6, i == scene ? C_LIME : C_DIM);
  if (held) rect(80, 231, 6, 6, C_WHITE);
  for (int i = 0; i < 4; i++) { if (lamp[i] < 0) continue; uint16_t c = lamp[i] == 1 ? C_OK : lamp[i] == 0 ? C_BAD : C_DIM; rect(SW - 16 - (3 - i) * 16, 230, 12, 8, c); } }

// ---------------------------------------------------------------- the words and numbers
#define LY(i) (176 + 9 * (i))
static void compose(void) {
  ntx = 0; for (int i = 0; i < 4; i++) lamp[i] = -1;
  const KnotSrc *k = &KNOTS[SC_KNOT[scene]];
  int view_seen = best_round_n >= 0 || best_n < (1 << 30) / 2;
  say(4, 2, C_LIME, "%s", scene == S_FOURD ? "TREFOIL, STRANDS ALLOWED TO PASS (AS IN 4D)" : scene == S_FAKE ? "A TREFOIL WITH ONE CROSSING CHANGED" : scene == S_GOERITZ ? "GOERITZ'S HARD UNKNOT (1934), 11 CROSSINGS" : k->name);
  say(IX, IY + IH + 2, C_SOFT, "BEST VIEW %s", view_seen && best_n < 1000 ? C1((uint64_t)best_n) : "-");
  const char *det_s = det_ok ? C1((uint64_t)det_val) : "-";
  if (scene == S_TREFOIL || scene == S_EIGHT) {
    say(4, LY(0), C_INK, "CROSSINGS SEEN %d   DETERMINANT |A(-1)| = %s", ncr, det_s);
    say(4, LY(1), C_INK, "%d-COLOURINGS: %s  (ARCS: 2*OVER = IN + OUT MOD %d)", col_p, C1((uint64_t)col_count), col_p);
    say(4, LY(2), C_SOFT, "THE PICTURE CHANGES; THESE NUMBERS NEVER DO.");
    say(4, LY(3), C_SOFT, "MOVES %s, REFUSED (A STRAND IN THE WAY) %s", C1(n_moves), C1(n_refused));
    say(4, LY(5), C_OK, "DETERMINANT %d, NOT 1: KNOTTED, BY AN INVARIANT.", det0);
    lamp[0] = det_ok && det_val == det0; lamp[1] = col_count > col_p; }
  else if (scene == S_FAKE) {
    if (show_best) say(4, LY(0), C_INK, "CROSSINGS SEEN 0 (FROM ABOVE %d)   DETERMINANT %s", ncr, det_s); else say(4, LY(0), C_INK, "CROSSINGS SEEN %d   DETERMINANT %s (1 CANNOT DECIDE)", ncr, det_s);
    say(4, LY(1), C_SOFT, "EVERY MOVE CHECKED: NO STRAND THROUGH ANOTHER");
    say(4, LY(2), C_SOFT, "MOVES %s, REFUSED %s", C1(n_moves), C1(n_refused));
    say(4, LY(3), C_SOFT, "SEARCHING %d DIRECTIONS FOR A VIEW WITH NONE", ndirs);
    if (solved_at >= 0) { say(4, LY(4), C_INK, "TURNED TO LOOK ALONG (%d,%d,%d): NO CROSSINGS", best_a, best_b, best_c); say(4, LY(5), C_OK, "A WITNESS, NOT AN INVARIANT: THE UNKNOT."); }
    else say(4, LY(5), C_DIM, "NOT YET SEEN WITHOUT CROSSINGS");
    lamp[0] = det_ok && det_val == 1; lamp[1] = solved_at >= 0 ? 1 : 2; }
  else if (scene == S_GOERITZ) {
    say(4, LY(0), C_INK, "CROSSINGS SEEN %d (DIAGRAM %d)   DETERMINANT %s", ncr, k->crossings, det_s);
    say(4, LY(1), C_SOFT, "HARD: ITS DIAGRAM MUST GROW BEFORE IT SHRINKS");
    say(4, LY(2), C_SOFT, "MOVES %s, REFUSED %s", C1(n_moves), C1(n_refused));
    say(4, LY(3), C_INK, "FEWEST CROSSINGS FROM ANY OF %d VIEWS: %s", ndirs, view_seen && best_n < 1000 ? C1((uint64_t)best_n) : "-");
    say(4, LY(4), C_SOFT, "A FLOW THAT ONLY GOES DOWNHILL STALLS HERE TOO:");
    say(4, LY(5), C_FL, "NOT UNTIED HERE. HARD IS NOT ONLY IN THE DIAGRAM.");
    lamp[0] = det_ok && det_val == 1; lamp[1] = 2; }
  else {
    say(4, LY(0), C_INK, "CROSSINGS SEEN %d   DETERMINANT %s (WAS %d)", ncr, det_s, det0);
    say(4, LY(1), C_SOFT, "PULLED TO A CIRCLE. PASSES ALLOWED: %s", C1(n_passed));
    say(4, LY(2), C_SOFT, "A PASS IS A CROSSING CHANGE; IN 4D, NO MEETING");
    if (det_changed_at >= 0) say(4, LY(3), C_BAD, "DETERMINANT CHANGED AT MOVE %s: A NEW KNOT", C1((uint64_t)det_changed_at));
    if (solved_at >= 0) say(4, LY(4), C_FL, "NOW SEEN WITH 0 CROSSINGS: UNTIED BY PASSING");
    say(4, LY(5), C_INK, "KNOTTED IS (CURVE, SPACE, NO PASSING), NOT CURVE.");
    lamp[0] = det_changed_at >= 0 ? 0 : 1; lamp[1] = solved_at >= 0 ? 0 : 2; }
  if (!det_ok) lamp[3] = 2; }

// ---------------------------------------------------------------- hands (board only)
#ifdef ON_BOARD
static int pa, pb, pc, pp;
static void hands(void) { int a = !digitalRead(PIN_A), b = !digitalRead(PIN_B), c = !digitalRead(PIN_C), p = !digitalRead(PIN_JSW);
  if (a && !pa) { ghost = 0; scene_begin((scene + 1) % NS); }
  if (b && !pb) { pass_ok = !pass_ok; }                       // let strands pass (or not) in any scene
  if (c && !pc) held = !held;
  if (p && !pp) scene_begin(scene);
  pa = a; pb = b; pc = c; pp = p; }
#endif

// ---------------------------------------------------------------- the frame
static uint16_t *RB[2]; static uint32_t wire_print, f_tiles, c_world, c_draw, slot_n;
#ifdef DESK
static uint16_t SHOWN[NTY][SW * TH];
#endif
static void FAST send_band(int b, uint16_t *rb) {
#ifndef ON_BOARD
  uint32_t h = 0x811c9dc5u; const uint32_t *q = (const uint32_t *)rb; for (int k = 0; k < SW * TH / 2; k++) { h = (h ^ q[k]) * 0x01000193u; h ^= h >> 15; }
  wire_print = (wire_print ^ h) * 0x01000193u;
#endif
#ifdef DESK
  memcpy(SHOWN[b], rb, sizeof SHOWN[b]);
#endif
  window(0, SW - 1, b * TH, b * TH + TH - 1); pix(rb, SW * TH * 2); f_tiles++; }
static void pass_band(void) { if (pass_seen <= 0 || pass_at < 0 || pass_at >= kn) return; const Seg *g = &SG[pass_at]; int x = g->x0 / 16, y = g->y0 / 16;
  for (int r = 6; r <= 7; r++) for (int a = -r; a <= r; a++) { int pts[4][2] = {{x + a, y - r}, {x + a, y + r}, {x - r, y + a}, {x + r, y + a}};
    for (int q = 0; q < 4; q++) { int px = pts[q][0], py = pts[q][1]; if (py >= band_y0 && py < band_y0 + TH && px >= 0 && px < SW && py >= KY0 && py < KY1) OB[(py - band_y0) * SW + px] = C_BAD; } } }
static void band(void) { for (int k = 0; k < SW * TH; k++) OB[k] = C_GROUND; knot_band(); pass_band(); inset_band(); for (int i = 0; i < ntx; i++) draw_text(&TXS[i]); if (band_y0 + TH > 228) strip_band(); }
void frame(void) {
  uint32_t c0 = cyc(); f_bytes = 0; f_tiles = 0;
#ifdef ON_BOARD
  hands();
#endif
  if (!held) { scene_frame(); if (pass_seen > 0) pass_seen--; }
  if (scene_done() && !held && ghost) scene_begin((scene + 1) % NS);
  compose(); fit_display(); fit_inset();
  uint32_t c1 = cyc(); wire_print = 0x811c9dc5u;
  for (int b = 0; b < NTY; b++) { band_y0 = b * TH; int s = (int)(slot_n++ & 1); OB = RB[s]; m_wait(s); band(); send_band(b, OB); m_fence(s); }
  uint32_t c2 = cyc(); c_world = c1 - c0; c_draw = c2 - c1; frame_n++; }
static uint32_t glass_print(void) { return wire_print; }
static void say_line(char *b, int n) { snprintf(b, n, "scene %d it %d n %d cross %d det %d ok %d col %d best %d moves %lu refused %lu passed %lu", scene, sc_it, kn, ncr, det_val, det_ok, col_count, best_n > 999999 ? -1 : best_n, (unsigned long)n_moves, (unsigned long)n_refused, (unsigned long)n_passed); }
// boot: each knot as loaded (after its checked nudge), read from its own polygon
static char checks_line[300];
static void boot_checks(void) { int k = 0; k += snprintf(checks_line + k, sizeof checks_line - k, "CHECKS");
  for (int w = 0; w < 5; w++) { load_knot(w); read_invariants(); k += snprintf(checks_line + k, sizeof checks_line - k, " %s:%d/%d/%d", KNOTS[w].name, ncr, det_ok ? det_val : -1, nudge_refused); } }
#ifdef DESK
static uint32_t desk_expected_print(void) { uint32_t h = 0x811c9dc5u;
  for (int b = 0; b < NTY; b++) for (int k = 0; k < SW * TH; k++) { uint16_t v = SHOWN[b][k]; v = (uint16_t)((v >> 8) | (v << 8)); h = (h ^ (v & 255)) * 0x01000193u; h = (h ^ (v >> 8)) * 0x01000193u; } return h; }
static void desk_line(void) { char b[200]; say_line(b, sizeof b); printf("%s", b); }
static void desk_books(void) { printf("%s\n", checks_line); }
#endif
void setup(void) {
#if !defined(DESK) && FRAMES > 0
  Serial0.begin(921600);
#elif defined(ON_BOARD)
  Serial.begin(115200); delay(300);
#endif
  STAGE("MUSUBI 1 boot\n");
  for (int i = 0; i < 2; i++) RB[i] = (uint16_t *)HEAP_DMA(SW * TH * 2);
  grow_colours(); grow_face(); grow_dirs(); boot_checks(); STAGE("%s\n", checks_line);
#ifdef ON_BOARD
  pinMode(PIN_A, INPUT_PULLUP); pinMode(PIN_B, INPUT_PULLUP); pinMode(PIN_C, INPUT_PULLUP); pinMode(PIN_JSW, INPUT_PULLUP);
#endif
  panel_begin(); scene_begin(S_TREFOIL); }
#ifndef DESK
static uint32_t rep_n, rep_sum, rep_max, last_us;
void loop(void) {
#if FRAMES == 0 && !defined(MOUTH_FIFO)
  uint32_t now = micros(), us = last_us ? now - last_us : 0; last_us = now;
#endif
  frame();
#if FRAMES > 0
  { char b[200]; say_line(b, sizeof b); Serial0.printf("F %u glass %08x world %u draw %u bytes %u %s\n", (unsigned)frame_n, (unsigned)glass_print(), (unsigned)c_world, (unsigned)c_draw, (unsigned)f_bytes, b); }
  if (frame_n >= FRAMES) { m_wait_all(); Serial0.printf("%s\n", checks_line); Serial0.printf("STACK free %u words\n", (unsigned)uxTaskGetStackHighWaterMark(NULL)); Serial0.printf("HEAP free %u\n", (unsigned)ESP.getFreeHeap()); Serial0.printf("DONE\n"); while (1) delay(1000); }
#elif defined(ON_BOARD)
  if (us) { rep_sum += us; if (us > rep_max) rep_max = us; }
  if (++rep_n >= 100) { Serial.printf("MUSUBI REAL frame avg %u us worst %u us | scene %d crossings %d det %d best view %d\n", (unsigned)(rep_sum / rep_n), (unsigned)rep_max, scene, ncr, det_val, best_n); rep_n = 0; rep_sum = 0; rep_max = 0; }
#endif
}
#endif
