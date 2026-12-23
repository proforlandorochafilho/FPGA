#pragma once
/* Interface simulada somente para os testes host. Nao compilada no firmware. */
#include <stdint.h>
#include <stdbool.h>
typedef uint16_t hci_con_handle_t;
typedef void (*btstack_packet_handler_t)(uint8_t,uint16_t,uint8_t *,uint16_t);
typedef struct { uint16_t uuid16,start_group_handle,end_group_handle; uint8_t uuid128[16]; } gatt_client_service_t;
typedef struct { uint16_t uuid16,start_handle,value_handle,end_handle,properties;uint8_t uuid128[16]; } gatt_client_characteristic_t;
typedef struct { unsigned unused; } gatt_client_notification_t;
enum { HCI_CON_HANDLE_INVALID=0xffff,HCI_EVENT_PACKET=4,GATT_EVENT_QUERY_COMPLETE=0xa0,
    GATT_EVENT_CAN_WRITE_WITHOUT_RESPONSE=0xb8,GATT_EVENT_NOTIFICATION=0xa7,
    ATT_PROPERTY_NOTIFY=0x10,ATT_PROPERTY_WRITE_WITHOUT_RESPONSE=4,
    GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION=1 };
static inline uint16_t test_u16(const uint8_t*p) { return (uint16_t)(p[0]|((uint16_t)p[1]<<8)); }
static inline uint8_t hci_event_packet_get_type(const uint8_t*p) {return p[0];}
static inline uint16_t gatt_event_query_complete_get_handle(const uint8_t*p) {return test_u16(p+2);}
static inline uint8_t gatt_event_query_complete_get_att_status(const uint8_t*p) {return p[8];}
static inline uint16_t gatt_event_notification_get_handle(const uint8_t*p) {return test_u16(p+2);}
static inline uint16_t gatt_event_notification_get_value_handle(const uint8_t*p) {return test_u16(p+8);}
static inline uint16_t gatt_event_notification_get_value_length(const uint8_t*p) {return test_u16(p+10);}
static inline const uint8_t *gatt_event_notification_get_value(const uint8_t*p) {return p+12;}
uint8_t gatt_client_get_mtu(hci_con_handle_t,uint16_t *);
void gatt_client_listen_for_characteristic_value_updates(gatt_client_notification_t*,btstack_packet_handler_t,hci_con_handle_t,gatt_client_characteristic_t*);
void gatt_client_stop_listening_for_characteristic_value_updates(gatt_client_notification_t*);
uint8_t gatt_client_write_client_characteristic_configuration(btstack_packet_handler_t,hci_con_handle_t,gatt_client_characteristic_t*,uint16_t);
uint8_t gatt_client_request_can_write_without_response_event(btstack_packet_handler_t,hci_con_handle_t);
uint8_t gatt_client_write_value_of_characteristic_without_response(hci_con_handle_t,uint16_t,uint16_t,uint8_t*);
