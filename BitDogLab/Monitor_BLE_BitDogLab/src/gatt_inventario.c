#include "gatt_inventario.h"
#include <stdio.h>
#include <string.h>

void inv_limpar(inventario_t *inv) { memset(inv, 0, sizeof *inv); }

void inv_servico(inventario_t *inv, const gatt_client_service_t *s) {
    ++inv->total_servicos;
    if (s->uuid16 == 0x180d) inv->encontrou_hrs = true;
    if (inv->n_servicos == LIM_SERVICOS) { inv->parcial = true; return; }
    inv->servicos[inv->n_servicos++].gatt = *s;
}

void inv_caracteristica(inventario_t *inv, unsigned i, const gatt_client_characteristic_t *c) {
    if (i >= inv->n_servicos) { inv->parcial = true; return; }
    ++inv->total_caract;
    ++inv->servicos[i].n_caracteristicas;
    if (inv->servicos[i].gatt.uuid16 == 0x180d && c->uuid16 == 0x2a37)
        inv->encontrou_hrm = true;
    if (inv->n_caract == LIM_CARACT) { inv->parcial = true; return; }
    inv->caract[inv->n_caract++] = (caract_info_t){*c, i};
}

void inv_encerrar_servico(inventario_t *inv, unsigned i, uint8_t status) {
    if (i >= inv->n_servicos) { inv->parcial = true; return; }
    inv->servicos[i].consultado = true;
    inv->servicos[i].status = status;
    if (status) inv->parcial = true;
}

void inv_uuid_hex(const uint8_t *uuid, char out[33]) {
    static const char hex[] = "0123456789ABCDEF";
    for (unsigned i = 0; i < 16; ++i) {
        out[2*i] = hex[uuid[i] >> 4];
        out[2*i+1] = hex[uuid[i] & 15];
    }
    out[32] = 0;
}

void inv_imprimir_servico(const inventario_t *inv, unsigned i) {
    if (i >= inv->n_servicos) return;
    const servico_info_t *s = &inv->servicos[i];
    printf("[SERV S%02u] UUID=%s UUID16=%04X handles=%04X-%04X chars=%u %s status=%02X\n",
           i+1, uuid128_to_str(s->gatt.uuid128), (unsigned)s->gatt.uuid16,
           (unsigned)s->gatt.start_group_handle, (unsigned)s->gatt.end_group_handle,
           s->n_caracteristicas, s->consultado ? "consultado" : "pendente", (unsigned)s->status);
}

void inv_imprimir_caract(const inventario_t *inv, unsigned i) {
    if (i >= inv->n_caract) return;
    const caract_info_t *c = &inv->caract[i];
    unsigned p = c->gatt.properties;
    printf("[CHAR S%02u] UUID=%s UUID16=%04X value=%04X props=%02X%s%s%s%s%s\n",
           c->servico+1, uuid128_to_str(c->gatt.uuid128), (unsigned)c->gatt.uuid16,
           (unsigned)c->gatt.value_handle, p,
           p & ATT_PROPERTY_READ ? " READ" : "",
           p & ATT_PROPERTY_WRITE ? " WRITE" : "",
           p & ATT_PROPERTY_WRITE_WITHOUT_RESPONSE ? " WNR" : "",
           p & ATT_PROPERTY_NOTIFY ? " NOTIFY" : "",
           p & ATT_PROPERTY_INDICATE ? " INDICATE" : "");
}
