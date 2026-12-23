#pragma once
#include "btstack.h"
typedef enum {
    SEG_IDLE, SEG_ESPERA, SEG_CONFIRME, SEG_CONFIRMADO, SEG_OK, SEG_FALHA
} seg_estado_t;
typedef struct {
    seg_estado_t estado;
    hci_con_handle_t handle;
    bool permitido, enc, sc;
    uint8_t status, motivo, chave;
} seg_t;
void seg_init(seg_t *s);
void seg_iniciar(seg_t *s, hci_con_handle_t h, bool permitido);
void seg_evento(seg_t *s, uint8_t tipo, const uint8_t *p, uint16_t n);
void seg_confirmar(seg_t *s);
void seg_cancelar(seg_t *s);
const char *seg_rotulo(seg_estado_t e);
