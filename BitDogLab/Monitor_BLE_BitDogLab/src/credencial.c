#include "credencial.h"
#include <string.h>

#ifdef CRED_TESTE_HOST
#include "flash_simulada.h"
#else
#include "hardware/flash.h"
#include "hardware/regs/addressmap.h"
#include "pico/btstack_flash_bank.h"
#include "pico/flash.h"
#if !PICO_FLASH_SAFE_EXECUTE_SUPPORT_FREERTOS_SMP || PICO_FLASH_ASSUME_CORE0_SAFE || PICO_FLASH_ASSUME_CORE1_SAFE
#error "A escrita requer a protecao flash_safe_execute para os dois nucleos FreeRTOS SMP."
#endif
extern char __flash_binary_end;
#define FIM_FIRMWARE ((uintptr_t)&__flash_binary_end)
#endif

/* Pico W de 2 MiB. Preservar os dois setores finais reservados ao BTstack.
 * A chave e local e legivel na flash. O CRC protege contra corrupcao acidental. */
#define OFFSET_CRED (PICO_FLASH_BANK_STORAGE_OFFSET - FLASH_SECTOR_SIZE)
_Static_assert(PICO_FLASH_SIZE_BYTES == 0x200000u, "Esperada flash de 2 MiB");
_Static_assert(FLASH_SECTOR_SIZE == 4096u && FLASH_PAGE_SIZE == 256u, "Geometria invalida");
_Static_assert(OFFSET_CRED == 0x1fd000u && OFFSET_CRED % FLASH_SECTOR_SIZE == 0, "Setor inesperado");
_Static_assert(PICO_FLASH_BANK_TOTAL_SIZE == 2u * FLASH_SECTOR_SIZE &&
               PICO_FLASH_BANK_STORAGE_OFFSET + PICO_FLASH_BANK_TOTAL_SIZE == PICO_FLASH_SIZE_BYTES,
               "Layout BTstack inesperado");

enum { POS_MAC=6, POS_CHAVE=12, POS_CRC=28, TAM_REG=32, TEMPO_FLASH_MS=3000 };
static const uint8_t formato[POS_MAC] = {'B','D','L','1','8',1};

static const volatile uint8_t *setor(void) {
    /* Vale tambem com NDEBUG. Nao tocar na imagem se um link indevido
     * tiver ocupado a regiao de dados. */
    const uintptr_t inicio = (uintptr_t)XIP_BASE;
    if (FIM_FIRMWARE <= inicio || FIM_FIRMWARE > inicio + OFFSET_CRED) return NULL;
    return (const volatile uint8_t *)(inicio + OFFSET_CRED);
}

static void zerar(void *buffer, size_t n) {
    volatile uint8_t *p = buffer;
    while (n--) *p++ = 0;
}

static uint32_t atualizar_crc(uint32_t crc, const volatile uint8_t *p, size_t n) {
    while (n--) {
        crc ^= *p++;
        for (unsigned i=0; i<8; i++) {
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
        }
    }
    return crc;
}

uint32_t cred_crc(const uint8_t *mac, const uint8_t *chave) {
    uint32_t crc = atualizar_crc(UINT32_MAX, mac, 6);
    return ~atualizar_crc(crc, chave, 16);
}

static bool livre(const volatile uint8_t *p, size_t n) {
    for (size_t i=0; i<n; i++) if (p[i] != 0xffu) return false;
    return true;
}

static bool preenchido(const volatile uint8_t *p, size_t n) {
    uint8_t algum=0, todos=0xffu;
    for (size_t i=0; i<n; i++) {
        algum |= p[i];
        todos &= p[i];
    }
    return algum != 0 && todos != 0xffu;
}

cred_estado_t cred_ler(uint8_t *mac, uint8_t *chave) {
    if (mac) zerar(mac, 6);
    if (chave) zerar(chave, 16);
    const volatile uint8_t *p = setor();
    if (!p) return CRED_INVALIDO;
    if (livre(p, FLASH_SECTOR_SIZE)) return CRED_VAZIO;
    for (unsigned i=0; i<POS_MAC; i++) if (p[i] != formato[i]) return CRED_INVALIDO;
    if (!livre(p+TAM_REG, FLASH_SECTOR_SIZE-TAM_REG)) return CRED_INVALIDO;

    uint32_t crc = ~atualizar_crc(UINT32_MAX, p, POS_CRC);
    for (unsigned i=0; i<4; i++) {
        if (p[POS_CRC+i] != (uint8_t)(crc >> (8u*i))) return CRED_INVALIDO;
    }
    if (!preenchido(p+POS_MAC, 6) || !preenchido(p+POS_CHAVE, 16)) return CRED_INVALIDO;
    if (mac) for (unsigned i=0; i<6; i++) mac[i] = p[POS_MAC+i];
    if (chave) for (unsigned i=0; i<16; i++) chave[i] = p[POS_CHAVE+i];
    return CRED_GRAVADO;
}

/* A rotina e a pagina enviada residem em SRAM quando o XIP e suspenso. */
static void __not_in_flash_func(programar_pagina)(void *pagina) {
    flash_range_program(OFFSET_CRED, pagina, FLASH_PAGE_SIZE);
}

static void __not_in_flash_func(apagar_setor)(void *arg) {
    (void)arg;
    flash_range_erase(OFFSET_CRED, FLASH_SECTOR_SIZE);
}

bool cred_gravar(const uint8_t *mac, const uint8_t *chave) {
    if (!mac || !chave || !preenchido(mac, 6) || !preenchido(chave, 16)) return false;
    if (cred_ler(NULL,NULL) != CRED_VAZIO) return false;

    /* So programar uma pagina virgem. Nunca apagar para substituir. */
    _Alignas(4) uint8_t pagina[FLASH_PAGE_SIZE];
    memset(pagina, 0xff, sizeof pagina);
    memcpy(pagina, formato, sizeof formato);
    memcpy(pagina+POS_MAC, mac, 6);
    memcpy(pagina+POS_CHAVE, chave, 16);
    uint32_t crc = ~atualizar_crc(UINT32_MAX, pagina, POS_CRC);
    for (unsigned i=0; i<4; i++) pagina[POS_CRC+i] = (uint8_t)(crc >> (8u*i));

    bool ok = flash_safe_execute(programar_pagina, pagina, TEMPO_FLASH_MS) == PICO_OK;
    const volatile uint8_t *p = setor();
    if (ok && p) {
        uint8_t dif = 0;
        for (unsigned i=0; i<TAM_REG; i++) dif |= p[i] ^ pagina[i];
        ok = dif == 0 && cred_ler(NULL,NULL) == CRED_GRAVADO;
    } else {
        ok = false;
    }
    zerar(pagina, sizeof pagina);
    return ok;
}

bool cred_apagar(void) {
    if (!setor()) return false;
    if (cred_ler(NULL,NULL) == CRED_VAZIO) return true;
    if (flash_safe_execute(apagar_setor, NULL, TEMPO_FLASH_MS) != PICO_OK) return false;
    return cred_ler(NULL,NULL) == CRED_VAZIO;
}
