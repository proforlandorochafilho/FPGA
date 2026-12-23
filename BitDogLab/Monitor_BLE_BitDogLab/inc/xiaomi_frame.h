#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Sonda L1: somente quadros pequenos de negociacao, nao transporte geral. */
enum { XFRAME_HEADER=8, XFRAME_LIMIT=512, XFRAME_START_SIZE=30 };
typedef void (*xframe_cb)(uint8_t tipo, uint8_t seq, const uint8_t *payload, size_t n);
typedef struct {
    uint8_t buf[XFRAME_LIMIT+XFRAME_HEADER];
    size_t len;
    unsigned crc_errors, format_errors, frames;
} xframe_rx_t;
typedef struct {
    bool version_known, mps_known, window_known, timeout_known, tlv_ok;
    uint8_t version[3];
    uint16_t mps, window, timeout_ms;
} xframe_config_t;
uint16_t xframe_crc(const uint8_t *p,size_t n);
size_t xframe_make(uint8_t *out,size_t cap,uint8_t tipo,uint8_t seq,const uint8_t *p,size_t n);
size_t xframe_start(uint8_t out[XFRAME_START_SIZE]);
void xframe_rx_reset(xframe_rx_t *r);
void xframe_rx_feed(xframe_rx_t *r,const uint8_t *p,size_t n,xframe_cb cb);
bool xframe_start_response(const uint8_t *p,size_t n,xframe_config_t *cfg);
