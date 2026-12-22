#include "radio.h"
#include "btstack.h"
#include <assert.h>
#include <stdio.h>
uint32_t fake_ms;
unsigned mock_scan,mock_connect,mock_disconnect,mock_adv,mock_write_count,mock_notify_count;
uint8_t mock_payload[12],mock_adv_data[31];
btstack_packet_handler_t mock_hci,mock_gatt,mock_att,mock_listener;
att_write_callback_t mock_write;
att_read_callback_t mock_read;

static const uint8_t svc[16]={0x6e,0x40,0xa0,0x01,0xb5,0xa3,0xf3,0x93,0xe0,0xa9,0xe5,0x0e,0x24,0xdc,0xca,0x9e};
static void adv_make(uint8_t adv[31]){
    adv[0]=2;adv[1]=1;adv[2]=6;adv[3]=21;adv[4]=0x21;
    for(unsigned i=0;i<16;i++)adv[5+i]=svc[15-i];
    for(unsigned i=0;i<4;i++)adv[21+i]=(uint8_t)(0x42444c31u>>(8*i));
    adv[25]=5;adv[26]=9;memcpy(adv+27,"BDL2",4);
}
static void hci(uint8_t*p,unsigned n){mock_hci(4,0,p,n);}
#if RGB_ROLE==1
static void gatt(uint8_t*p,unsigned n){mock_gatt(4,0,p,n);}
static void complete(void){uint8_t p[]={GATT_EVENT_QUERY_COMPLETE,3,1,0,0};gatt(p,sizeof p);}
#endif
int main(void){
    controle_rgb_t local={7,{12,34,56}},remote={3,{88,77,66}};
    radio_init();assert(!radio_view().online);
    uint8_t working[]={BTSTACK_EVENT_STATE,1,HCI_STATE_WORKING};hci(working,sizeof working);
    fake_ms=500;radio_tick(&local);
#if RGB_ROLE==1
    assert(mock_scan==1);
    uint8_t adv[43]={GAP_EVENT_ADVERTISING_REPORT,41,0,0};adv[11]=31;adv_make(adv+12);
    adv[33]^=1;hci(adv,sizeof adv);assert(!mock_connect);
    adv[33]^=1;hci(adv,sizeof adv);assert(mock_connect==1);
#else
    assert(mock_adv==1);
    uint8_t expected[31];adv_make(expected);assert(!memcmp(mock_adv_data,expected,31));
#endif
    uint8_t connected[]={HCI_EVENT_META_GAP,4,GAP_SUBEVENT_LE_CONNECTION_COMPLETE,0,1,0};
    hci(connected,sizeof connected);
#if RGB_ROLE==1
    gatt_client_service_t serv={.start_group_handle=1,.end_group_handle=10};memcpy(serv.uuid128,svc,16);
    uint8_t s[sizeof serv+2]={GATT_EVENT_SERVICE_QUERY_RESULT};memcpy(s+2,&serv,sizeof serv);gatt(s,sizeof s);complete();
    gatt_client_characteristic_t chr={.value_handle=5,.properties=0x18};memcpy(chr.uuid128,svc,16);chr.uuid128[3]=2;
    uint8_t c[sizeof chr+2]={GATT_EVENT_CHARACTERISTIC_QUERY_RESULT};memcpy(c+2,&chr,sizeof chr);gatt(c,sizeof c);complete();complete();
    assert(mock_listener && radio_view().online);
    radio_tick(&local);assert(mock_write_count==1);
    rgb_rx_t tx={0};assert(rgb_accept(&tx,mock_payload,12,1,0x42444c31,500));assert(tx.state.percentual[1]==34);
    assert(radio_view().tx_total==0);complete();assert(radio_view().tx_total==1);
    uint8_t notify[20]={GATT_EVENT_NOTIFICATION,18,1,0,5,0,12,0};
    rgb_encode(notify+8,2,0x42444c31,1,&remote);
    mock_listener(4,0,notify,sizeof notify);
#else
    assert(!radio_view().online);
    uint8_t cccd[]={1,0};assert(mock_write(1,6,0,0,cccd,2)==0);
    uint8_t v[2];assert(mock_read(1,6,0,v,2)==2 && v[0]==1);
    assert(radio_view().online);
    radio_tick(&local);assert(mock_notify_count==1);
    rgb_rx_t tx={0};assert(rgb_accept(&tx,mock_payload,12,2,0x42444c31,500));assert(tx.state.percentual[1]==34);
    uint8_t p[12];
    rgb_encode(p,1,0x42444c31,1,&remote);
    assert(mock_write(1,5,0,0,p,12)==0);
    assert(mock_write(1,5,0,0,p,12)!=0);
#endif
    assert(radio_view().rx_total==1);
    
    radio_view_t view=radio_view();assert(view.rx.state.percentual[0]==88);
    fake_ms=1000;assert(!rgb_fresh(&view.rx,fake_ms));assert(rgb_output(&view.rx,fake_ms).habilitados==0);
    fake_ms=4000;radio_tick(&local);assert(mock_disconnect==1 && !radio_view().online);
    uint8_t disc[]={HCI_EVENT_DISCONNECTION_COMPLETE,4,0,1,0,0x13};hci(disc,sizeof disc);
    fake_ms=4500;radio_tick(&local);
#if RGB_ROLE==1
    assert(mock_scan==2 && !mock_listener);
#else
    assert(mock_adv==2);
#endif
    printf("OK: fluxo BLE P%d (simulado), descoberta/CCCD, TX/RX e reconexao.\n",RGB_ROLE);
}
