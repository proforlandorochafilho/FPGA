/* Protocolo USB simulado de ponta a ponta com o driver de flash em RAM. */
#include "cadastro.h"
#include "credencial.h"
#include "flash_simulada.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>

uint8_t memoria[PICO_FLASH_SIZE_BYTES];
size_t tamanho_bin=0x80000;
static const char *rx;
static uint32_t agora;
static unsigned gravacoes, apagamentos;
int getchar_timeout_us(uint32_t us) {
    assert(us==0);
    return rx && *rx ? (uint8_t)*rx++ : -1;
}
int flash_safe_execute(void (*f)(void *), void *arg, uint32_t timeout) {
    assert(timeout);
    f(arg);
    return 0;
}
void flash_range_program(uint32_t p, const uint8_t *dados, size_t n) {
    assert(p==0x1fd000 && n==256);
    gravacoes++;
    memcpy(memoria+p,dados,n);
}
void flash_range_erase(uint32_t p, size_t n) {
    assert(p==0x1fd000 && n==4096);
    apagamentos++;
    memset(memoria+p,0xff,n);
}
static void passo(tecla_t tecla, bool soltas, const char *s) {
    rx=s;
    assert(!cadastro_tick(tecla,soltas,++agora));
    assert(!rx || !*rx);
}
static void tela(unsigned n, const char *s) {
    tela_t t;
    cadastro_tela(&t);
    assert(!strcmp(t.lin[n],s));
}
static void enviar(const char *s) { passo(NENHUMA,true,s); }
static void botao(tecla_t tecla) { passo(tecla,false,NULL); }
static void conferir_b(void) {
    enviar("CAD18 0605040342A5\n");
    tela(3,"0605040342A5");
    botao(CONECTAR); // Ainda segurado quando apareceu o pedido
    tela(5,"B CONFIRMA");
    enviar(NULL);
    botao(CONECTAR);
    tela(3,"RECEBENDO USB");
}
int main(void) {
    const uint8_t mac[6]={6,5,4,3,0x42,0xa5};
    uint8_t chave[16], m[6], k[16];
    for (unsigned i=0;i<16;i++) chave[i]=(uint8_t)i;
    char pacote[48];
    snprintf(pacote,sizeof pacote,"K18 000102030405060708090A0B0C0D0E0F%08X\n",cred_crc(mac,chave));
    memset(memoria,0xff,sizeof memoria);
    agora=UINT32_MAX-20000;
    assert(cadastro_iniciar(false,agora));
    tela(2,"SEM CADASTRO");
    enviar(pacote); // Nenhum cadastro sem pedido
    enviar("CAD18 000000000000\n");
    enviar("CAD18 0605040342A5\r\n");
    enviar(NULL); botao(PROXIMO);
    tela(7,"CANCELADO");
    enviar("CAD18 0605040342A5\n"); agora+=40000; enviar(NULL);
    tela(7,"CANCELADO");
    conferir_b(); agora+=9001; enviar(NULL);
    tela(7,"CANCELADO");
    conferir_b(); enviar("K18 000102030405060708090A0B0C0D0E0F00000000\n");
    conferir_b(); enviar("K18 000102030405060708090A0B0C0D0E0F0000000000\n");
    conferir_b(); enviar("K18 00?\n");
    assert(!gravacoes && !apagamentos && cred_ler(NULL,NULL)==CRED_VAZIO);
    conferir_b();
    enviar("K18 0001"); enviar(pacote+8);
    assert(gravacoes==1 && cred_ler(m,k)==CRED_GRAVADO);
    assert(!memcmp(m,mac,6) && !memcmp(k,chave,16));
    tela(2,"GRAVADO"); agora+=1500;
    assert(!cadastro_tick(NENHUMA,false,agora));
    assert(cadastro_tick(NENHUMA,true,agora));
    assert(!cadastro_iniciar(false,agora)); // Reinicio sem USB
    assert(cadastro_iniciar(true,agora)); // A no boot
    enviar("CAD18 0605040342A5\n"); enviar(pacote);
    assert(gravacoes==1);
    enviar("APAGAR18\n"); botao(REINICIAR); tela(4,"JOY CONFIRMA");
    enviar(NULL); botao(PROXIMO); assert(!apagamentos);
    enviar("APAGAR18\n"); enviar(NULL); botao(REINICIAR);
    assert(apagamentos==1 && cred_ler(NULL,NULL)==CRED_VAZIO);
    assert(cadastro_iniciar(false,agora));
    memoria[0x1fd056]=0;
    assert(cadastro_iniciar(false,agora));
    tela(2,"SETOR INVALIDO");
    enviar("APAGAR18\n"); enviar(NULL); botao(REINICIAR);
    assert(apagamentos==2 && cred_ler(NULL,NULL)==CRED_VAZIO);
    puts("OK - cadastro USB, confirmacao fisica, CRC, timeout, reinicio, bloqueio e exclusao");
    return 0;
}
