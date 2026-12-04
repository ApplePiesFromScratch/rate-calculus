// mock Arduino.h for the desk run of YADO's board code (bus_test.cpp). Pins and waits do nothing; the bus is modelled.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#define HIGH 1
#define LOW 0
#define INPUT 1
#define OUTPUT 3
#define INPUT_PULLUP 5
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
int mock_digital_read(int pin);                 // the desk run decides when BOOT is pressed
inline int digitalRead(int p) { return mock_digital_read(p); }
inline void delay(uint32_t) {}
inline void delayMicroseconds(uint32_t) {}
inline int analogRead(int) { return 4095; }
inline uint32_t millis(void) { static uint32_t m; return m += 40; }
inline void rgbLedWrite(int, int, int, int) {}
inline bool psramFound(void) { return true; }
inline void *ps_malloc(size_t n) { return calloc(1, n); }
struct MockSerial { const char *in = ""; std::string out; void begin(int) {} void setTxTimeoutMs(int) {} int availableForWrite() { return 64; }
  explicit operator bool() const { return connected; } bool connected = true; int available() { return *in ? 1 : 0; } int read() { return *in ? (uint8_t)*in++ : -1; } size_t write(const uint8_t *b, size_t n) { out.append((const char *)b, n); return n; } };
static MockSerial Serial;
