#ifndef RADIO_H
#define RADIO_H
#include "protocolo.h"
typedef struct {
    rgb_rx_t rx;
    uint32_t tx_total, rx_total, rejected;
    const char *status;  // Somente literais constantes, nunca buffer mutavel.
    bool online;
} radio_view_t;
void radio_init(void);
void radio_tick(const controle_rgb_t *local);
radio_view_t radio_view(void);
#endif
