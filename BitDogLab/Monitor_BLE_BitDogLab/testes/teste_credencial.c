/* Ensaio em RAM com uma credencial puramente sintetica. */
#include "credencial.h"
#include "flash_simulada.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { OFFSET=0x1fd000u };
uint8_t memoria[PICO_FLASH_SIZE_BYTES];
size_t tamanho_bin = OFFSET;
static bool protegida;
static unsigned programas, apagamentos;
static enum { NORMAL, BLOQUEIO_FALHOU, PARCIAL, SAIDA_FALHOU } falha;
static uint8_t exemplo[22];
static const uint8_t *mac=exemplo, *chave=exemplo+6;

int flash_safe_execute(void (*callback)(void *), void *arg, uint32_t timeout_ms) {
    assert(!protegida && timeout_ms > 0);
    if (falha == BLOQUEIO_FALHOU) return -1;
    protegida = true;
    callback(arg);
    protegida = false;
    return (falha == SAIDA_FALHOU) ? -1 : PICO_OK;
}

void flash_range_program(uint32_t ofs, const uint8_t *p, size_t n) {
    assert(protegida && ofs==OFFSET && n==FLASH_PAGE_SIZE);
    programas++;
    if (falha == PARCIAL) n=13;
    for (size_t i=0; i<n; i++) {
        assert(memoria[ofs+i] == 0xff);
        memoria[ofs+i] &= p[i];
    }
}

void flash_range_erase(uint32_t ofs, size_t n) {
    assert(protegida && ofs==OFFSET && n==FLASH_SECTOR_SIZE);
    apagamentos++;
    if (falha == PARCIAL) n=9;
    memset(memoria+ofs,0xff,n);
}

static void conferir(cred_estado_t estado) {
    uint8_t m[6], k[16], zeros[16]={0};
    memset(m, 0xab, sizeof m);
    memset(k, 0xab, sizeof k);
    assert(cred_ler(m,k)==estado);
    assert(!memcmp(m, estado==CRED_GRAVADO ? mac : zeros, 6));
    assert(!memcmp(k, estado==CRED_GRAVADO ? chave : zeros, 16));
    assert(cred_ler(NULL,NULL)==estado);
    assert(cred_ler(m,NULL)==estado);
    assert(cred_ler(NULL,k)==estado);
}

int main(void) {
    for (size_t i=0; i<sizeof exemplo; i++) exemplo[i]=(uint8_t)i;
    /* Valor de referencia independente de zlib.crc32(bytes(range(22))). */
    assert(cred_crc(mac,chave)==0xe5c38cfcu);
    memset(memoria,0x42,OFFSET);
    memset(memoria+OFFSET,0xff,FLASH_SECTOR_SIZE);
    memset(memoria+PICO_FLASH_BANK_STORAGE_OFFSET,0x56,PICO_FLASH_BANK_TOTAL_SIZE);
    conferir(CRED_VAZIO);
    assert(cred_apagar() && !apagamentos);

    uint8_t lixo[16]={0};
    assert(!cred_gravar(lixo,chave) && !cred_gravar(mac,lixo));
    memset(lixo,0xff,sizeof lixo);
    assert(!cred_gravar(lixo,chave) && !cred_gravar(mac,lixo));
    assert(!cred_gravar(mac,NULL) && !cred_gravar(NULL,chave));
    assert(!programas);

    /* Firmware ate o primeiro byte do setor nao pode sequer apaga-lo. */
    tamanho_bin = OFFSET+1;
    conferir(CRED_INVALIDO);
    assert(!cred_gravar(mac,chave) && !cred_apagar());
    tamanho_bin = OFFSET;
    falha = BLOQUEIO_FALHOU;
    assert(!cred_gravar(mac,chave) && !programas && !apagamentos);
    conferir(CRED_VAZIO);

    falha = PARCIAL;
    assert(!cred_gravar(mac,chave));
    conferir(CRED_INVALIDO);
    assert(!cred_gravar(mac,chave) && programas==1);
    assert(!cred_apagar());
    conferir(CRED_INVALIDO);
    falha = NORMAL;
    assert(cred_apagar());
    conferir(CRED_VAZIO);

    assert(cred_gravar(mac,chave));
    conferir(CRED_GRAVADO);
    assert(!cred_gravar(mac,chave) && programas==2);
    for (unsigned i=0; i<32; i++) {
        memoria[OFFSET+i] ^= 1;
        conferir(CRED_INVALIDO);
        assert(!cred_gravar(mac,chave));
        memoria[OFFSET+i] ^= 1;
    }
    memoria[OFFSET+FLASH_SECTOR_SIZE-1]=0;
    conferir(CRED_INVALIDO);
    memoria[OFFSET+FLASH_SECTOR_SIZE-1]=0xff;
    conferir(CRED_GRAVADO);

    falha = BLOQUEIO_FALHOU;
    assert(!cred_apagar());
    conferir(CRED_GRAVADO);
    falha = SAIDA_FALHOU;
    assert(!cred_apagar());
    conferir(CRED_VAZIO);
    assert(!cred_gravar(mac,chave));
    conferir(CRED_GRAVADO);
    falha = NORMAL;
    assert(cred_apagar());
    conferir(CRED_VAZIO);
    for (size_t i=0; i<OFFSET; i++) assert(memoria[i]==0x42);
    for (size_t i=OFFSET; i<PICO_FLASH_BANK_STORAGE_OFFSET; i++) assert(memoria[i]==0xff);
    for (size_t i=PICO_FLASH_BANK_STORAGE_OFFSET; i<sizeof memoria; i++) assert(memoria[i]==0x56);
    puts("Credencial V18 OK - CRC, integridade, limites, falhas e preservacao do BTstack");
    return 0;
}
