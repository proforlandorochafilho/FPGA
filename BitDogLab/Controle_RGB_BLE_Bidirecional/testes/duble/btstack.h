#pragma once
// Interfaces simuladas para teste de fluxo; nao substituem o SDK real.
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
typedef uint16_t hci_con_handle_t;
typedef uint8_t bd_addr_t[6];
typedef void (*btstack_packet_handler_t)(uint8_t,uint16_t,uint8_t*,uint16_t);
typedef struct {btstack_packet_handler_t callback;} btstack_packet_callback_registration_t;
typedef struct {uint16_t start_group_handle,end_group_handle,uuid16;uint8_t uuid128[16];} gatt_client_service_t;
typedef struct {uint16_t start_handle,value_handle,end_handle,properties,uuid16;uint8_t uuid128[16];} gatt_client_characteristic_t;
typedef struct {int unused;} gatt_client_notification_t;
typedef uint16_t (*att_read_callback_t)(hci_con_handle_t,uint16_t,uint16_t,uint8_t*,uint16_t);
typedef int (*att_write_callback_t)(hci_con_handle_t,uint16_t,uint16_t,uint16_t,uint8_t*,uint16_t);
enum {HCI_EVENT_PACKET=4,HCI_CON_HANDLE_INVALID=0xffff,HCI_STATE_WORKING=2,HCI_POWER_ON=1,
    BTSTACK_EVENT_STATE=0x60,GAP_EVENT_ADVERTISING_REPORT=0x62,HCI_EVENT_META_GAP=0x63,
    GAP_SUBEVENT_LE_CONNECTION_COMPLETE=1,HCI_EVENT_DISCONNECTION_COMPLETE=5,
    GATT_EVENT_SERVICE_QUERY_RESULT=0xa1,GATT_EVENT_CHARACTERISTIC_QUERY_RESULT=0xa2,
    GATT_EVENT_NOTIFICATION=0xa7,GATT_EVENT_QUERY_COMPLETE=0xa0,ATT_EVENT_CAN_SEND_NOW=0xb7,
    GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION=1,ATT_TRANSACTION_MODE_NONE=0,
    ATT_ERROR_WRITE_NOT_PERMITTED=3,ATT_ERROR_REQUEST_NOT_SUPPORTED=6,
    ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH=13,ATT_ERROR_VALUE_NOT_ALLOWED=19};
