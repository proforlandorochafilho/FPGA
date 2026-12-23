#pragma once
/* Teste integrado do modo Monitor com dublês de rádio, tempo, serial e
 * a mesma chave fictícia dos vetores públicos do teste local de protocolo.
 * As funções de produção, de central_init a visor_render, são vinculadas juntas. */
#include "xiaomi_frame.h"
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
static unsigned configurado, pedidos, aceites, recusas, descobertas, conexoes, desligamentos;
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
    ++conexoes;assert(!busca && !memcmp(addr,alvo,6) && tipo==0);
    return 0;
}
uint8_t gap_disconnect(hci_con_handle_t h){assert(h==9);++desligamentos;return 0;}
uint8_t gap_connect_cancel(void){abort();}
#define EVENTO(cb,...) do {uint8_t p[]={__VA_ARGS__};p[1]=sizeof p-2;assert(cb); \
    cb(HCI_EVENT_PACKET,0,p,sizeof p);}while(0)
#define JUST_WORKS(secure) EVENTO(sm,SM_EVENT_JUST_WORKS_REQUEST,0,9,0,0,0xa5,0x42,3,4,5,6,secure)
#define PAREADO(status) EVENTO(sm,SM_EVENT_PAIRING_COMPLETE,0,9,0,0,0xa5,0x42,3,4,5,6,status,0)
#define REATIVADO(status) EVENTO(sm,SM_EVENT_REENCRYPTION_COMPLETE,0,9,0,0,0xa5,0x42,3,4,5,6,status)
#if BLE_AUTONOMO
/* Qualquer tentativa de buscar material de sessao na USB falha o teste. */
int getchar_timeout_us(uint32_t t) { (void)t;abort(); }
#else
static const char *usb="";
int getchar_timeout_us(uint32_t t) { (void)t;return *usb?(unsigned char)*usb++:-1; }
#endif
static void unhex(const char*s,uint8_t*out,size_t n) {
    for(size_t i=0;i<n;i++) { unsigned x;assert(sscanf(s+2*i,"%2x",&x)==1);out[i]=(uint8_t)x; }
}
static btstack_packet_handler_t cb;
static uint8_t tx[8192];
static size_t tx_n;
static unsigned subs, requests, stops;
static uint8_t cccd_status, write_status;
static uint16_t mock_mtu=23;
static bool listened;
uint8_t gatt_client_get_mtu(hci_con_handle_t h,uint16_t *mtu) { assert(h==9);*mtu=mock_mtu;return 0; }
void gatt_client_listen_for_characteristic_value_updates(gatt_client_notification_t*l,btstack_packet_handler_t c,hci_con_handle_t h,gatt_client_characteristic_t*r) {
    (void)l;assert(h==9 && r->value_handle==0x16 && !listened);listened=true;cb=c;
}
void gatt_client_stop_listening_for_characteristic_value_updates(gatt_client_notification_t*l) {
    (void)l;assert(listened);listened=false;stops++;
}
uint8_t gatt_client_write_client_characteristic_configuration(btstack_packet_handler_t c,hci_con_handle_t h,gatt_client_characteristic_t*r,uint16_t v) {
    assert(h==9&&r->value_handle==0x16&&v==1&&listened&&c==cb);subs++;return cccd_status;
}
uint8_t gatt_client_request_can_write_without_response_event(btstack_packet_handler_t c,hci_con_handle_t h) {
    assert(h==9&&c==cb);requests++;return 0;
}
uint8_t gatt_client_write_value_of_characteristic_without_response(hci_con_handle_t h,uint16_t val,uint16_t n,uint8_t*p) {
    assert(h==9&&val==0x19&&n<=mock_mtu-3&&tx_n+n<=sizeof tx);
    if(write_status) return write_status;
    memcpy(tx+tx_n,p,n);tx_n+=n;return 0;
}
static void query_complete(uint8_t status) {
    uint8_t a[]={GATT_EVENT_QUERY_COMPLETE,7,9,0,0,0,0,0,status};
    cb(HCI_EVENT_PACKET,0,a,sizeof a);
}
static void can_write(void) {
    uint8_t a[]={GATT_EVENT_CAN_WRITE_WITHOUT_RESPONSE,2,9,0};
    cb(HCI_EVENT_PACKET,0,a,sizeof a);
}
static void notify(const uint8_t*p,size_t n,uint16_t val) {
    uint8_t a[128]={GATT_EVENT_NOTIFICATION,0,9,0,0,0,0,0,(uint8_t)val,(uint8_t)(val>>8),(uint8_t)n,(uint8_t)(n>>8)};
    assert(n+12<=sizeof a);
    a[1]=(uint8_t)(10+n);
    memcpy(a+12,p,n);
    cb(HCI_EVENT_PACKET,0,a,(uint16_t)(12+n));
    central_tick(NENHUMA);
}
static const uint8_t rsp[]={2,1,3,0,2,1,9,2,2,0,0,0x80,3,2,0,3,0,4,2,0,0x80,0x3e};
static btstack_packet_handler_t consulta, leitura;
static unsigned leituras;
uint8_t gatt_client_discover_primary_services(btstack_packet_handler_t c,hci_con_handle_t h){
    assert(autorizado && sc && tamanho==16 && c && h==9);
    ++descobertas;consulta=c;return 0;
}
uint8_t gatt_client_discover_characteristics_for_service(btstack_packet_handler_t c,hci_con_handle_t h,gatt_client_service_t *s){
    assert(h==9 && c==consulta && (s->uuid16==0xfe95 || s->uuid16==0x180f));return 0;
}
uint8_t gatt_client_read_value_of_characteristic(btstack_packet_handler_t c,hci_con_handle_t h,gatt_client_characteristic_t *campo){
    assert(h==9 && campo->uuid16==0x2a19 && !leitura);leitura=c;++leituras;return 0;
}
void gatt_event_service_query_result_get_service(const uint8_t *p,gatt_client_service_t *s){
    *s=(gatt_client_service_t){.uuid16=test_u16(p+4)};
}
void gatt_event_characteristic_query_result_get_characteristic(const uint8_t *p,gatt_client_characteristic_t *c){
    *c=(gatt_client_characteristic_t){.uuid16=test_u16(p+4),.value_handle=p[6],.properties=p[7]};
}
#define FIM(cbk) EVENTO(cbk,GATT_EVENT_QUERY_COMPLETE,0,9,0,0,0,0,0,0)
#define ADV(tipo,sufixo) EVENTO(hci,GAP_EVENT_ADVERTISING_REPORT,0,0,tipo,sufixo,0x42,3,4,5,6,201,4,3,3,0x95,0xfe)
#if BLE_AUTONOMO
#define CONEXAO_PEER(status,tipo,sufixo) EVENTO(hci,HCI_EVENT_META_GAP,0,GAP_SUBEVENT_LE_CONNECTION_COMPLETE,status,9,0,0,tipo,sufixo,0x42,3,4,5,6)
#define CONEXAO(status) CONEXAO_PEER(status,0,0xa5)
#else
#define CONEXAO(status) EVENTO(hci,HCI_EVENT_META_GAP,0,GAP_SUBEVENT_LE_CONNECTION_COMPLETE,status,9,0)
#endif
#define QUEDA(cod) EVENTO(hci,HCI_EVENT_DISCONNECTION_COMPLETE,0,0,9,0,cod)
static void valor_bat(unsigned valor){
    assert(leitura);
    EVENTO(leitura,GATT_EVENT_CHARACTERISTIC_VALUE_QUERY_RESULT,0,9,0,0,0,0,0,0x36,0,1,0,(uint8_t)valor);
    FIM(leitura);leitura=NULL;
}
static visor_t tela(void){
    tela_t t;
    uint8_t fb[1025];
    central_tela(&t);
    visor_render(fb,&t);
    return t.monitor;
}
static void drenar(void){
    for(int i=0;i<16;i++){
        central_tick(NENHUMA);
        if(xble_state()!=XBLE_SEND)return;
        can_write();
    }
    assert(0);
}
static void receber(uint8_t seq,const char *hex){
    uint8_t p[90], f[100];size_t n=strlen(hex)/2;
    assert(n<=sizeof p);unhex(hex,p,n);
    size_t l=xframe_make(f,sizeof f,3,seq,p,n);assert(l);
    notify(f,l,0x16);
}
static void inventario_simulado(void){
    EVENTO(consulta,GATT_EVENT_SERVICE_QUERY_RESULT,0,9,0,0x95,0xfe);
    EVENTO(consulta,GATT_EVENT_SERVICE_QUERY_RESULT,0,9,0,0x0f,0x18);
    FIM(consulta);
    EVENTO(consulta,GATT_EVENT_CHARACTERISTIC_QUERY_RESULT,0,9,0,0x5e,0,0x16,16);
    EVENTO(consulta,GATT_EVENT_CHARACTERISTIC_QUERY_RESULT,0,9,0,0x5f,0,0x19,4);
    FIM(consulta);
    EVENTO(consulta,GATT_EVENT_CHARACTERISTIC_QUERY_RESULT,0,9,0,0x19,0x2a,0x36,18);
    FIM(consulta);
    valor_bat(100);
}
static void ate_verificacao(void){
    central_tick(NENHUMA);assert(xble_state()==XBLE_CCCD);
    query_complete(0);drenar();
    uint8_t rx[64];size_t len=xframe_make(rx,sizeof rx,2,0,rsp,sizeof rsp);
    notify(rx,len,0x16);drenar();
    receber(0,"01010801101a1a37fa01340a10202122232425262728292a2b2c2d2e2f122017aa8eecac21d9d71cba6ea653d126d77abc2f4d0357f1cce01d433d40e42235");
    drenar();
}
static void autenticar_monitor(void){
    ate_verificacao();
    assert(xble_proof_ok()&&!xble_key_ready());
    receber(1,"01010801101b1a078a020408011007");drenar();
    receber(2,"01020d0804c0108a9efb3c14c5b1");drenar();
    visor_t t=tela();
    assert(t.ativo && t.pagina==1 && t.bat==100 && !t.bpm && !t.amostras && t.passos==UINT32_MAX);
}
static const char *regular="01020d0204ee608136fd3c1e64c74b0efaab2b6c43";
static const char *passos="01020d0204ee608936fd341ecd";
