/* Teste nativo. Pacotes de eventos sintéticos e chamadas de rádio simuladas.
   O BTstack do SDK fornece os getters, a desserialização e as definições. */
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "btstack.h"
#include "central.h"
#ifndef BLE_INVENTARIO
#define BLE_INVENTARIO 0
#endif
#include "bateria.h"
#include "xiaomi_ble.h"
/* Este teste usa candidato HR, sem MAC alvo; a sonda nao deve iniciar. */
void xble_reset(void) {}
void xble_usb_tick(bool aceitar) {assert(!aceitar);}
void xble_clear_key(void) {}
bool xble_key_ready(void) {return false;}
bool xble_proof_ok(void) {return false;}
bool xble_battery_private(uint8_t *v) {(void)v;return false;}
bool xble_health_snapshot(xstats_t *s,unsigned *n,bool *a) {(void)s;(void)n;(void)a;return false;}
void xble_tick(void) {}
void xble_cancel(void) {}
void xble_link_lost(void) {}
xble_state_t xble_state(void) { return XBLE_IDLE; }
const char *xble_label(void) { return "FE95 NAO TESTADO"; }
void xble_report(void) {}
void xble_start(hci_con_handle_t h,const inventario_t *i) { (void)h;(void)i;assert(!"sonda iniciada sem MAC alvo"); }

uint32_t relogio;
static unsigned conexoes, pedidos, cancelamentos;
static bool scanning;
static unsigned leituras;
static btstack_packet_handler_t hci_cb, gatt_cb, sm_cb;
static unsigned pair_requests, confirms, declines;
static bool crypt;
void l2cap_init(void) {}
void sm_init(void) {}
void att_server_init(const uint8_t *db, att_read_callback_t r, att_write_callback_t w) {
    assert(!db && !r && !w);
}
void sm_set_io_capabilities(io_capability_t c) { (void)c; }
void sm_set_authentication_requirements(uint8_t a) { assert(a==SM_AUTHREQ_SECURE_CONNECTION); }
void sm_set_secure_connections_only_mode(bool en) { assert(en); }
void sm_set_encryption_key_size_range(uint8_t min,uint8_t max) { assert(min==16 && max==16); }
void sm_add_event_handler(btstack_packet_callback_registration_t *p) { sm_cb=p->callback; }
void sm_request_pairing(hci_con_handle_t h) { assert(h==9); ++pair_requests; crypt=false; }
void sm_just_works_confirm(hci_con_handle_t h) { assert(h==9); ++confirms; }
void sm_bonding_decline(hci_con_handle_t h) { assert(h==9); ++declines; }
uint8_t gap_encryption_key_size(hci_con_handle_t h) { assert(h==9); return crypt?16:0; }
bool gap_secure_connection(hci_con_handle_t h) { assert(h==9); return crypt; }
bool gap_authenticated(hci_con_handle_t h) { assert(h==9); return false; }
void hci_add_event_handler(btstack_packet_callback_registration_t *p) { hci_cb=p->callback; }
int hci_power_control(HCI_POWER_MODE modo) { assert(modo==HCI_POWER_ON); return 0; }
void gap_set_scan_duplicate_filter(bool x) { assert(!x); }
void gap_set_scan_parameters(uint8_t ativo, uint16_t periodo, uint16_t janela) {
    assert(ativo && periodo>=janela);
}
void gap_set_connection_parameters(uint16_t si,uint16_t sw,uint16_t imin,uint16_t imax,
        uint16_t lat,uint16_t sup,uint16_t ce_min,uint16_t ce_max) {
    assert(si==0x60 && sw==0x60 && imin==0x18 && imax==0x28 &&
           lat==0 && sup==0x190 && ce_min==0 && ce_max==0);
}
void gap_start_scan(void) { scanning=true; }
void gap_stop_scan(void) { scanning=false; }
uint8_t gap_connect(const bd_addr_t addr, bd_addr_type_t tipo) {
    assert(!scanning && addr[5]==0xa5 && tipo==1); ++conexoes; return 0;
}
uint8_t gap_disconnect(hci_con_handle_t h) { assert(h==9); return 0; }
uint8_t gap_connect_cancel(void) { ++cancelamentos; return 0; }

