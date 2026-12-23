#pragma once
#include "gatt_inventario.h"
typedef enum {
    XBLE_IDLE, XBLE_CCCD, XBLE_SEND, XBLE_WAIT, XBLE_OK, XBLE_FAIL
} xble_state_t;
void xble_reset(void);
void xble_start(hci_con_handle_t handle,const inventario_t *inv);
void xble_tick(void);
void xble_link_lost(void);
void xble_cancel(void);
xble_state_t xble_state(void);
const char *xble_label(void);
void xble_report(void);
#if BLE_AUTONOMO
bool xble_material_local(const uint8_t *esperado,const uint8_t *nonce);
bool xble_rejeitado(void);
#else
/* Entrada USB local, somente em janela autorizada no enlace alvo. A chave nunca e impressa. */
void xble_usb_tick(bool aceitar);
#endif
bool xble_key_ready(void);
bool xble_proof_ok(void);
void xble_clear_key(void);

bool xble_battery_private(uint8_t *value);

#include "xiaomi_auth.h"
/* Copia usada no core BLE antes de enviar tela por fila ao core OLED. */
bool xble_health_snapshot(xstats_t *stats, unsigned *samples, bool *active);

#ifndef BLE_MONITOR
#define BLE_MONITOR 0
#endif
#if BLE_MONITOR
#include "painel.h"
/* Exclusivas do core de radio. O core da OLED recebe uma copia por fila. */
bool xble_monitor_stop(void);
bool xble_monitor_view(visor_t *v, uint8_t pagina);
#endif
