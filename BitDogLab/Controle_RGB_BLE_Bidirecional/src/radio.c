#include "radio.h"
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "btstack.h"
#include <stdio.h>
#include <string.h>
#ifndef RGB_ROLE
#error Defina RGB_ROLE 1 ou 2
#endif
#ifndef RGB_PAIR_ID
#define RGB_PAIR_ID 0x42444C31u
#endif
#if RGB_ROLE == 2
#include "rgb_link.h"
#define VALUE_HANDLE ATT_CHARACTERISTIC_6E40A002_B5A3_F393_E0A9_E50E24DCCA9E_01_VALUE_HANDLE
#define CCCD_HANDLE ATT_CHARACTERISTIC_6E40A002_B5A3_F393_E0A9_E50E24DCCA9E_01_CLIENT_CONFIGURATION_HANDLE
#endif

/* UUID em ordem de impressao BTstack; ordem inversa nos anuncios BLE. */
static const uint8_t service_uuid[16]={0x6e,0x40,0xa0,0x01,0xb5,0xa3,0xf3,0x93,0xe0,0xa9,0xe5,0x0e,0x24,0xdc,0xca,0x9e};
#if RGB_ROLE == 1
static const uint8_t char_uuid[16]={0x6e,0x40,0xa0,0x02,0xb5,0xa3,0xf3,0x93,0xe0,0xa9,0xe5,0x0e,0x24,0xdc,0xca,0x9e};
static gatt_client_service_t service;
static gatt_client_characteristic_t rgb_characteristic;
static gatt_client_notification_t listener;
static bool found_service,found_char,listening,write_pending;
static uint32_t write_started;
#else
static bool notify_on,notify_pending;
static uint8_t adv[31];
#endif
typedef enum { INIT, RETRY, SCAN, ADV, CONNECT, SERVICES, CHARS, SUBSCRIBE,
               ONLINE, CANCEL, DISCONNECT, ERROR } phase_t;
