#include "bateria.h"

bool bateria_percentual(const uint8_t *p, size_t n, uint8_t *porcentagem) {
    if (!p || !porcentagem || n != 1 || p[0] > 100) return false;
    *porcentagem = p[0];
    return true;
}
