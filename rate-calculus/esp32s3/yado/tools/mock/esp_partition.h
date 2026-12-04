// mock esp_partition.h: one data partition held in RAM, NOR rules (a write can only clear bits)
#pragma once
#include <stdint.h>
#include <string.h>
#include <vector>
typedef struct { const char *label; uint32_t size; } esp_partition_t;
enum { ESP_PARTITION_TYPE_DATA = 1, ESP_PARTITION_SUBTYPE_DATA_FAT = 0x81, ESP_PARTITION_SUBTYPE_DATA_SPIFFS = 0x82 };
static std::vector<uint8_t> MOCK_PART(1024 * 1024, 0xFF); static esp_partition_t MOCK_P = {"ffat", 1024 * 1024};
inline const esp_partition_t *esp_partition_find_first(int, int, const char *) { return &MOCK_P; }
inline int esp_partition_read(const esp_partition_t *, size_t off, void *b, size_t n) { memcpy(b, &MOCK_PART[off], n); return 0; }
inline int esp_partition_write(const esp_partition_t *, size_t off, const void *b, size_t n) { for (size_t i = 0; i < n; i++) MOCK_PART[off + i] &= ((const uint8_t *)b)[i]; return 0; }
inline int esp_partition_erase_range(const esp_partition_t *, size_t off, size_t n) { memset(&MOCK_PART[off], 0xFF, n); return 0; }