static phase_t phase;
static const char *const labels[]={"INICIA HCI","RECONEXAO","BUSCA P2","ANUNCIA P2","CONECTANDO","GATT SERV","GATT CHAR","GATT CCCD","BLE OK","CANCELANDO","DESCONECTA","ERRO RADIO"};
static hci_con_handle_t link=HCI_CON_HANDLE_INVALID;
static btstack_packet_callback_registration_t hci_cb;
static radio_view_t view;
static uint32_t phase_start,last_tx,last_log;
static uint16_t sequence;
static bool initialized;
static controle_rgb_t command;
static uint8_t tx_data[RGB_FRAME_SIZE];
static uint32_t now(void){return to_ms_since_boot(get_absolute_time());}
static void phase_set(phase_t p){
    phase=p;phase_start=now();view.status=labels[p];view.online=(p==ONLINE);
    printf("[BLE P%d] %s\n",RGB_ROLE,labels[p]);
}
static void reset_session(void){
    view.rx=(rgb_rx_t){0};sequence=0;
#if RGB_ROLE == 1
    write_pending=false;
    if(listening){gatt_client_stop_listening_for_characteristic_value_updates(&listener);listening=false;}
    found_service=found_char=false;
#else
    notify_on=notify_pending=false;
#endif
}
static void retry(void){
    reset_session();link=HCI_CON_HANDLE_INVALID;phase_set(RETRY);
}
static void close_link(const char *why,unsigned rc){
    printf("[BLE P%d] %s status=%02X\n",RGB_ROLE,why,rc);
    view.rx.valid=false;
    if(link!=HCI_CON_HANDLE_INVALID){
        phase_set(DISCONNECT);
        if(gap_disconnect(link))phase_set(ERROR);
    }else if(phase==CONNECT){
        phase_set(CANCEL);
        if(gap_connect_cancel())phase_set(ERROR);
    }else retry();
}
static bool receive(const uint8_t *data,uint16_t len){
    if(!rgb_accept(&view.rx,data,len,3-RGB_ROLE,RGB_PAIR_ID,now())){
        ++view.rejected;return false;
    }
    ++view.rx_total;return true;
}
static void online(void){
    last_tx=now()-RGB_TX_MS;
    phase_set(ONLINE);
}
#if RGB_ROLE == 1
/* A placa 1 so conecta a anuncios com o UUID do projeto e ID de par. */
static bool target_ad(const uint8_t *data,unsigned n){
    unsigned i=0;
    while(i<n){
        unsigned len=data[i];if(!len)break;
        if(len>n-i-1u)return false;
        if(len==21u && data[i+1]==0x21u){
            bool match=true;
            for(unsigned j=0;j<16;j++)if(data[i+2+j]!=service_uuid[15-j])match=false;
            for(unsigned j=0;j<4;j++)if(data[i+18+j]!=(uint8_t)(RGB_PAIR_ID>>(8*j)))match=false;
            if(match)return true;
        }
        i+=len+1;
    }
    return false;
}
static void gatt_event(uint8_t type,uint16_t channel,uint8_t *p,uint16_t n){
    (void)channel;(void)n;
    if(type!=HCI_EVENT_PACKET || link==HCI_CON_HANDLE_INVALID)return;
    switch(hci_event_packet_get_type(p)){
    case GATT_EVENT_SERVICE_QUERY_RESULT:
        if(phase==SERVICES){
            gatt_client_service_t s;
            gatt_event_service_query_result_get_service(p,&s);
            if(!memcmp(s.uuid128,service_uuid,16)){service=s;found_service=true;}
        }
        break;
    case GATT_EVENT_CHARACTERISTIC_QUERY_RESULT:
        if(phase==CHARS){
            gatt_client_characteristic_t c;
            gatt_event_characteristic_query_result_get_characteristic(p,&c);
            if(!memcmp(c.uuid128,char_uuid,16) &&
               (c.properties&0x18u)==0x18u){rgb_characteristic=c;found_char=true;}
        }
        break;
    case GATT_EVENT_NOTIFICATION:
        if(phase==ONLINE && gatt_event_notification_get_handle(p)==link &&
           gatt_event_notification_get_value_handle(p)==rgb_characteristic.value_handle)
            (void)receive(gatt_event_notification_get_value(p),gatt_event_notification_get_value_length(p));
        break;
    case GATT_EVENT_QUERY_COMPLETE:{
        if(gatt_event_query_complete_get_handle(p)!=link)return;
        uint8_t rc=gatt_event_query_complete_get_att_status(p);
        if(phase==DISCONNECT || phase==ERROR)return;
        if(rc){close_link("GATT",rc);return;}
        if(phase==SERVICES){
            if(!found_service){close_link("SEM SERVICO RGB",0);return;}
            phase_set(CHARS);
            rc=gatt_client_discover_characteristics_for_service(gatt_event,link,&service);
        }else if(phase==CHARS){
            if(!found_char){close_link("SEM CHAR RGB",0);return;}
            phase_set(SUBSCRIBE);
            gatt_client_listen_for_characteristic_value_updates(&listener,gatt_event,link,&rgb_characteristic);
            listening=true;
            rc=gatt_client_write_client_characteristic_configuration(gatt_event,link,&rgb_characteristic,
                GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION);
        }else if(phase==SUBSCRIBE){online();}
        else if(phase==ONLINE && write_pending){write_pending=false;++view.tx_total;}
        if(rc)close_link("GATT INICIO",rc);
        break;
    }
    default:break;
    }
}
static void connect_ad(const uint8_t *p,uint16_t n){
    if(n<12 || gap_event_advertising_report_get_data_length(p)>n-12u)return;
    if(gap_event_advertising_report_get_advertising_event_type(p)!=0)return; // ADV_IND
    if(!target_ad(gap_event_advertising_report_get_data(p),gap_event_advertising_report_get_data_length(p)))return;
    bd_addr_t addr;gap_event_advertising_report_get_address(p,addr);
    gap_stop_scan();phase_set(CONNECT);
    gap_set_connection_parameters(0x0060,0x0060,0x0018,0x0028,0,0x0190,0,0);
    uint8_t rc=gap_connect(addr,gap_event_advertising_report_get_address_type(p));
    if(rc){printf("[BLE] GAP CONNECT %02X\n",rc);retry();}
}
static void start_role(void){
    phase_set(SCAN);
    gap_set_scan_parameters(0,0x0030,0x0030);
    gap_set_scan_duplicate_filter(false);
    gap_start_scan();
}
#else
static uint16_t att_read(hci_con_handle_t h,uint16_t attr,uint16_t offset,uint8_t *buf,uint16_t size){
    if(h!=link || attr!=CCCD_HANDLE)return 0;
    uint8_t v[2]={notify_on?1:0,0};
    return att_read_callback_handle_blob(v,2,offset,buf,size);
}
static int att_write(hci_con_handle_t h,uint16_t attr,uint16_t mode,uint16_t offset,uint8_t *buf,uint16_t size){
    if(h!=link || link==HCI_CON_HANDLE_INVALID)return ATT_ERROR_WRITE_NOT_PERMITTED;
    if(mode!=ATT_TRANSACTION_MODE_NONE || offset)return ATT_ERROR_REQUEST_NOT_SUPPORTED;
    if(attr==CCCD_HANDLE && (phase==SUBSCRIBE || phase==ONLINE)){
        if(size!=2 || buf[1]!=0 || buf[0]>1)return 0x80; /* Erro de aplicacao GATT: comando invalido. */
        notify_on=buf[0]==1;
        if(notify_on){if(phase!=ONLINE)online();}
        else {view.rx.valid=false;phase_set(SUBSCRIBE);}
        return 0;
    }
    if(attr==VALUE_HANDLE && phase==ONLINE && notify_on){
        if(size!=RGB_FRAME_SIZE)return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
        if(!receive(buf,size))return 0x80; /* Erro de aplicacao GATT: comando invalido. */
        return 0;
    }
    return ATT_ERROR_WRITE_NOT_PERMITTED;
}
static void att_event(uint8_t type,uint16_t channel,uint8_t *p,uint16_t n){
    (void)channel;(void)n;
    if(type!=HCI_EVENT_PACKET || hci_event_packet_get_type(p)!=ATT_EVENT_CAN_SEND_NOW)return;
    notify_pending=false;
    if(phase!=ONLINE || !notify_on || link==HCI_CON_HANDLE_INVALID)return;
    rgb_encode(tx_data,RGB_ROLE,RGB_PAIR_ID,++sequence,&command);
    uint8_t rc=att_server_notify(link,VALUE_HANDLE,tx_data,RGB_FRAME_SIZE);
    if(!rc)++view.tx_total;
    else printf("[BLE] NOTIFY status=%02X\n",rc);
}
static void start_role(void){
    bd_addr_t direct={0};
    adv[0]=2;adv[1]=1;adv[2]=6;
    adv[3]=21;adv[4]=0x21;
    for(unsigned i=0;i<16;i++)adv[5+i]=service_uuid[15-i];
    for(unsigned i=0;i<4;i++)adv[21+i]=(uint8_t)(RGB_PAIR_ID>>(8*i));
    adv[25]=5;adv[26]=9;memcpy(adv+27,"BDL2",4);
    phase_set(ADV);
    gap_advertisements_set_params(0x0030,0x0060,0,0,direct,7,0);
    gap_advertisements_set_data(sizeof adv,adv);
    gap_advertisements_enable(1);
}
#endif
static void hci_event(uint8_t type,uint16_t channel,uint8_t *p,uint16_t n){
    (void)channel;
    if(type!=HCI_EVENT_PACKET)return;
    switch(hci_event_packet_get_type(p)){
    case BTSTACK_EVENT_STATE:
        if(phase==INIT && btstack_event_state_get_state(p)==HCI_STATE_WORKING){
            puts("[BLE] HCI OK");retry();
        }
        break;
#if RGB_ROLE == 1
    case GAP_EVENT_ADVERTISING_REPORT:if(phase==SCAN)connect_ad(p,n);break;
#endif
    case HCI_EVENT_META_GAP:
        if(hci_event_gap_meta_get_subevent_code(p)!=GAP_SUBEVENT_LE_CONNECTION_COMPLETE)break;
        if(gap_subevent_le_connection_complete_get_status(p)){retry();break;}
        link=gap_subevent_le_connection_complete_get_connection_handle(p);
#if RGB_ROLE == 1
        if(phase!=CONNECT){close_link("LINK INESPERADO",0);break;}
        phase_set(SERVICES);
        {uint8_t rc=gatt_client_discover_primary_services(gatt_event,link);
         if(rc)close_link("DISCOVERY",rc);}
#else
        if(phase!=ADV){close_link("LINK INESPERADO",0);break;}
        gap_advertisements_enable(0);
        phase_set(SUBSCRIBE); // espera CCCD
#endif
        break;
    case HCI_EVENT_DISCONNECTION_COMPLETE:
        if(hci_event_disconnection_complete_get_connection_handle(p)==link){
            printf("[HCI] DESC reason=%02X\n",hci_event_disconnection_complete_get_reason(p));retry();
        }
        break;
    default:break;
    }
    (void)n;
}
void radio_init(void){
    phase_set(INIT);
    int rc=cyw43_arch_init();
    if(rc){phase_set(ERROR);return;}
    initialized=true;l2cap_init();sm_init();
#if RGB_ROLE == 1
    att_server_init(NULL,NULL,NULL);gatt_client_init();
#else
    att_server_init(profile_data,att_read,att_write);
    att_server_register_packet_handler(att_event);
#endif
    hci_cb.callback=hci_event;hci_add_event_handler(&hci_cb);
    if(hci_power_control(HCI_POWER_ON))phase_set(ERROR);
}
void radio_tick(const controle_rgb_t *local){
    command=*local;
    if(initialized)cyw43_arch_poll();
    uint32_t t=now();
    if(phase==RETRY && t-phase_start>=500u)start_role();
    if((phase==CONNECT || phase==SERVICES || phase==CHARS || phase==SUBSCRIBE)
        && t-phase_start>=8000u)close_link("TIMEOUT",0);
    if((phase==CANCEL || phase==DISCONNECT || phase==INIT) && t-phase_start>=12000u)phase_set(ERROR);
    if(phase==ONLINE){
        /* Failsafe executado tambem pela tarefa PWM, mesmo se radio parar. */
        if((view.rx.valid && t-view.rx.stamp>=3000u) || (!view.rx.valid && t-phase_start>=3000u))
            close_link("SEM HEARTBEAT",0);
    }
    if(phase==ONLINE && t-last_tx>=RGB_TX_MS){
        last_tx=t;
#if RGB_ROLE == 1
        if(!write_pending){
            rgb_encode(tx_data,RGB_ROLE,RGB_PAIR_ID,++sequence,&command);
            write_pending=true;write_started=t;
            uint8_t rc=gatt_client_write_value_of_characteristic(gatt_event,link,
                rgb_characteristic.value_handle,RGB_FRAME_SIZE,tx_data);
            if(rc){write_pending=false;close_link("WRITE INICIO",rc);}
        }else if(t-write_started>=1500u)close_link("WRITE TIMEOUT",0);
#else
        if(notify_on && !notify_pending){
            notify_pending=true;att_server_request_can_send_now_event(link);
        }
#endif
    }
    if(t-last_log>=2000u){
        last_log=t;
        printf("[P%d] %s TX=%lu RX=%lu REJ=%lu FRESH=%u\n",RGB_ROLE,view.status,
          (unsigned long)view.tx_total,(unsigned long)view.rx_total,
          (unsigned long)view.rejected,(unsigned)(view.online&&rgb_fresh(&view.rx,t)));
    }
}
radio_view_t radio_view(void){return view;}
