#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Prova mutua e sonda de leitura criptografada. */
#ifndef XAUTH_REQUEST_FIELD
#define XAUTH_REQUEST_FIELD 30u
#endif
#ifndef XAUTH_RESPONSE_FIELD
#define XAUTH_RESPONSE_FIELD 31u
#endif
void xauth_zero(void *p,size_t n);
void xauth_sha256(const uint8_t *p,size_t n,uint8_t out[32]);
void xauth_hmac(const uint8_t *key,size_t kn,const uint8_t *p,size_t n,uint8_t out[32]);
size_t xauth_request(uint8_t *out,size_t cap,const uint8_t nonce[16]);
typedef enum { XAUTH_IGNORE, XAUTH_FORMAT, XAUTH_BAD_PROOF, XAUTH_VALID } xauth_result_t;
xauth_result_t xauth_verify(const uint8_t *p,size_t n,const uint8_t key[16],const uint8_t phone[16]);
#ifndef XAUTH_CONFIRM_FIELD
#define XAUTH_CONFIRM_FIELD 32u
#endif
#ifndef XAUTH_CONFIRM_RESPONSE_FIELD
#define XAUTH_CONFIRM_RESPONSE_FIELD 33u
#endif
typedef struct {
    uint8_t rx_key[16],tx_key[16],rx_nonce[4],tx_nonce[4],phone_proof[32];
    bool valid;
} xauth_session_t;
xauth_result_t xauth_verify_session(const uint8_t*p,size_t n,const uint8_t key[16],const uint8_t phone[16],xauth_session_t *session);
size_t xauth_confirm(uint8_t*out,size_t cap,const xauth_session_t *s);
typedef struct {
    bool has_status,has_field1,has_capability,has_capability2,known_step4;
    bool has_auth,has_account_status,has_unknown3;
    uint32_t status,field1,capability,capability2,account_status,unknown3;
} xauth_confirm_t;
typedef enum { XMSG_OTHER, XMSG_FORMAT, XMSG_OK, XMSG_REJECTED, XMSG_UNCONFIRMED } xmsg_result_t;
/* Diagnostico somente de metadados: sem imprimir payload, nonce, HMAC ou chave. */
void xauth_confirm_diagnostic(const uint8_t*p,size_t n);
xmsg_result_t xauth_confirm_response(const uint8_t*p,size_t n,xauth_confirm_t *r);
size_t xauth_battery_command(uint8_t *out,size_t cap,const xauth_session_t*s);
xmsg_result_t xauth_battery_response(const uint8_t*p,size_t n,const xauth_session_t*s,uint8_t *percent);

/* RealTimeStats, conforme wear_fitness.proto. Ausente != zero. */
enum { XSTAT_STEPS=1u, XSTAT_CALORIES=2u, XSTAT_HEART=4u, XSTAT_STANDING=8u };
typedef struct { uint32_t present,steps,calories,heart_rate,standing_hours; } xstats_t;
typedef struct { uint32_t subtype,status;bool has_status; xstats_t stats; } xhealth_msg_t;
/* 45 inicia, 46 encerra. 47 e recebido, nunca enviado. */
size_t xauth_health_command(uint8_t*out,size_t cap,const xauth_session_t*s,bool enable);
xmsg_result_t xauth_health_response(const uint8_t*p,size_t n,const xauth_session_t*s,xhealth_msg_t*r);

/* Diagnostico de envelope sem imprimir plaintext, ciphertext ou segredos. */
typedef struct {
    uint32_t type,subtype,status;
    bool has_status;
} xl2_info_t;
bool xauth_l2_diagnostic(const uint8_t*p,size_t n,const xauth_session_t*s,uint8_t seq,xl2_info_t*info);
/* Consulta somente leitura 2/78. Valores brutos de BasicDeviceState(48). */
size_t xauth_device_state_command(uint8_t*out,size_t cap,const xauth_session_t*s);
typedef struct { uint32_t present,field[4],status;bool has_status; } xdevice_state_t;
xmsg_result_t xauth_device_state_response(const uint8_t*p,size_t n,const xauth_session_t*s,xdevice_state_t*r);
