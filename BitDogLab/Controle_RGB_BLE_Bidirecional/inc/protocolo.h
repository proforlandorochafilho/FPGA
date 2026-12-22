#ifndef PROTOCOLO_H
#define PROTOCOLO_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "controle_rgb.h"
#define RGB_FRAME_SIZE 12u
#define RGB_VERSION 1u
#define RGB_TX_MS 50u
#define RGB_TIMEOUT_MS 500u
typedef struct {
    bool valid;
    uint16_t seq;
    uint32_t stamp;
    controle_rgb_t state;
} rgb_rx_t;
void rgb_encode(uint8_t out[RGB_FRAME_SIZE], uint8_t role, uint32_t pair,
                uint16_t seq, const controle_rgb_t *state);
bool rgb_accept(rgb_rx_t *rx, const uint8_t *data, size_t size,
                uint8_t expected_role, uint32_t pair, uint32_t now);
bool rgb_fresh(const rgb_rx_t *rx, uint32_t now);
controle_rgb_t rgb_output(const rgb_rx_t *rx, uint32_t now);
#endif
