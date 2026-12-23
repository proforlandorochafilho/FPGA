#include "seguranca_ble.h"
#include <stdio.h>
#include <string.h>

#ifndef BLE_BOND_TEST
#define BLE_BOND_TEST 0
#endif

void seg_init(seg_t *s) {
    memset(s,0,sizeof *s);
    s->handle=HCI_CON_HANDLE_INVALID;
    sm_set_io_capabilities(IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
    // A opcao de vinculo pede persistencia ao BTstack. Nunca trocar para Legacy.
#if BLE_BOND_TEST
    sm_set_authentication_requirements(SM_AUTHREQ_BONDING | SM_AUTHREQ_SECURE_CONNECTION);
#else
    sm_set_authentication_requirements(SM_AUTHREQ_NO_BONDING | SM_AUTHREQ_SECURE_CONNECTION);
#endif
    sm_set_secure_connections_only_mode(true);
    sm_set_encryption_key_size_range(16,16);
}
void seg_iniciar(seg_t *s, hci_con_handle_t h, bool permitido) {
    memset(s,0,sizeof *s);
    s->handle=h;
    s->permitido=permitido;
    if (permitido) {
        s->estado=SEG_ESPERA;
        puts(BLE_BOND_TEST ? "[SM] SOLICITANDO SC COM BONDING. CONFIRA A PULSEIRA" :
                             "[SM] SOLICITANDO SC SEM BONDING");
        sm_request_pairing(h);
    }
}
void seg_confirmar(seg_t *s) {
    if (s->estado!=SEG_CONFIRME || !s->permitido) return;
    s->estado=SEG_CONFIRMADO;
    puts("[SM] JUST WORKS CONFIRMADO PELO BOTAO B");
    sm_just_works_confirm(s->handle);
}
void seg_cancelar(seg_t *s) {
    if (s->estado==SEG_CONFIRME) sm_bonding_decline(s->handle);
    s->estado=SEG_IDLE;
    s->handle=HCI_CON_HANDLE_INVALID;
    s->permitido=false;
}
const char *seg_rotulo(seg_estado_t e) {
    switch(e) {
    case SEG_ESPERA: return "AGUARDE SM";
    case SEG_CONFIRME: return "B CONFIRMA";
    case SEG_CONFIRMADO: return "NEGOCIANDO SC";
    case SEG_OK: return "CRIPTOGRAFADO";
    case SEG_FALHA: return "FALHA SM";
    default: return "SEM SM";
    }
}
void seg_evento(seg_t *s, uint8_t tipo, const uint8_t *p, uint16_t n) {
    if (tipo!=HCI_EVENT_PACKET || n<2 || s->handle==HCI_CON_HANDLE_INVALID) return;
    unsigned e=hci_event_packet_get_type(p);
    // Todos os eventos SM usados aqui trazem handle nos bytes 2 e 3.
    if (e!=SM_EVENT_PAIRING_STARTED && e!=SM_EVENT_PAIRING_COMPLETE &&
        e!=SM_EVENT_JUST_WORKS_REQUEST && e!=SM_EVENT_PASSKEY_INPUT_NUMBER &&
        e!=SM_EVENT_PASSKEY_DISPLAY_NUMBER && e!=SM_EVENT_NUMERIC_COMPARISON_REQUEST &&
        e!=SM_EVENT_REENCRYPTION_STARTED && e!=SM_EVENT_REENCRYPTION_COMPLETE) return;
    if (n<4 || little_endian_read_16(p,2)!=s->handle) return;
    switch(e) {
    case SM_EVENT_PAIRING_STARTED:
        puts("[SM] PAIRING STARTED");
        break;
    case SM_EVENT_JUST_WORKS_REQUEST:
        if (n<12) return;
        if (s->permitido && s->estado==SEG_ESPERA &&
            sm_event_just_works_request_get_secure_connection(p)) {
            puts("[SM] JUST WORKS SC: PRESSIONE B");
            s->estado=SEG_CONFIRME;
        } else {
            puts("[SM] JUST WORKS RECUSADO");
            if (s->permitido) {
                s->estado=SEG_FALHA;
                s->status=ERROR_CODE_AUTHENTICATION_FAILURE;
            }
            sm_bonding_decline(s->handle);
        }
        break;
    case SM_EVENT_PASSKEY_DISPLAY_NUMBER:
    case SM_EVENT_PASSKEY_INPUT_NUMBER:
    case SM_EVENT_NUMERIC_COMPARISON_REQUEST:
        puts("[SM] METODO NAO SUPORTADO NESTE TESTE");
        s->estado=SEG_FALHA;
        s->status=ERROR_CODE_AUTHENTICATION_FAILURE;
        sm_bonding_decline(s->handle);
        break;
    case SM_EVENT_PAIRING_COMPLETE:
        if (n<13) return;
        s->status=sm_event_pairing_complete_get_status(p);
        s->motivo=sm_event_pairing_complete_get_reason(p);
        s->chave=gap_encryption_key_size(s->handle);
        s->sc=gap_secure_connection(s->handle);
        s->enc=s->chave>0;
        printf("[SM] PAIRING COMPLETE status=%02X motivo=%02X SC=%u KEYLEN=%u MITM=%u\n",
               (unsigned)s->status,(unsigned)s->motivo,(unsigned)s->sc,
               (unsigned)s->chave,(unsigned)gap_authenticated(s->handle));
        if (s->permitido) {
            bool aceito=!BLE_BOND_TEST || s->estado==SEG_CONFIRMADO;
            s->estado=aceito && !s->status && s->sc && s->chave==16 ? SEG_OK : SEG_FALHA;
            if(!aceito) puts("[SM] SEM CONFIRMACAO LOCAL. GATT BLOQUEADO");
        }
        break;
    case SM_EVENT_REENCRYPTION_STARTED:
        puts("[SM] REENCRYPTION STARTED");
        break;
    case SM_EVENT_REENCRYPTION_COMPLETE:
        if (n<12) return;
        s->status=sm_event_reencryption_complete_get_status(p);
        s->chave=gap_encryption_key_size(s->handle);
        s->sc=gap_secure_connection(s->handle);
        s->enc=s->chave>0;
        printf("[SM] REENCRYPTION COMPLETE status=%02X SC=%u KEYLEN=%u\n",
               (unsigned)s->status,(unsigned)s->sc,(unsigned)s->chave);
        if (s->permitido && s->estado==SEG_ESPERA)
            s->estado=!s->status && s->sc && s->chave==16 ? SEG_OK : SEG_FALHA;
        break;
    default: break;
    }
}