void __wrap_gatt_client_init(void) {}
uint8_t __wrap_gatt_client_discover_primary_services(btstack_packet_handler_t cb,hci_con_handle_t h) {
    assert(h==9); gatt_cb=cb; return 0;
}
uint8_t __wrap_gatt_client_discover_characteristics_for_service(
    btstack_packet_handler_t cb,hci_con_handle_t h,gatt_client_service_t *svc) {
    assert(h==9 && svc->start_group_handle && svc->end_group_handle>=svc->start_group_handle);
    ++pedidos; gatt_cb=cb; return 0;
}
uint8_t __wrap_gatt_client_read_value_of_characteristic(btstack_packet_handler_t cb,hci_con_handle_t h,gatt_client_characteristic_t *c) {
    assert(h==9 && c->uuid16==0x2a19 && c->value_handle==13);
    ++leituras; gatt_cb=cb; return 0;
}
#define EVENTO(cb,...) do { uint8_t ar[]={__VA_ARGS__}; \
    ar[1]=sizeof ar-2; assert(cb); cb(HCI_EVENT_PACKET,0,ar,sizeof ar); } while (0)
static void verificar(int linha, const char *trecho) {
    tela_t t; central_tela(&t);
    for (int i=0;i<8;i++) assert(memchr(t.lin[i],0,17));
    if (!strstr(t.lin[linha],trecho)) fprintf(stderr,"Linha %d esperada %s recebida %s\n",linha,trecho,t.lin[linha]);
    assert(strstr(t.lin[linha],trecho));
}
static void candidato(void) {
    EVENTO(hci_cb,GAP_EVENT_ADVERTISING_REPORT,0,0,1,0xa5,0x42,3,4,5,6,200,4,3,3,13,24);
    EVENTO(hci_cb,GAP_EVENT_ADVERTISING_REPORT,0,4,1,0xa5,0x42,3,4,5,6,200,9,8,9,
           'L','A','B','-','B','P','M');
    verificar(4,"LAB-BPM"); verificar(5,"MAC 0605040342A5"); verificar(6,"180D CON");
    central_tick(CONECTAR);
}
static void conexao(void) {
    candidato();
    EVENTO(hci_cb,HCI_EVENT_META_GAP,0,GAP_SUBEVENT_LE_CONNECTION_COMPLETE,0,9,0);
    verificar(1,"TESTE ENLACE");
    relogio+=BLE_LINK_PROBE_MS-1;
    central_tick(NENHUMA);
    verificar(1,"TESTE ENLACE");
    relogio++;
    central_tick(NENHUMA);
#if BLE_PAIR_TEST
    verificar(1,"SEGURANCA BLE");
    unsigned antes=confirms;
    EVENTO(sm_cb,SM_EVENT_PAIRING_STARTED,0,9,0,1,0,0,0,0,0,0);
    EVENTO(sm_cb,SM_EVENT_JUST_WORKS_REQUEST,0,9,0,1,0,0,0,0,0,0,1);
    verificar(3,"B CONFIRMA");
    assert(confirms==antes); // nunca confirma automaticamente
    central_tick(CONECTAR);
    assert(confirms==antes+1);
    crypt=true;
    EVENTO(hci_cb,HCI_EVENT_ENCRYPTION_CHANGE,0,0,9,0,1);
    EVENTO(sm_cb,SM_EVENT_PAIRING_COMPLETE,0,9,0,1,0,0,0,0,0,0,0,0);
    central_tick(NENHUMA);
#endif
    verificar(1,"BUSCA SERVICOS");
}
static void fim(uint8_t st) { EVENTO(gatt_cb,GATT_EVENT_QUERY_COMPLETE,0,9,0,0,0,0,0,st); }
static void saida(void) { EVENTO(hci_cb,HCI_EVENT_DISCONNECTION_COMPLETE,0,0,9,0,0x13); }

