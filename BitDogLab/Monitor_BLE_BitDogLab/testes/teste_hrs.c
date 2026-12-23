/* Os pacotes têm o formato do BTstack no Pico SDK 2.1.1. O cliente HRS,
 * o inventário, os getters do SDK e o decodificador são os de produção.
 * Simulamos apenas o relógio e as três operações do cliente GATT. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "hrs.h"

enum { LINK = 0x0109, VALOR = 0x0123 };
uint32_t relogio;
static gatt_client_notification_t *ouvinte;
static btstack_packet_handler_t fim_cccd;
static uint8_t erro_envio;
static unsigned registros, remocoes, escritas;

void gatt_client_listen_for_characteristic_value_updates(
        gatt_client_notification_t *n, btstack_packet_handler_t cb,
        hci_con_handle_t link, gatt_client_characteristic_t *c) {
    assert(n && cb && !ouvinte && link == LINK);
    assert(c && c->value_handle == VALOR && c->uuid16 == 0x2a37);
    n->callback = cb;
    n->con_handle = link;
    n->attribute_handle = c->value_handle;
    ouvinte = n;
    ++registros;
}

void gatt_client_stop_listening_for_characteristic_value_updates(gatt_client_notification_t *n) {
    assert(n && n == ouvinte);
    ouvinte = NULL;
    ++remocoes;
}

uint8_t gatt_client_write_client_characteristic_configuration(
        btstack_packet_handler_t cb, hci_con_handle_t link,
        gatt_client_characteristic_t *c, uint16_t config) {
    assert(cb && link == LINK && c && c->value_handle == VALOR);
    assert(c->uuid16 == 0x2a37 && (c->properties & ATT_PROPERTY_NOTIFY));
    assert(config == GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION);
    ++escritas;
    fim_cccd = erro_envio ? NULL : cb;
    return erro_envio;
}

static void concluir(uint8_t status) {
    uint8_t p[9] = {GATT_EVENT_QUERY_COMPLETE, 7};
    little_endian_store_16(p, 2, LINK);
    p[8] = status;
    assert(fim_cccd);
    fim_cccd(HCI_EVENT_PACKET, 0, p, sizeof p);
    fim_cccd = NULL;
    hrs_tick(relogio);
}

static void notificar(uint16_t link, uint16_t handle, const uint8_t *dados, size_t n) {
    assert(ouvinte && n <= 16);
    uint8_t p[12+16] = {GATT_EVENT_NOTIFICATION, (uint8_t)(10 + n)};
    little_endian_store_16(p, 2, link);
    little_endian_store_16(p, 8, handle);
    little_endian_store_16(p, 10, (uint16_t)n);
    memcpy(p + 12, dados, n);
    ouvinte->callback(HCI_EVENT_PACKET, 0, p, (uint16_t)(12 + n));
    hrs_tick(relogio);
}

static void esperar(const char *bpm) {
    tela_t t = {0};
    assert(hrs_tela(&t, relogio));
    assert(memchr(t.lin[3], 0, sizeof t.lin[3]));
    assert(strcmp(t.lin[3], bpm) == 0);
}

static void situacao(const char *rotulo) {
    tela_t t = {0};
    assert(hrs_tela(&t, relogio));
    assert(memchr(t.lin[1], 0, sizeof t.lin[1]));
    assert(strcmp(t.lin[1], rotulo) == 0);
}

static void zerar(void) {
    tela_t t = {0};
    hrs_reset();
    assert(!ouvinte && registros == remocoes);
    assert(!hrs_tela(&t, relogio));
}

static void inventariar(inventario_t *inv) {
    inv_limpar(inv);
    assert(!hrs_disponivel(inv));
    gatt_client_service_t s = {.start_group_handle=1, .end_group_handle=8, .uuid16=0x180f};
    inv_servico(inv, &s);
    /* Mesmo UUID fora do serviço cardíaco não deve ser assinado. */
    gatt_client_characteristic_t c = {
        .start_handle=2, .value_handle=3, .end_handle=4,
        .uuid16=0x2a37, .properties=ATT_PROPERTY_NOTIFY
    };
    inv_caracteristica(inv, 0, &c);
    inv_encerrar_servico(inv, 0, 0);
    assert(!hrs_disponivel(inv));
    s = (gatt_client_service_t){.start_group_handle=0x0121, .end_group_handle=0x0128, .uuid16=0x180d};
    inv_servico(inv, &s);
    assert(!hrs_disponivel(inv));
    c.start_handle = VALOR-1;
    c.value_handle = VALOR;
    c.end_handle = VALOR+1;
    c.properties = ATT_PROPERTY_READ | ATT_PROPERTY_INDICATE;
    inv_caracteristica(inv, 1, &c);
    inv_encerrar_servico(inv, 1, 0);
    assert(!hrs_disponivel(inv));
    inv->caract[1].gatt.properties = ATT_PROPERTY_NOTIFY;
    inv->parcial = true;
    assert(!hrs_disponivel(inv));
    hrs_assinar(LINK, inv, relogio);
    assert(!ouvinte && escritas == 0);
    inv->parcial = false;
    assert(hrs_disponivel(inv));
    puts("OK - somente inventario completo com 180D/2A37 e NOTIFY");
}

