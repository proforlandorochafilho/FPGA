#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// Bluetooth Battery Level (UUID 0x2A19), valor de um byte entre 0 e 100.
bool bateria_percentual(const uint8_t *p, size_t n, uint8_t *porcentagem);
