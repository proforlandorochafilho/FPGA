#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef uint32_t absolute_time_t;
extern uint32_t fake_ms;
static inline absolute_time_t get_absolute_time(void){return fake_ms;}
static inline uint32_t to_ms_since_boot(absolute_time_t t){return t;}
