/* Leitura opcional de Heart Rate Measurement. Não depende do protocolo Xiaomi. */
#include "hrs.h"
#include "ble_data.h"
#include "pico/stdlib.h"
#include <string.h>
#include <stdio.h>

enum { ASSINATURA_MS = 15000, ATRASO_HRS_MS = 10000 };
typedef enum { INATIVO, ASSINANDO, ASSINADO, ERRO } fase_hrs_t;
static struct {
    fase_hrs_t fase;
    gatt_client_notification_t listener;
    gatt_client_characteristic_t medicao;
    hci_con_handle_t link;
    bool registrado, sem_contato, invalido;
    uint16_t bpm;
    uint32_t inicio, ultimo, recebidas;
    const char *erro;
} hrs;

static const gatt_client_characteristic_t *localizar(const inventario_t *inv) {
    if (!inv || inv->parcial) return NULL;
    for (unsigned i=0; i<inv->n_caract; ++i) {
        const caract_info_t *c=&inv->caract[i];
        if (c->servico < inv->n_servicos &&
            inv->servicos[c->servico].gatt.uuid16 == 0x180d &&
            c->gatt.uuid16 == 0x2a37 && (c->gatt.properties & ATT_PROPERTY_NOTIFY))
            return &c->gatt;
    }
    return NULL;
}

bool hrs_disponivel(const inventario_t *inv) { return localizar(inv) != NULL; }

static void remover(void) {
    if (hrs.registrado) {
        gatt_client_stop_listening_for_characteristic_value_updates(&hrs.listener);
        hrs.registrado=false;
    }
}
void hrs_reset(void) {
    remover();
    memset(&hrs,0,sizeof hrs);
}
static void falhar(const char *motivo, uint8_t codigo) {
    hrs.fase=ERRO;
    hrs.erro=motivo;
    remover();
    printf("[HRS] %s COD=%02X. JOY PARA DESCONECTAR\n",motivo,(unsigned)codigo);
}

static void evento(uint8_t tipo,uint16_t canal,uint8_t *p,uint16_t n) {
    (void)canal;
    if (tipo!=HCI_EVENT_PACKET || !p || n<2 || !hrs.registrado) return;
    if (hci_event_packet_get_type(p)==GATT_EVENT_QUERY_COMPLETE) {
        if (hrs.fase!=ASSINANDO || n<9 || gatt_event_query_complete_get_handle(p)!=hrs.link) return;
        uint8_t status=gatt_event_query_complete_get_att_status(p);
        if (status) { falhar("ERRO ATT",status); return; }
        hrs.fase=ASSINADO;
        hrs.inicio=to_ms_since_boot(get_absolute_time());
        puts("[HRS] NOTIFY 2A37 OK. AGUARDANDO MEDICAO");
        return;
    }
    if (hrs.fase!=ASSINADO || hci_event_packet_get_type(p)!=GATT_EVENT_NOTIFICATION ||
        n<12 || gatt_event_notification_get_handle(p)!=hrs.link ||
        gatt_event_notification_get_value_handle(p)!=hrs.medicao.value_handle) return;

    uint16_t len=gatt_event_notification_get_value_length(p);
    const uint8_t *valor=gatt_event_notification_get_value(p);
    hr_sample_t amostra;
    if (len!=n-12u || !hr_parse(valor,len,&amostra)) {
        hrs.invalido=true;
        hrs.bpm=0;
        puts("[HRS] MEDICAO INVALIDA");
        return;
    }
    hrs.ultimo=to_ms_since_boot(get_absolute_time());
    ++hrs.recebidas;
    hrs.sem_contato=amostra.no_contact;
    hrs.invalido=false;
    hrs.bpm=amostra.no_contact ? 0 : amostra.bpm;
    printf("[HRS] AMOSTRA=%lu BPM=",(unsigned long)hrs.recebidas);
    if (hrs.bpm) printf("%u\n",(unsigned)hrs.bpm);
    else puts(hrs.sem_contato ? "ND SEM CONTATO" : "ND");
}

void hrs_assinar(hci_con_handle_t link,const inventario_t *inv,uint32_t agora) {
    const gatt_client_characteristic_t *c=localizar(inv);
    if (hrs.fase!=INATIVO || link==HCI_CON_HANDLE_INVALID || !c) return;
    hrs.link=link;
    hrs.medicao=*c;
    hrs.inicio=agora;
    hrs.fase=ASSINANDO;
    hrs.registrado=true;
    gatt_client_listen_for_characteristic_value_updates(&hrs.listener,evento,link,&hrs.medicao);
    puts("[HRS] SOLICITANDO NOTIFY 2A37");
    uint8_t rc=gatt_client_write_client_characteristic_configuration(evento,link,&hrs.medicao,
        GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION);
    if (rc) falhar("ERRO CCCD",rc);
}

void hrs_tick(uint32_t agora) {
    if (hrs.fase==ASSINANDO && agora-hrs.inicio>=ASSINATURA_MS)
        falhar("TEMPO CCCD",0);
}

bool hrs_tela(tela_t *t,uint32_t agora) {
    if (!t || hrs.fase==INATIVO) return false;
    memset(t,0,sizeof *t);
    const bool atraso=hrs.fase==ASSINADO &&
        agora-(hrs.recebidas?hrs.ultimo:hrs.inicio)>=ATRASO_HRS_MS;
    const char *situacao=hrs.fase==ERRO ? hrs.erro :
        hrs.fase==ASSINANDO ? "ATIVANDO NOTIFY" :
        hrs.invalido ? "DADO INVALIDO" :
        atraso ? "SEM ATUALIZACAO" :
        !hrs.recebidas ? "AGUARDA DADOS" :
        hrs.sem_contato ? "SEM CONTATO" : hrs.bpm ? "AO VIVO" : "SEM BPM";
    snprintf(t->lin[0],17,"BLE HRS 180D");
    snprintf(t->lin[1],17,"%s",situacao);
    if (hrs.fase==ASSINADO && !atraso && hrs.bpm)
        snprintf(t->lin[3],17,"BPM %u",(unsigned)hrs.bpm);
    else snprintf(t->lin[3],17,"BPM --");
    snprintf(t->lin[5],17,"RX %lu",(unsigned long)hrs.recebidas);
    snprintf(t->lin[7],17,"JOY DESCONECTA");
    return true;
}
