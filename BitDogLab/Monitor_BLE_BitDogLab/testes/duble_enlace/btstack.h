#pragma once
/* Dublê C local para exercitar a máquina de estados de central.c, sem SDK.
   Eventos sintéticos e temporização controlada. Nunca incluir no firmware. */
#include "../duble_xiaomi/btstack.h"
#include <stddef.h>
#include <stdlib.h>
typedef uint8_t bd_addr_t[6];
typedef uint8_t bd_addr_type_t;
typedef struct { btstack_packet_handler_t callback; } btstack_packet_callback_registration_t;
enum {
    BTSTACK_EVENT_STATE=0x60, GAP_EVENT_ADVERTISING_REPORT=0xda,
    HCI_EVENT_META_GAP=0xf0, GAP_SUBEVENT_LE_CONNECTION_COMPLETE=1,
    HCI_EVENT_ENCRYPTION_CHANGE=8, HCI_EVENT_ENCRYPTION_CHANGE_V2=0x59,
    HCI_EVENT_DISCONNECTION_COMPLETE=5, HCI_STATE_WORKING=2, HCI_POWER_ON=1,
    GATT_EVENT_SERVICE_QUERY_RESULT=0xa1, GATT_EVENT_CHARACTERISTIC_QUERY_RESULT=0xa2,
    GATT_EVENT_CHARACTERISTIC_VALUE_QUERY_RESULT=0xa5,
    ATT_ERROR_HCI_DISCONNECT_RECEIVED=0x1f, ATT_PROPERTY_READ=2,
    ATT_PROPERTY_WRITE=8, ATT_PROPERTY_INDICATE=32
};
static inline void l2cap_init(void) {}
static inline void sm_init(void) {}
#if BLE_BOND_TEST
enum {
    SM_EVENT_PAIRING_STARTED=0xc0, SM_EVENT_PAIRING_COMPLETE=0xc1,
    SM_EVENT_JUST_WORKS_REQUEST=0xc2, SM_EVENT_PASSKEY_INPUT_NUMBER=0xc3,
    SM_EVENT_PASSKEY_DISPLAY_NUMBER=0xc4, SM_EVENT_NUMERIC_COMPARISON_REQUEST=0xc5,
    SM_EVENT_REENCRYPTION_STARTED=0xc6, SM_EVENT_REENCRYPTION_COMPLETE=0xc7,
    ERROR_CODE_AUTHENTICATION_FAILURE=5, SM_AUTHREQ_NO_BONDING=0, SM_AUTHREQ_BONDING=1,
    SM_AUTHREQ_SECURE_CONNECTION=8, IO_CAPABILITY_NO_INPUT_NO_OUTPUT=3
};
void sm_add_event_handler(btstack_packet_callback_registration_t *e);
void sm_set_io_capabilities(uint8_t);
void sm_set_authentication_requirements(uint8_t);
void sm_set_secure_connections_only_mode(bool);
void sm_set_encryption_key_size_range(uint8_t,uint8_t);
void sm_request_pairing(hci_con_handle_t);
void sm_just_works_confirm(hci_con_handle_t);
void sm_bonding_decline(hci_con_handle_t);
uint8_t gap_encryption_key_size(hci_con_handle_t);
bool gap_secure_connection(hci_con_handle_t);
bool gap_authenticated(hci_con_handle_t);
static inline uint16_t little_endian_read_16(const uint8_t *p, unsigned off){return test_u16(p+off);}
static inline uint8_t sm_event_just_works_request_get_secure_connection(const uint8_t *p){return p[11];}
static inline uint8_t sm_event_pairing_complete_get_status(const uint8_t *p){return p[11];}
static inline uint8_t sm_event_pairing_complete_get_reason(const uint8_t *p){return p[12];}
static inline uint8_t sm_event_reencryption_complete_get_status(const uint8_t *p){return p[11];}
#else
static inline void sm_add_event_handler(btstack_packet_callback_registration_t *e) {(void)e;}
#endif
static inline void att_server_init(void *a, void *b, void *c) {(void)a;(void)b;(void)c;}
static inline void gatt_client_init(void) {}
static inline int hci_power_control(int modo) {return modo == HCI_POWER_ON ? 0 : 1;}
void hci_add_event_handler(btstack_packet_callback_registration_t *e);
static inline void gap_set_scan_parameters(uint8_t a,uint16_t i,uint16_t w) {(void)a;(void)i;(void)w;}
static inline void gap_set_scan_duplicate_filter(bool x) {(void)x;}
void gap_start_scan(void);
void gap_stop_scan(void);
void gap_set_connection_parameters(uint16_t,uint16_t,uint16_t,uint16_t,uint16_t,uint16_t,uint16_t,uint16_t);
uint8_t gap_connect(const bd_addr_t,bd_addr_type_t);
uint8_t gap_disconnect(hci_con_handle_t);
uint8_t gap_connect_cancel(void);

