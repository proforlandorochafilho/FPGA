#pragma once
#include "btstack.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { LIM_SERVICOS = 32, LIM_CARACT = 192 };
typedef struct {
    gatt_client_service_t gatt;
    unsigned n_caracteristicas;
    uint8_t status;
    bool consultado;
} servico_info_t;
typedef struct {
    gatt_client_characteristic_t gatt;
    unsigned servico;
} caract_info_t;
typedef struct {
    servico_info_t servicos[LIM_SERVICOS];
    caract_info_t caract[LIM_CARACT];
    unsigned n_servicos, total_servicos, n_caract, total_caract;
    uint8_t status_servicos;
    bool parcial, encontrou_hrs, encontrou_hrm;
} inventario_t;

void inv_limpar(inventario_t *inv);
void inv_servico(inventario_t *inv, const gatt_client_service_t *s);
void inv_caracteristica(inventario_t *inv, unsigned i, const gatt_client_characteristic_t *c);
void inv_encerrar_servico(inventario_t *inv, unsigned i, uint8_t status);
void inv_uuid_hex(const uint8_t *uuid, char out[33]);
void inv_imprimir_servico(const inventario_t *inv, unsigned i);
void inv_imprimir_caract(const inventario_t *inv, unsigned i);
