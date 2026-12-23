#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
/* AES128 por FIPS 197; CCM limitado a nonce12, tag4, sem AAD.
   CTR conforme o protocolo Xiaomi V2: contador inicial = chave. */
void xaes_block(const uint8_t key[16],const uint8_t in[16],uint8_t out[16]);
bool xaes_ccm4(const uint8_t key[16],const uint8_t nonce[12],
               const uint8_t *plain,size_t n,uint8_t *out,size_t cap);
void xaes_xiaomi_ctr(const uint8_t key[16],const uint8_t *in,uint8_t *out,size_t n);