#define GET8(name,off) static inline uint8_t name(const uint8_t *p) {return p[off];}
#define GET16(name,off) static inline uint16_t name(const uint8_t *p) {return test_u16(p+off);}
GET8(btstack_event_state_get_state,2)
GET8(gap_event_advertising_report_get_advertising_event_type,2)
GET8(gap_event_advertising_report_get_address_type,3)
GET8(gap_event_advertising_report_get_rssi,10)
GET8(gap_event_advertising_report_get_data_length,11)
static inline void gap_event_advertising_report_get_address(const uint8_t *p,bd_addr_t a) {
    for (unsigned i=0;i<6;i++) a[i]=p[9-i];
}
static inline const uint8_t *gap_event_advertising_report_get_data(const uint8_t *p) {return p+12;}
GET8(hci_event_gap_meta_get_subevent_code,2)
GET8(gap_subevent_le_connection_complete_get_status,3)
GET16(gap_subevent_le_connection_complete_get_connection_handle,4)
#if BLE_AUTONOMO
GET8(gap_subevent_le_connection_complete_get_peer_address_type,7)
static inline void gap_subevent_le_connection_complete_get_peer_address(const uint8_t *p,bd_addr_t a) {
    for (unsigned i=0;i<6;i++) a[i]=p[13-i];
}
#endif
GET8(hci_event_disconnection_complete_get_status,2)
GET16(hci_event_disconnection_complete_get_connection_handle,3)
GET8(hci_event_disconnection_complete_get_reason,5)
GET8(hci_event_encryption_change_get_status,2)
GET16(hci_event_encryption_change_get_connection_handle,3)
GET8(hci_event_encryption_change_get_encryption_enabled,5)
GET16(gatt_event_service_query_result_get_handle,2)
GET16(gatt_event_characteristic_query_result_get_handle,2)
GET16(gatt_event_characteristic_value_query_result_get_handle,2)
GET16(gatt_event_characteristic_value_query_result_get_value_handle,8)
GET16(gatt_event_characteristic_value_query_result_get_value_length,10)
#undef GET8
#undef GET16
/* Apenas o teste de vínculo pode alcançar a descoberta, após confirmação. */
#if BLE_BOND_TEST
uint8_t gatt_client_discover_primary_services(btstack_packet_handler_t,hci_con_handle_t);
#else
static inline uint8_t gatt_client_discover_primary_services(btstack_packet_handler_t cb,hci_con_handle_t h){
    (void)cb;(void)h;abort();
}
#endif
#ifdef TESTE_V17
uint8_t gatt_client_discover_characteristics_for_service(btstack_packet_handler_t,hci_con_handle_t,gatt_client_service_t*);
uint8_t gatt_client_read_value_of_characteristic(btstack_packet_handler_t,hci_con_handle_t,gatt_client_characteristic_t*);
void gatt_event_service_query_result_get_service(const uint8_t *,gatt_client_service_t*);
void gatt_event_characteristic_query_result_get_characteristic(const uint8_t *,gatt_client_characteristic_t*);
static inline const uint8_t *gatt_event_characteristic_value_query_result_get_value(const uint8_t *p){return p+12;}
static inline const char *uuid128_to_str(const uint8_t *p){(void)p;return "sintetico";}
#else
static inline uint8_t gatt_client_discover_characteristics_for_service(btstack_packet_handler_t cb,hci_con_handle_t h,gatt_client_service_t *s){
    (void)cb;(void)h;(void)s;abort();
}
static inline uint8_t gatt_client_read_value_of_characteristic(btstack_packet_handler_t cb,hci_con_handle_t h,gatt_client_characteristic_t *c){
    (void)cb;(void)h;(void)c;abort();
}
static inline void gatt_event_service_query_result_get_service(const uint8_t *p,gatt_client_service_t *s){
    (void)p;(void)s;abort();
}
static inline void gatt_event_characteristic_query_result_get_characteristic(const uint8_t *p,gatt_client_characteristic_t *c){
    (void)p;(void)c;abort();
}
static inline const uint8_t *gatt_event_characteristic_value_query_result_get_value(const uint8_t *p){
    (void)p;abort();
}
static inline const char *uuid128_to_str(const uint8_t *p){(void)p;abort();}

#endif
