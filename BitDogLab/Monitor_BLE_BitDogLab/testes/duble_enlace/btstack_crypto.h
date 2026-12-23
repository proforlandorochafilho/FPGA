#pragma once
#include <stdint.h>
/* Apenas a interface assincrona usada pela central no teste em host. */
typedef struct { uint8_t reservado; } btstack_crypto_random_t;
void btstack_crypto_random_generate(btstack_crypto_random_t *request,
    uint8_t *buffer,uint16_t size,void (*callback)(void *),void *arg);