extern btstack_packet_handler_t mock_hci,mock_gatt,mock_att,mock_listener;
extern att_write_callback_t mock_write;
extern att_read_callback_t mock_read;
extern unsigned mock_scan,mock_connect,mock_disconnect,mock_adv,mock_write_count,mock_notify_count;
extern uint8_t mock_payload[12],mock_adv_data[31];
static inline uint16_t get16(const uint8_t *p){return p[0]|(uint16_t)p[1]<<8;}
static inline uint8_t hci_event_packet_get_type(const uint8_t *p){return p[0];}
static inline uint8_t btstack_event_state_get_state(const uint8_t *p){return p[2];}
static inline uint8_t hci_event_gap_meta_get_subevent_code(const uint8_t *p){return p[2];}
static inline uint8_t gap_subevent_le_connection_complete_get_status(const uint8_t *p){return p[3];}
static inline uint16_t gap_subevent_le_connection_complete_get_connection_handle(const uint8_t *p){return get16(p+4);}
static inline uint16_t hci_event_disconnection_complete_get_connection_handle(const uint8_t *p){return get16(p+3);}
static inline uint8_t hci_event_disconnection_complete_get_reason(const uint8_t *p){return p[5];}
static inline uint8_t gap_event_advertising_report_get_data_length(const uint8_t *p){return p[11];}
static inline const uint8_t *gap_event_advertising_report_get_data(const uint8_t*p){return p+12;}
static inline uint8_t gap_event_advertising_report_get_advertising_event_type(const uint8_t*p){return p[2];}
static inline uint8_t gap_event_advertising_report_get_address_type(const uint8_t*p){return p[3];}
static inline void gap_event_advertising_report_get_address(const uint8_t*p,bd_addr_t a){memcpy(a,p+4,6);}
static inline void gatt_event_service_query_result_get_service(const uint8_t *p,gatt_client_service_t*s){memcpy(s,p+2,sizeof *s);}
static inline void gatt_event_characteristic_query_result_get_characteristic(const uint8_t*p,gatt_client_characteristic_t*c){memcpy(c,p+2,sizeof *c);}
static inline uint16_t gatt_event_query_complete_get_handle(const uint8_t *p){return get16(p+2);}
static inline uint8_t gatt_event_query_complete_get_att_status(const uint8_t*p){return p[4];}
static inline uint16_t gatt_event_notification_get_handle(const uint8_t*p){return get16(p+2);}
static inline uint16_t gatt_event_notification_get_value_handle(const uint8_t*p){return get16(p+4);}
static inline uint16_t gatt_event_notification_get_value_length(const uint8_t*p){return get16(p+6);}
static inline const uint8_t *gatt_event_notification_get_value(const uint8_t*p){return p+8;}
static inline void l2cap_init(void){}
static inline void sm_init(void){}
static inline void att_server_init(const uint8_t*d,att_read_callback_t r,att_write_callback_t w){(void)d;mock_read=r;mock_write=w;}
static inline void att_server_register_packet_handler(btstack_packet_handler_t f){mock_att=f;}
static inline void gatt_client_init(void){}
static inline void hci_add_event_handler(btstack_packet_callback_registration_t *r){mock_hci=r->callback;}
static inline uint8_t hci_power_control(int p){(void)p;return 0;}
static inline uint8_t gap_disconnect(hci_con_handle_t h){(void)h;mock_disconnect++;return 0;}
static inline uint8_t gap_connect_cancel(void){return 0;}
static inline void gap_set_scan_parameters(int a,int b,int c){(void)a;(void)b;(void)c;}
static inline void gap_set_scan_duplicate_filter(bool x){(void)x;}
static inline void gap_start_scan(void){mock_scan++;}
static inline void gap_stop_scan(void){}
static inline void gap_set_connection_parameters(int a,int b,int c,int d,int e,int f,int g,int h){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h;}
static inline uint8_t gap_connect(bd_addr_t a,int t){(void)a;(void)t;mock_connect++;return 0;}
static inline uint8_t gatt_client_discover_primary_services(btstack_packet_handler_t f,hci_con_handle_t h){mock_gatt=f;(void)h;return 0;}
static inline uint8_t gatt_client_discover_characteristics_for_service(btstack_packet_handler_t f,hci_con_handle_t h,gatt_client_service_t*s){mock_gatt=f;(void)h;(void)s;return 0;}
static inline void gatt_client_listen_for_characteristic_value_updates(gatt_client_notification_t*l,btstack_packet_handler_t f,hci_con_handle_t h,gatt_client_characteristic_t*c){(void)l;(void)h;(void)c;mock_listener=f;}
static inline void gatt_client_stop_listening_for_characteristic_value_updates(gatt_client_notification_t*l){(void)l;mock_listener=0;}
static inline uint8_t gatt_client_write_client_characteristic_configuration(btstack_packet_handler_t f,hci_con_handle_t h,gatt_client_characteristic_t*c,uint16_t v){(void)h;(void)c;(void)v;mock_gatt=f;return 0;}
static inline uint8_t gatt_client_write_value_of_characteristic(btstack_packet_handler_t f,hci_con_handle_t h,uint16_t v,uint16_t len,uint8_t*d){(void)h;(void)v;mock_gatt=f;mock_write_count++;if(len==12)memcpy(mock_payload,d,12);return 0;}
static inline uint16_t att_read_callback_handle_blob(const uint8_t*d,uint16_t len,uint16_t offset,uint8_t*b,uint16_t size){if(!b)return len;if(offset>=len)return 0;uint16_t n=len-offset;if(size<n)n=size;memcpy(b,d+offset,n);return n;}
static inline uint8_t att_server_notify(hci_con_handle_t h,uint16_t v,const uint8_t*d,uint16_t len){(void)h;(void)v;mock_notify_count++;if(len==12)memcpy(mock_payload,d,12);return 0;}
static inline void att_server_request_can_send_now_event(hci_con_handle_t h){(void)h;uint8_t p[2]={ATT_EVENT_CAN_SEND_NOW,0};mock_att(HCI_EVENT_PACKET,0,p,2);}
static inline void gap_advertisements_set_params(int a,int b,int c,int d,bd_addr_t x,int e,int f){(void)a;(void)b;(void)c;(void)d;(void)x;(void)e;(void)f;}
static inline void gap_advertisements_set_data(uint8_t n,uint8_t*d){if(n==31)memcpy(mock_adv_data,d,31);}
static inline void gap_advertisements_enable(int e){if(e)mock_adv++;}
