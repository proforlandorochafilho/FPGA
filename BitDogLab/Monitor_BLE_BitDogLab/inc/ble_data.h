#ifndef BITDOGLAB_BLE_DATA_H
#define BITDOGLAB_BLE_DATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint16_t bpm;
    bool no_contact;  // true só quando o sensor informa contato ausente ou ruim
} hr_sample_t;

// Decodifica o valor GATT 0x2A37. Em caso de erro, preserva *out.
bool hr_parse(const uint8_t *p, size_t n, hr_sample_t *out);

typedef struct {
    char name[32];  // nome local limitado a 31 caracteres ASCII imprimíveis
    bool hrs;       // anúncio contém o UUID 0x180D
    bool fe95;      // UUID FE95 na lista ou nos Service Data
    bool fdab;      // UUID FDAB na lista ou nos Service Data
    bool band;      // indício pelo nome apenas, sem comprovar a identidade
} adv_data_t;

// Aceita um relatório de anúncio ou de resposta de varredura por chamada.
adv_data_t adv_parse(const uint8_t *p, size_t n);

#endif
