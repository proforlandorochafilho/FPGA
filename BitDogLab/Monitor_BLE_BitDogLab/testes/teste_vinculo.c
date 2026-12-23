/* Executa as máquinas de estado C sem gravar chaves nem abrir rádio ou USB.
   Os eventos e os valores de segurança são simulados, inclusive os sucessos. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "central.h"
#include "seguranca_ble.h"
#include "xiaomi_ble.h"
#if BLE_LINK_ONLY || !BLE_PAIR_TEST || !BLE_BOND_TEST || BLE_LINK_PROBE_MS != 5000
#error "Teste exclusivo para o modo de vinculo SC"
#endif

uint32_t relogio;
static btstack_packet_handler_t hci, sm;
static bool busca, sc, autorizado;
static uint8_t tamanho;
static unsigned configurado, pedidos, aceites, recusas, descobertas, janelas, desligamentos;
static const uint8_t alvo[] = {6,5,4,3,0x42,0xa5};

void hci_add_event_handler(btstack_packet_callback_registration_t *e){hci=e->callback;}
void sm_add_event_handler(btstack_packet_callback_registration_t *e){sm=e->callback;}
void sm_set_io_capabilities(uint8_t io){assert(io==IO_CAPABILITY_NO_INPUT_NO_OUTPUT);configurado|=1;}
void sm_set_authentication_requirements(uint8_t req){
    assert(req==(SM_AUTHREQ_SECURE_CONNECTION|SM_AUTHREQ_BONDING));configurado|=2;
}
void sm_set_secure_connections_only_mode(bool ativo){assert(ativo);configurado|=4;}
void sm_set_encryption_key_size_range(uint8_t min,uint8_t max){
    assert(min==16 && max==16);configurado|=8;
}
void sm_request_pairing(hci_con_handle_t h){assert(h==9);++pedidos;}
void sm_just_works_confirm(hci_con_handle_t h){assert(h==9);++aceites;}
void sm_bonding_decline(hci_con_handle_t h){assert(h==9);++recusas;}
bool gap_secure_connection(hci_con_handle_t h){assert(h==9);return sc;}
uint8_t gap_encryption_key_size(hci_con_handle_t h){assert(h==9);return tamanho;}
bool gap_authenticated(hci_con_handle_t h){assert(h==9);return false;}
void gap_start_scan(void){busca=true;}
void gap_stop_scan(void){busca=false;}
void gap_set_connection_parameters(uint16_t si,uint16_t sw,uint16_t min,uint16_t max,
    uint16_t lat,uint16_t sup,uint16_t cmin,uint16_t cmax){
    assert(si==0x60 && sw==0x60 && lat==0 && sup==0x190 && cmin==0 && cmax==0);
    assert(min==24 && max==40);
}
uint8_t gap_connect(const bd_addr_t addr,bd_addr_type_t tipo){
    assert(!busca && !memcmp(addr,alvo,6) && tipo==0);
    return 0;
}
uint8_t gap_disconnect(hci_con_handle_t h){assert(h==9);++desligamentos;return 0;}
uint8_t gap_connect_cancel(void){abort();}
uint8_t gatt_client_discover_primary_services(btstack_packet_handler_t cb,hci_con_handle_t h){
    assert(autorizado && sc && tamanho==16 && cb && h==9);++descobertas;
    return 0;
}
void xble_reset(void){}
void xble_clear_key(void){}
void xble_usb_tick(bool aceitar){
    if(aceitar){assert(autorizado && sc && tamanho==16);++janelas;}
}
bool xble_key_ready(void){return false;}
void xble_cancel(void){}
void xble_link_lost(void){}
void xble_tick(void){}
void xble_report(void){abort();}
void xble_start(hci_con_handle_t h,const inventario_t *i){(void)h;(void)i;abort();}
xble_state_t xble_state(void){return XBLE_IDLE;}
const char *xble_label(void){return "";}
bool xble_battery_private(uint8_t *v){(void)v;return false;}
bool xble_proof_ok(void){return false;}
bool xble_health_snapshot(xstats_t *s,unsigned *n,bool *a){(void)s;(void)n;(void)a;return false;}

#define EVENTO(cb,...) do {uint8_t p[]={__VA_ARGS__};p[1]=sizeof p-2;assert(cb); \
    cb(HCI_EVENT_PACKET,0,p,sizeof p);}while(0)
#define JUST_WORKS(secure) EVENTO(sm,SM_EVENT_JUST_WORKS_REQUEST,0,9,0,0,0xa5,0x42,3,4,5,6,secure)
#define PAREADO(status) EVENTO(sm,SM_EVENT_PAIRING_COMPLETE,0,9,0,0,0xa5,0x42,3,4,5,6,status,0)
#define REATIVADO(status) EVENTO(sm,SM_EVENT_REENCRYPTION_COMPLETE,0,9,0,0,0xa5,0x42,3,4,5,6,status)
static void abrir(void){
    unsigned antes=pedidos;
    autorizado=false;sc=false;tamanho=0;
    central_tick(REINICIAR);
    assert(busca);
    EVENTO(hci,GAP_EVENT_ADVERTISING_REPORT,0,0,0,0xa5,0x42,3,4,5,6,201,4,3,3,0x95,0xfe);
    central_tick(CONECTAR);
    assert(!busca);
    EVENTO(hci,HCI_EVENT_META_GAP,0,GAP_SUBEVENT_LE_CONNECTION_COMPLETE,0,9,0,
           0,0,0xa5,0x42,3,4,5,6,0,0,0,0,0,0,0,0,0,0,0,0,24,0,0,0,0x90,1,0);
    relogio+=4999;
    central_tick(NENHUMA);
    assert(pedidos==antes);
    relogio++;
    central_tick(NENHUMA);
    assert(pedidos==antes+1);
    central_tick(NENHUMA); /* SM solicitado, nenhuma janela USB ainda */
}
static void fechar(void){
    EVENTO(hci,HCI_EVENT_DISCONNECTION_COMPLETE,0,0,9,0,0x16);
    autorizado=false;
    central_tick(NENHUMA);
}
static void confirmar(void){
    unsigned antes=aceites;
    central_tick(CONECTAR); /* o clique antes de o evento chegar deve ser ignorado */
    EVENTO(sm,SM_EVENT_PAIRING_STARTED,0,9,0,0,0xa5,0x42,3,4,5,6);
    JUST_WORKS(1);
    central_tick(NENHUMA);
    assert(aceites==antes);
    central_tick(CONECTAR);
    central_tick(CONECTAR);
    assert(aceites==antes+1);
}
static void resultado(bool esperado){
    unsigned d=descobertas,j=janelas;
    autorizado=esperado;
    central_tick(NENHUMA);
    central_tick(NENHUMA);
    assert(descobertas==d+(esperado?1u:0u));
    assert((janelas>j)==esperado);
    fechar();
}
static void testar_pareamento(bool seguro,uint8_t bytes,uint8_t status,bool esperado){
    abrir();confirmar();
    sc=seguro;tamanho=bytes;
    PAREADO(status);
    resultado(esperado);
}
static void testar_reencriptacao(bool seguro,uint8_t bytes,uint8_t status,bool esperado){
    abrir();
    unsigned antes=aceites;
    EVENTO(sm,SM_EVENT_REENCRYPTION_STARTED,0,9,0,0,0xa5,0x42,3,4,5,6);
    sc=seguro;tamanho=bytes;
    REATIVADO(status);
    resultado(esperado);
    assert(aceites==antes);
}
int main(void){
    central_init();
    assert(configurado==15);
    EVENTO(hci,BTSTACK_EVENT_STATE,0,HCI_STATE_WORKING);
    abrir();
    JUST_WORKS(0);
    sc=true;tamanho=16;
    REATIVADO(0); /* evento tardio nunca reverte a recusa */
    central_tick(CONECTAR);
    assert(recusas==1 && !aceites);
    fechar();
    abrir();
    JUST_WORKS(1);
    sc=true;tamanho=16;
    REATIVADO(0); /* fora de SEG_ESPERA, não substitui a confirmação */
    central_tick(NENHUMA);
    PAREADO(0); /* sem B, mesmo que o evento diga sucesso */
    resultado(false);
    abrir();
    JUST_WORKS(1);
    unsigned n=desligamentos;
    central_tick(REINICIAR);
    assert(recusas==2 && desligamentos==n+1);
    fechar();
    abrir();confirmar();
    sc=true;tamanho=16;
    REATIVADO(0); /* em SEG_CONFIRMADO, ainda aguarda PAIRING_COMPLETE */
    resultado(false);
    testar_pareamento(false,16,0,false);
    testar_pareamento(true,15,0,false);
    testar_pareamento(true,16,5,false);
    testar_pareamento(true,16,0,true);
    testar_reencriptacao(false,16,0,false);
    testar_reencriptacao(true,15,0,false);
    testar_reencriptacao(true,16,5,false);
    testar_reencriptacao(true,16,0,true);
    assert(descobertas==2);
    puts("OK - consentimento B, cancelamento, recusas, tamanho 16 e SC em pareamento e re-encriptacao.");
    return 0;
}
