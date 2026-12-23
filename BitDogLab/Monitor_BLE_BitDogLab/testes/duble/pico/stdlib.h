#pragma once
#include <stdint.h>
extern uint32_t relogio;
static inline uint32_t get_absolute_time(void) { return relogio; }
static inline uint32_t to_ms_since_boot(uint32_t x) { return x; }

int getchar_timeout_us(uint32_t timeout_us);
