#pragma once
#include "gatt_inventario.h"
#include "painel.h"

/* Cliente do serviço cardíaco padrão. Todas as chamadas ficam na tarefa BLE. */
void hrs_reset(void);
bool hrs_disponivel(const inventario_t *inv);
void hrs_assinar(hci_con_handle_t link, const inventario_t *inv, uint32_t agora);
void hrs_tick(uint32_t agora);
bool hrs_tela(tela_t *t, uint32_t agora);
