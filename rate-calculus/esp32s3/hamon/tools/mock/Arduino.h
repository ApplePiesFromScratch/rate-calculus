// mock Arduino.h for the desk run of the board's code (bus_test.cpp). Pins and waits do nothing; the bus is modelled.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define HIGH 1
#define LOW 0
#define INPUT 1
#define OUTPUT 3
#define INPUT_PULLUP 5
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline int digitalRead(int) { return 1; }
inline void delay(uint32_t) {}
inline void delayMicroseconds(uint32_t) {}
inline int analogRead(int) { return 4095; }
inline uint32_t millis(void) { static uint32_t m; return m += 40; }
inline void rgbLedWrite(int, int, int, int) {}
struct MockSerial { void begin(int) {} void setTxTimeoutMs(int) {} int availableForWrite() { return 4096; } void println(const char *s) { printf("    serial: %s\n", s); } };
static MockSerial Serial;
