#include "cadastro.h"
#include "credencial.h"
#include "pico/stdlib.h"
#include <stdio.h>
#include <string.h>

typedef enum { ESPERA, CONFIRMAR, RECEBER, APAGAR, GRAVADO } passo_t;
static passo_t passo;
static cred_estado_t registro;
static uint32_t inicio, ultimo;
static uint8_t mac[6], linha[44];
static unsigned usados;
static bool excedeu, liberado;
static const char *aviso;
static void limpar(void *p, size_t n) {
    volatile uint8_t *q = p;
    while (n--) *q++ = 0;
}
static void descartar_linha(void) {
    limpar(linha, sizeof linha);
    usados = 0;
    excedeu = false;
}
static void entrar(passo_t p, uint32_t agora) {
    passo = p;
    inicio = agora;
    liberado = false;
    descartar_linha();
    if (p == ESPERA) {
        registro = cred_ler(NULL, NULL);
        ultimo = agora - 1000u;
        limpar(mac, sizeof mac);
    }
}
bool cadastro_iniciar(bool forcar, uint32_t agora) {
    aviso = "";
    entrar(ESPERA, agora);
    return forcar || registro != CRED_GRAVADO;
}
static void erro(const char *texto, uint32_t t) {
    aviso = texto;
    printf("[V18] ERRO %s\n", aviso);
    entrar(ESPERA, t);
}
static int nibble(uint8_t c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}
static bool ler_hex(const uint8_t *p, uint8_t *out, unsigned n) {
    for (unsigned i = 0; i < n; i++) {
        int h = nibble(*p++), l = nibble(*p++);
        if (h < 0 || l < 0) return false;
        out[i] = (uint8_t)((h << 4) | l);
    }
    return true;
}
static void receber(uint32_t t) {
    uint8_t dados[20] = {0};
    bool ok = !excedeu && usados == 44 && !memcmp(linha, "K18 ", 4) &&
              ler_hex(linha + 4, dados, sizeof dados);
    descartar_linha();
    uint32_t crc = 0;
    for (unsigned i = 16; i < 20; ++i) crc = (crc << 8) | dados[i];
    ok = ok && crc == cred_crc(mac, dados);
    bool salvo = ok && cred_gravar(mac, dados);
    limpar(dados, sizeof dados);
    if (!salvo) {
        erro(ok ? "FALHA GRAVACAO" : "DADOS INVALIDOS", t);
        return;
    }
    limpar(mac, sizeof mac);
    entrar(GRAVADO, t);
    puts("[V18] GRAVADO");
}
static void comando(uint32_t t) {
    if (passo == RECEBER) { receber(t); return; }
    if (passo != ESPERA) { descartar_linha(); return; }
    aviso = "";
    if (!excedeu && usados == 8 && !memcmp(linha, "APAGAR18", 8) &&
        registro != CRED_VAZIO) {
        entrar(APAGAR, t);
        puts("[V18] CONFIRME JOY");
    } else if (!excedeu && usados == 18 && !memcmp(linha, "CAD18 ", 6) &&
               registro == CRED_VAZIO && ler_hex(linha + 6, mac, 6) &&
               memcmp(mac, (uint8_t[6]){0}, 6) &&
               memcmp(mac, (uint8_t[6]){255,255,255,255,255,255}, 6)) {
        entrar(CONFIRMAR, t);
        puts("[V18] CONFIRME B");
    } else erro("COMANDO INVALIDO", t);
}
bool cadastro_tick(tecla_t tecla, bool soltas, uint32_t t) {
    if (passo == GRAVADO) return t - inicio >= 1500u && soltas;
    if (passo != ESPERA) {
        if (soltas && tecla == NENHUMA) liberado = true;
        if (t - inicio >= (passo == RECEBER ? 9000u : 40000u) ||
            (liberado && tecla != NENHUMA &&
             !((passo == CONFIRMAR && tecla == CONECTAR) ||
               (passo == APAGAR && tecla == REINICIAR)))) {
            aviso = "CANCELADO";
            puts("[V18] CANCELADO");
            entrar(ESPERA, t);
            return false;
        }
        if (liberado && passo == APAGAR && tecla == REINICIAR) {
            if (cred_apagar()) {
                aviso = "APAGADO";
                puts("[V18] APAGADO");
                entrar(ESPERA, t);
            } else erro("FALHA AO APAGAR", t);
            return false;
        }
        if (liberado && passo == CONFIRMAR && tecla == CONECTAR) {
            entrar(RECEBER, t);
            printf("[V18] ENVIE CHAVE %02X%02X%02X%02X%02X%02X\n",
                   mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        }
    }
    if (passo == ESPERA && t - ultimo >= 1000u) {
        ultimo = t;
        printf("[V18] CONFIG %s\n", registro == CRED_GRAVADO ? "GRAVADO" :
               registro == CRED_VAZIO ? "VAZIO" : "INVALIDO");
    }
    for (unsigned i = 0; i < 96; i++) {
        int c = getchar_timeout_us(0);
        if (c < 0) break;
        if (c == '\r') continue;
        if (c == '\n') {
            if (usados || excedeu) comando(t);
            break;
        }
        if (usados == sizeof linha) excedeu = true;
        else linha[usados++] = (uint8_t)c;
    }
    return false;
}
void cadastro_tela(tela_t *t) {
    memset(t, 0, sizeof *t);
    #define L(i, ...) ((void)snprintf(t->lin[i], sizeof t->lin[i], __VA_ARGS__))
    L(0,"V18 CONFIG USB");
    if (passo == CONFIRMAR) {
        L(2,"CONFIRA O MAC");
        L(3,"%02X%02X%02X%02X%02X%02X",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
        L(5,"B CONFIRMA"); L(7,"A CANCELA");
    } else if (passo == RECEBER) {
        L(3,"RECEBENDO USB"); L(5,"AGUARDE");
    } else if (passo == APAGAR) {
        L(2,"APAGAR CADASTRO?"); L(4,"JOY CONFIRMA"); L(6,"A CANCELA");
    } else if (passo == GRAVADO) {
        L(2,"GRAVADO"); L(4,"SOLTE AS TECLAS"); L(6,"INICIANDO BLE");
    } else {
        L(2,"%s",registro == CRED_VAZIO ? "SEM CADASTRO" :
                 registro == CRED_GRAVADO ? "JA CADASTRADO" : "SETOR INVALIDO");
        L(4,"PROVISIONAR.PS1");
        L(5,"%s",registro == CRED_VAZIO ? "AGUARDO PC" : "-APAGAR");
        if (*aviso) L(7,"%s",aviso);
        else if (registro == CRED_GRAVADO) L(7,"REINICIE P/ SAIR");
    }
    #undef L
}
