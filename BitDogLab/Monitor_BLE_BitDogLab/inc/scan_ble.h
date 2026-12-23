#pragma once
#include "ble_data.h"

#define SCAN_MAX_ALVOS 48
#define SCAN_FRESCOR_MS 10000u

typedef struct {
    uint8_t addr[6], tipo, adv_tipo;
    char nome[32];
    int8_t rssi;
    bool hrs, band, fe95, fdab, mac, conecta;
    uint32_t visto, visto_conectavel;
} alvo_t;

typedef struct {
    alvo_t lista[SCAN_MAX_ALVOS];
    unsigned total, atual;
    uint32_t descartados;
    bool escolha_manual, tem_mac;
    uint8_t mac[6];
} scan_t;

void scan_limpar(scan_t *s, const char *mac);
void scan_observar(scan_t *s, const uint8_t addr[6], uint8_t tipo,
                   uint8_t adv_tipo, const adv_data_t *ad, int8_t rssi,
                   uint32_t agora);
void scan_proximo(scan_t *s);
bool scan_conectavel(const alvo_t *a, uint32_t agora);
const char *scan_tipo(const alvo_t *a, uint32_t agora);
unsigned scan_prioridade(const alvo_t *a);