static void servico(uint8_t start,uint8_t end,uint16_t uuid) {
    uint8_t ar[28]={GATT_EVENT_SERVICE_QUERY_RESULT,26,9,[8]=start,[10]=end,
        [12]=0xFB,0x34,0x9B,0x5F,0x80,0,0,0x80,0,0x10,0,0,(uint8_t)uuid,(uint8_t)(uuid>>8),0,0};
    gatt_cb(HCI_EVENT_PACKET,0,ar,sizeof ar);
}
static void caract(uint8_t start,uint8_t value,uint8_t end,uint16_t uuid,uint8_t props) {
    uint8_t ar[32]={GATT_EVENT_CHARACTERISTIC_QUERY_RESULT,30,9,
      [8]=start,[10]=value,[12]=end,[14]=props,[16]=0xFB,0x34,0x9B,0x5F,0x80,0,0,0x80,
      0,0x10,0,0,(uint8_t)uuid,(uint8_t)(uuid>>8),0,0};
    gatt_cb(HCI_EVENT_PACKET,0,ar,sizeof ar);
}
#if BLE_INVENTARIO
static btstack_packet_handler_t hr_cb, config_cb;
static gatt_client_notification_t *hr_listener;
static unsigned inscricoes;
void __wrap_gatt_client_listen_for_characteristic_value_updates(
        gatt_client_notification_t *l,btstack_packet_handler_t cb,hci_con_handle_t h,
        gatt_client_characteristic_t *c) {
    assert(h==9 && l && !hr_listener && c->value_handle==8);
    hr_listener=l;
    hr_cb=cb;
}
uint8_t __wrap_gatt_client_write_client_characteristic_configuration(
        btstack_packet_handler_t cb,hci_con_handle_t h,gatt_client_characteristic_t *c,uint16_t config) {
    assert(hr_listener && h==9 && c->value_handle==8 && config==1);
    config_cb=cb;
    ++inscricoes;
    return 0;
}
void __wrap_gatt_client_stop_listening_for_characteristic_value_updates(gatt_client_notification_t *l) {
    assert(l && l==hr_listener);
    hr_listener=NULL;
}
#endif
static void emitir(void) { for (int i=0;i<12;i++) { relogio+=25; central_tick(NENHUMA); } }
int main(void) {
    central_init();
    EVENTO(hci_cb,BTSTACK_EVENT_STATE,0,HCI_STATE_WORKING);
    verificar(0,"HCI OK"); assert(scanning);
    // Dispositivo sem nome, anuncio nao conectavel: nunca iniciar conexao.
    EVENTO(hci_cb,GAP_EVENT_ADVERTISING_REPORT,0,3,0,0x11,0x22,3,4,5,6,200,4,3,3,0x95,0xfe);
    verificar(4,"SEM NOME"); verificar(6,"FE95 NCON");
    central_tick(CONECTAR); assert(!conexoes && scanning);
    // Limpa tabela; a rotina de testes anterior usa candidato HR.
    central_tick(REINICIAR);
    // Se 0x3E ocorrer antes do prazo, GATT e SM nao sao iniciados.
    candidato();
    EVENTO(hci_cb,HCI_EVENT_META_GAP,0,GAP_SUBEVENT_LE_CONNECTION_COMPLETE,0,9,0);
    verificar(1,"TESTE ENLACE");
    unsigned pares_antes=pair_requests;
    assert(!gatt_cb);
    relogio+=10;
    EVENTO(hci_cb,HCI_EVENT_DISCONNECTION_COMPLETE,0,0,9,0,0x3e);
    verificar(1,"FALHA");
    verificar(6,"HCI DESC 3E");
    relogio+=BLE_LINK_PROBE_MS;
    central_tick(NENHUMA);
    assert(!gatt_cb && pair_requests==pares_antes);
    central_tick(REINICIAR);
    conexao();
    servico(1,5,0x1800); servico(6,10,0x180d); fim(0);
    verificar(1,"BUSCA CAMPOS"); assert(pedidos==1);
    caract(2,3,5,0x2a00,2); fim(0); assert(pedidos==2);
    caract(7,8,10,0x2a37,16); fim(0);
    verificar(1,"GATT OK"); verificar(2,"S 2 C 2 HR S");
    verificar(3,"S 1/2 C 1"); verificar(4,"0000180000001000");
    central_tick(PROXIMO); verificar(3,"S 2/2 C 1"); verificar(4,"0000180D00001000");
#if BLE_INVENTARIO
    verificar(7,"LENDO GATT");
    central_tick(CONECTAR);
    assert(!hr_listener);
#endif
    emitir();
#if BLE_INVENTARIO
    verificar(7,"B LER BPM");
    assert(!hr_listener && !pair_requests);
    central_tick(CONECTAR); central_tick(CONECTAR);
    assert(hr_listener && inscricoes==1);
    EVENTO(config_cb,GATT_EVENT_QUERY_COMPLETE,0,9,0,0,0,0,0,0);
    EVENTO(hr_cb,GATT_EVENT_NOTIFICATION,0,9,0,0,0,0,0,8,0,2,0,0,78);
    verificar(3,"BPM 78");
    relogio+=10000;
    central_tick(NENHUMA); verificar(3,"BPM --");
    puts("OK - B explicito depois da descoberta, BPM no OLED e atraso");
#endif
    saida(); verificar(1,"GATT OK"); central_tick(CONECTAR); emitir();
#if BLE_INVENTARIO
    assert(!hr_listener && inscricoes==1);
#endif
    central_tick(REINICIAR); conexao();
    servico(1,5,0x1800); fim(0); caract(2,3,5,0x2a00,2); fim(0);
    verificar(2,"S 1 C 1 HR N"); emitir();
    central_tick(REINICIAR); saida(); verificar(1,BLE_INVENTARIO ? "INVENTARIO BLE" : "BUSCANDO BLE"); conexao();
    servico(1,5,0x1800); fim(0); fim(5);
    verificar(1,"GATT PARCIAL"); verificar(2,"HR ?");
    emitir();
    central_tick(REINICIAR); saida(); conexao();
    servico(1,5,0x1800); saida(); verificar(1,"GATT PARCIAL"); emitir();
    central_tick(REINICIAR); conexao();
    servico(11,15,0x180f); fim(0);
    caract(12,13,15,0x2a19,0x12); fim(0);
    verificar(1,"LE BATERIA"); assert(leituras==1);
    EVENTO(gatt_cb,GATT_EVENT_CHARACTERISTIC_VALUE_QUERY_RESULT,0,9,0,0,0,0,0,13,0,1,0,72);
    fim(0); verificar(1,"GATT OK"); verificar(6,"BATERIA 72%"); emitir();
    central_tick(REINICIAR); saida(); conexao();
    servico(11,15,0x180f); fim(0); caract(12,13,15,0x2a19,0x12); fim(0);
    fim(5); verificar(6,"BAT ERRO 05");
    central_tick(REINICIAR); saida(); conexao();
    servico(11,15,0x180f); fim(0); caract(12,13,15,0x2a19,0x12); fim(0);
    EVENTO(gatt_cb,GATT_EVENT_CHARACTERISTIC_VALUE_QUERY_RESULT,0,9,0,0,0,0,0,13,0,1,0,101);
    fim(0); verificar(6,"DADO INVALID");
    // Desconexao durante a descoberta: nao inicia consultas adicionais.
    central_tick(REINICIAR); saida(); conexao();
    unsigned antes=pedidos;
    fim(ATT_ERROR_HCI_DISCONNECT_RECEIVED);
    saida();
    verificar(1,"GATT PARCIAL"); verificar(6,"HCI DESC 13");
    assert(pedidos==antes);
    central_tick(CONECTAR); emitir(); // permite repetir relatorio com zero servicos
#if BLE_PAIR_TEST
    central_tick(REINICIAR);
    candidato();
    EVENTO(hci_cb,HCI_EVENT_META_GAP,0,GAP_SUBEVENT_LE_CONNECTION_COMPLETE,0,9,0);
    relogio+=BLE_LINK_PROBE_MS;
    central_tick(NENHUMA);
    EVENTO(sm_cb,SM_EVENT_JUST_WORKS_REQUEST,0,9,0,1,0,0,0,0,0,0,1);
    unsigned anteriores=confirms;
    // Remoto rejeita antes da confirmacao.
    EVENTO(sm_cb,SM_EVENT_PAIRING_COMPLETE,0,9,0,1,0,0,0,0,0,0,5,3);
    assert(confirms==anteriores);
    central_tick(NENHUMA); saida();
    verificar(1,"FALHA"); verificar(6,"HCI DESC 13");
    assert(pair_requests>0 && confirms>0);
#endif
    uint8_t v=55,k=0;
    assert(bateria_percentual(&v,1,&k) && k==55);
    assert(!bateria_percentual(&v,2,&k) && k==55);
    v=101;assert(!bateria_percentual(&v,1,&k));
    puts("OK - fluxo inventario e bateria simulados");
    return 0;
}
