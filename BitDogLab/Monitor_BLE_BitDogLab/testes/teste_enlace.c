/* Compila central.c sem SDK. Testa o fluxo e os parâmetros solicitados,
   não a escolha real de intervalo pelo controlador nem o rádio físico. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "central.h"
#include "seguranca_ble.h"
#include "xiaomi_ble.h"
#if !BLE_LINK_ONLY || BLE_PAIR_TEST || BLE_LINK_PROBE_MS != 5000
#error "Teste exclusivo do modo de enlace de cinco segundos"
#endif
uint32_t relogio;
static btstack_packet_handler_t hci;
static bool busca;
static unsigned chamadas, tentativas, desligamentos;
static const uint8_t alvo[] = {6,5,4,3,0x42,0xa5};

void hci_add_event_handler(btstack_packet_callback_registration_t *e){hci=e->callback;}
void gap_start_scan(void){busca=true;}
void gap_stop_scan(void){busca=false;}
void gap_set_connection_parameters(uint16_t si,uint16_t sw,uint16_t min,uint16_t max,
    uint16_t lat,uint16_t sup,uint16_t cmin,uint16_t cmax){
    assert(chamadas==tentativas);
    bool b = "ABBA"[chamadas%4]=='B';
    assert(si==0x60 && sw==0x60 && lat==0 && sup==0x190 && cmin==0 && cmax==0);
    assert(min==(b?12:24) && max==(b?12:40));
    ++chamadas;
}
uint8_t gap_connect(const bd_addr_t addr,bd_addr_type_t tipo){
    assert(!busca && !memcmp(addr,alvo,6) && tipo==0);
    assert(chamadas==tentativas+1);
    ++tentativas;
    return 0;
}
uint8_t gap_disconnect(hci_con_handle_t h){assert(h==9);++desligamentos;return 0;}
uint8_t gap_connect_cancel(void){abort();}
void seg_init(seg_t *s){memset(s,0,sizeof *s);s->handle=HCI_CON_HANDLE_INVALID;}
void seg_iniciar(seg_t *s,hci_con_handle_t h,bool permitido){
    assert(h==9 && !permitido);s->handle=h;
}
void seg_cancelar(seg_t *s){s->handle=HCI_CON_HANDLE_INVALID;}
void seg_evento(seg_t *s,uint8_t t,const uint8_t *p,uint16_t n){
    (void)s;(void)t;(void)p;(void)n;abort();
}
void seg_confirmar(seg_t *s){(void)s;abort();}
const char *seg_rotulo(seg_estado_t e){(void)e;abort();}
void xble_reset(void){}
void xble_clear_key(void){}
void xble_usb_tick(bool aceitar){assert(!aceitar);}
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

#define EVENTO(...) do {uint8_t p[]={__VA_ARGS__};p[1]=sizeof p-2;assert(hci); \
    hci(HCI_EVENT_PACKET,0,p,sizeof p);}while(0)
static void anuncio(uint8_t tipo,uint8_t final){
    EVENTO(GAP_EVENT_ADVERTISING_REPORT,0,tipo,0,final,0x42,3,4,5,6,201,4,3,3,0x95,0xfe);
}
static void tentar(unsigned i,bool cedo){
    central_tick(REINICIAR);
    assert(busca);
    anuncio(0,0xcc); /* outro dispositivo */
    central_tick(CONECTAR);
    assert(busca && tentativas==i);
    anuncio(3,0xa5); /* alvo, mas sem ADV_IND */
    central_tick(CONECTAR);
    assert(busca && tentativas==i);
    anuncio(0,0xa5);
    central_tick(CONECTAR);
    assert(!busca && tentativas==i+1);
    EVENTO(HCI_EVENT_META_GAP,0,GAP_SUBEVENT_LE_CONNECTION_COMPLETE,0,9,0,
           0,0,0xa5,0x42,3,4,5,6,0,0,0,0,0,0,0,0,0,0,0,0,24,0,0,0,0x90,1,0);
    unsigned antes=desligamentos;
    relogio+=cedo ? (i?380u:345u) : 4999u;
    central_tick(NENHUMA);
    assert(desligamentos==antes);
    if(cedo){
        EVENTO(HCI_EVENT_DISCONNECTION_COMPLETE,0,0,9,0,0x3e);
        central_tick(CONECTAR); /* repete a mensagem sem somar tentativa */
        relogio+=6000;
        central_tick(NENHUMA);
        assert(desligamentos==antes);
    } else {
        ++relogio;
        central_tick(NENHUMA);
        assert(desligamentos==antes+1);
        central_tick(NENHUMA);
        assert(desligamentos==antes+1);
        EVENTO(HCI_EVENT_DISCONNECTION_COMPLETE,0,0,9,0,0x16);
        assert(busca);
    }
}
int main(void){
    central_init();
    EVENTO(BTSTACK_EVENT_STATE,0,HCI_STATE_WORKING);
    tentar(0,true);
    relogio=UINT32_MAX-1000u; /* a janela atravessa a volta do relógio */
    tentar(1,false);
    tentar(2,true);
    tentar(3,false);
    assert(tentativas==4 && desligamentos==2);

    return 0;
}