int main(void) {
    inventario_t inv;
    const uint8_t regular[] = {0x00, 78}, largo[] = {0x01, 0x2c, 0x01};
    const uint8_t sem_contato[] = {0x04, 97}, truncado[] = {0x01, 71};
    relogio = UINT32_MAX - 5000u;
    zerar();
    inventariar(&inv);
    hrs_assinar(LINK, &inv, relogio);
    hrs_assinar(LINK, &inv, relogio);
    assert(escritas == 1);
    notificar(LINK, VALOR, regular, sizeof regular);
    situacao("ATIVANDO NOTIFY");
    concluir(0);
    esperar("BPM --");
    situacao("AGUARDA DADOS");
    notificar(LINK, VALOR, regular, sizeof regular);
    esperar("BPM 78");
    notificar(LINK+1, VALOR, largo, sizeof largo);
    notificar(LINK, VALOR+1, largo, sizeof largo);
    esperar("BPM 78");
    notificar(LINK, VALOR, largo, sizeof largo);
    esperar("BPM 300");
    notificar(LINK, VALOR, sem_contato, sizeof sem_contato);
    esperar("BPM --");
    situacao("SEM CONTATO");
    notificar(LINK, VALOR, truncado, sizeof truncado);
    esperar("BPM --");
    situacao("DADO INVALIDO");
    notificar(LINK, VALOR, regular, sizeof regular);
    relogio += 9999;
    hrs_tick(relogio);
    esperar("BPM 78");
    ++relogio;
    hrs_tick(relogio);
    esperar("BPM --");
    situacao("SEM ATUALIZACAO");
    notificar(LINK, VALOR, largo, sizeof largo);
    esperar("BPM 300");
    zerar();
    assert(remocoes == 1);
    puts("OK - 8/16 bits, filtros de enlace e atributo, contato, quadro curto e atraso de 10 s");

    hrs_assinar(LINK, &inv, relogio);
    concluir(ATT_ERROR_INSUFFICIENT_AUTHENTICATION);
    assert(!ouvinte && escritas == 2);
    situacao("ERRO ATT");
    zerar();
    erro_envio = GATT_CLIENT_IN_WRONG_STATE;
    hrs_assinar(LINK, &inv, relogio);
    hrs_tick(relogio);
    assert(!ouvinte && !fim_cccd && escritas == 3);
    situacao("ERRO CCCD");
    zerar();
    puts("OK - remocao do ouvinte, recusa ATT e erro local ao configurar CCCD");
    erro_envio = 0;
    hrs_assinar(LINK, &inv, relogio);
    relogio += 14999;
    hrs_tick(relogio);
    assert(ouvinte && escritas == 4);
    ++relogio;
    hrs_tick(relogio);
    assert(!ouvinte);
    situacao("TEMPO CCCD");
    concluir(0);  /* Uma resposta tardia nao reativa a assinatura. */
    situacao("TEMPO CCCD");
    zerar();
    puts("OK - prazo da assinatura de 15 s e resposta tardia");
    return 0;
}
