// mock gpio_reg.h for the desk: register writes go to a pretend panel on the bus (bus_test.cpp)
#pragma once
#include <stdint.h>
#define GPIO_OUT_W1TS_REG 1
#define GPIO_OUT_W1TC_REG 2
#define GPIO_IN_REG 3
void mock_reg_write(int r, uint32_t v); uint32_t mock_reg_read(int r);
#define REG_WRITE(r, v) mock_reg_write((r), (v))
#define REG_READ(r) mock_reg_read(r)
