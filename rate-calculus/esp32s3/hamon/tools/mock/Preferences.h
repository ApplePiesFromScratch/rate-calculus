#pragma once
#include <stdint.h>
#include <stddef.h>
struct Preferences { bool begin(const char *, bool) { return true; } void clear() {} void putUChar(const char *, uint8_t) {}
  uint8_t getUChar(const char *, uint8_t d) { return d; } bool isKey(const char *) { return true; }
  size_t putBytes(const char *, const void *, size_t n) { return n; } size_t getBytes(const char *, void *, size_t) { return 0; } };
