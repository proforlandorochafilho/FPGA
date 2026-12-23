#include "xiaomi_ble.h"
#include "xiaomi_frame.h"
#include "xiaomi_auth.h"
#include "pico/stdlib.h"
#include <stdio.h>
#include <string.h>
#ifndef BLE_STATE_PROBE
#define BLE_STATE_PROBE 1
#endif
#ifndef XAUTH_DATA_SEQ
#define XAUTH_DATA_SEQ 0u
#endif

static xble_state_t state;
static hci_con_handle_t conn=HCI_CON_HANDLE_INVALID;
static gatt_client_characteristic_t rx_ch,tx_ch;
static gatt_client_notification_t listener;
static bool listening, requested;
static uint8_t frame[192],confirm_payload[128];
static size_t confirm_len;
enum { HEALTH_MS=30000, HEALTH_STOP_MS=5000 };
static uint32_t probe_since;
static unsigned l2_events;
/* Controle V17: compara duas leituras de bateria antes de consultar estado.
   Cada pedido tem sequencia TX propria. SEQ da resposta DATA e independente. */
enum { PROBE_PAUSE_MS=3000, PROBE_WAIT_MS=8000 };
typedef enum { REPEAT_BATTERY, READ_STATE, N_PROBES } query_t;
typedef struct {
    bool sent,ack,timeout,malformed;
    uint8_t tx_seq;
    xmsg_result_t result;
    uint32_t start;
} query_status_t;
static query_status_t probes[N_PROBES];
static query_t current;
static uint8_t first_battery_seq,second_battery;
static const char *query_name(query_t k) { return k==REPEAT_BATTERY?"2/1":"2/78"; }
static const char *query_result(query_t k) {
    const query_status_t *q=&probes[k];
    if(!q->sent)return "NAO_ENVIADO";
    if(q->result==XMSG_OK)return "OK";
    if(q->result==XMSG_REJECTED)return "REJEITADO";
    if(q->timeout)return q->malformed?"FORMATO":"TIMEOUT";
    return "PENDENTE";
}
static bool health_started, health_stop_sent, health_stop_confirmed, health_abort;
static uint32_t health_since, health_stop_since;
static unsigned health_samples,health_with_hr;
static xstats_t health_latest;
static bool health_stop_ack, health_requested;
static uint32_t last_health_ms;
enum { SILENCIO_MS=60000u, ATRASO_MS=10000u };
#if BLE_MONITOR
/* Um ponto por mensagem 8/47. Zero reserva espaco sem inventar pulso. */
static uint8_t historico[sizeof ((visor_t *)0)->historico];
static unsigned pos_hist, total_hist;
static uint8_t seq_anterior;
#endif

typedef enum { ST_START, ST_AUTH, ST_ACK_VERIFY, ST_CONFIRM, ST_ACK_CONFIRM,
    ST_BATTERY, ST_ACK_BATTERY, ST_PROBE_PAUSE, ST_PROBE_TX, ST_PROBE_WAIT, ST_ACK_PROBE, ST_HEALTH_START, ST_HEALTH_WAIT,
    ST_HEALTH_STOP, ST_HEALTH_STOP_WAIT, ST_ACK_HEALTH_STOP, ST_ACK_OTHER, ST_ACK_REJECT } stage_t;
static stage_t stage, resume_stage;
static uint32_t resume_since;
static bool start_ok, proof_ok, confirm_seen, compact_seen, encrypted_ok;
static uint8_t private_battery;
static xauth_session_t session;
typedef struct { uint8_t type,seq;uint16_t n;uint32_t arrival;uint8_t payload[XFRAME_LIMIT]; } rx_item_t;
static rx_item_t queue[4];
static unsigned q_head,q_count;
static xauth_result_t proof_result;
static const char *reject_reason;
static uint8_t material[32], input[32];
static unsigned digits;
static bool receiving, have_key;
#if !BLE_AUTONOMO
static uint32_t input_ms, key_ms;
#endif
static size_t sent, total;
static uint32_t since;
static uint16_t mtu;
static unsigned n_notify, n_bytes;
static uint8_t error;
static const char *reason="NAO INICIADO";
static xframe_rx_t decoder;
static xframe_config_t config;
static uint8_t response_seq;
static uint32_t ms(void) { return to_ms_since_boot(get_absolute_time()); }
static void evento(uint8_t tipo,uint16_t canal,uint8_t *p,uint16_t n);
void xble_clear_key(void) {
    xauth_zero(material,sizeof material);
    xauth_zero(input,sizeof input);
    digits=0;receiving=false;have_key=false;
}
bool xble_key_ready(void) { return have_key; }
bool xble_proof_ok(void) { return proof_ok; }
bool xble_battery_private(uint8_t*value) {
    if(!encrypted_ok)return false;
    if(value)*value=private_battery;
    return true;
}
bool xble_health_snapshot(xstats_t *stats,unsigned *samples,bool *active) {
    if(stats)*stats=health_latest;
    if(samples)*samples=health_samples;
    if(active)*active=health_started&&!health_stop_sent&&!health_requested&&(state==XBLE_WAIT||state==XBLE_SEND);
    return health_started;
}
#if BLE_MONITOR
bool xble_monitor_stop(void) {
    if(!health_started || (state!=XBLE_SEND && state!=XBLE_WAIT))return false;
    if(!health_requested && !health_stop_sent) puts("[MONITOR] PARADA SOLICITADA POR JOY");
    /* Um ACK pendente termina antes de 8/46. Cliques repetidos sao idempotentes. */
    health_requested=true;
    return true;
}
bool xble_monitor_view(visor_t *v, uint8_t pagina) {
    if(!health_started || !v)return false;
    const bool open=state==XBLE_SEND||state==XBLE_WAIT;
    *v=(visor_t){
        .pagina=pagina, .ativo=open, .parando=open&&(health_stop_sent||health_requested),
        .atrasado=open && (ms()-last_health_ms>=ATRASO_MS),
        .bpm=(health_latest.present&XSTAT_HEART)?(uint8_t)health_latest.heart_rate:0,
        .bat=encrypted_ok?private_battery:255,
        .passos=(health_latest.present&XSTAT_STEPS)?health_latest.steps:UINT32_MAX,
        .calorias=(health_latest.present&XSTAT_CALORIES)?health_latest.calories:UINT32_MAX,
        .horas=(health_latest.present&XSTAT_STANDING)?health_latest.standing_hours:UINT32_MAX,
        .amostras=health_samples, .n=(uint8_t)total_hist
    };
    if(v->atrasado)v->bpm=0;
    unsigned i=(pos_hist+sizeof historico-total_hist)%sizeof historico;
    for(unsigned k=0;k<total_hist;k++)v->historico[k]=historico[(i+k)%sizeof historico];
    return true;
}
#endif
static void clear_session(void) {
    xauth_zero(&session,sizeof session);xauth_zero(confirm_payload,sizeof confirm_payload);
    confirm_len=0;xauth_zero(frame,sizeof frame);
    xauth_zero(queue,sizeof queue);q_head=q_count=0;
}
#if BLE_AUTONOMO
#include "credencial.h"
bool xble_material_local(const uint8_t *esperado, const uint8_t *nonce) {
    uint8_t mac[6];
    xble_clear_key();
    static const uint8_t zero[16] = {0};
    if (state!=XBLE_IDLE || !memcmp(nonce,zero,16) ||
        cred_ler(mac,material)!=CRED_GRAVADO || memcmp(mac,esperado,6)) {
        xble_clear_key();
        return false;
    }
    memcpy(material+16,nonce,16);
    have_key=true;
    return true;
}
bool xble_rejeitado(void) {
    return state==XBLE_FAIL && (proof_result==XAUTH_BAD_PROOF || stage==ST_ACK_REJECT);
}
#else
static int hex(int c) {
    if(c>='0'&&c<='9') return c-'0';
    if(c>='A'&&c<='F') return c-'A'+10;
    if(c>='a'&&c<='f') return c-'a'+10;
    return -1;
}
static void reset_input(void) { xauth_zero(input,sizeof input);digits=0;receiving=false; }
void xble_usb_tick(bool aceitar) {
    if(have_key && ms()-key_ms>=120000u) { xble_clear_key();puts("[AUTH] MATERIAL EXPIRADO"); }
    if(!aceitar||(receiving&&ms()-input_ms>2000u)) reset_input();
    /* Nao bloquear o polling CYW43. Nunca ecoar os dados recebidos. */
    for(unsigned i=0;i<96;i++) {
        int c=getchar_timeout_us(0);
        if(c<0) break;
        if(!aceitar) continue;
        if(c=='K') { reset_input();receiving=true;input_ms=ms();continue; }
        if(!receiving) continue;
        input_ms=ms();
        if(c=='\r') continue;
        if(c=='\n') {
            if(digits==64) {
                xauth_zero(material,sizeof material);memcpy(material,input,32);
                have_key=true;key_ms=ms();
                puts("[AUTH] MATERIAL RECEBIDO; CONEXAO ALVO ATIVA");
            } else puts("[AUTH] ENTRADA INVALIDA");
            reset_input();continue;
        }
        int d=hex(c);
        if(d<0||digits>=64) { reset_input();puts("[AUTH] ENTRADA INVALIDA");continue; }
        unsigned j=digits/2;
        if(!(digits&1)) input[j]=(uint8_t)(d<<4); else input[j]|=(uint8_t)d;
        digits++;
    }
}
#endif
static void step(xble_state_t s,const char *r) {
    state=s; reason=r; since=ms();
}
static void unsubscribe_local(void) {
    if(listening) {
        gatt_client_stop_listening_for_characteristic_value_updates(&listener);
        listening=false;
    }
}
static void fail(const char *r,uint8_t e) {
    xble_clear_key();clear_session();error=e;step(XBLE_FAIL,r);
    printf("[XIAOMI] FALHA %s STATUS=%02X\n",r,(unsigned)e);
}
void xble_reset(void) {
    unsubscribe_local();
    conn=HCI_CON_HANDLE_INVALID;
    requested=false;
    memset(&rx_ch,0,sizeof rx_ch);memset(&tx_ch,0,sizeof tx_ch);
    xframe_rx_reset(&decoder);
    memset(&config,0,sizeof config);
    n_notify=n_bytes=sent=total=0;error=response_seq=0;mtu=23;
    stage=ST_START;start_ok=proof_ok=confirm_seen=compact_seen=encrypted_ok=false;
    private_battery=0;proof_result=XAUTH_IGNORE;
    health_started=health_stop_sent=health_stop_confirmed=health_abort=false;
    last_health_ms=0;health_stop_ack=health_requested=false;
#if BLE_MONITOR
    pos_hist=total_hist=seq_anterior=0;
    memset(historico,0,sizeof historico);
#endif
    probe_since=0;l2_events=0;current=REPEAT_BATTERY;
    first_battery_seq=second_battery=0;
    for(unsigned i=0;i<N_PROBES;i++) probes[i]=(query_status_t){.result=XMSG_OTHER};
    health_since=health_stop_since=0;health_samples=health_with_hr=0;health_latest=(xstats_t){0};
    xble_clear_key();clear_session();
    step(XBLE_IDLE,"NAO INICIADO");
}
void xble_cancel(void) {
    unsubscribe_local();
    requested=false; conn=HCI_CON_HANDLE_INVALID;
    xble_clear_key();clear_session();
    if(state==XBLE_CCCD||state==XBLE_SEND||state==XBLE_WAIT) fail("CANCELADO",0);
}
void xble_link_lost(void) {
    unsubscribe_local(); requested=false; conn=HCI_CON_HANDLE_INVALID;
    xble_clear_key();clear_session();
    if(state==XBLE_CCCD||state==XBLE_SEND||state==XBLE_WAIT) {
        fail("LINK PERDIDO",0);
        if(health_started||(BLE_STATE_PROBE&&encrypted_ok))xble_report();
    }
}
xble_state_t xble_state(void) { return state; }
const char *xble_label(void) {
    if(BLE_STATE_PROBE&&(state==XBLE_SEND||state==XBLE_WAIT)&&encrypted_ok)
        return current==REPEAT_BATTERY ?
               (probes[current].sent?"BAT2 AGUARDA":"OBSERVA L2") :
               (probes[current].sent?"ESTADO 2/78":"BAT2 OK");
    if(BLE_STATE_PROBE&&state==XBLE_OK&&encrypted_ok) {
        if(probes[REPEAT_BATTERY].result!=XMSG_OK)
            return probes[REPEAT_BATTERY].result==XMSG_REJECTED?"BAT2 REJEITADA":
                   probes[REPEAT_BATTERY].malformed?"BAT2 FORMATO":"BAT2 TIMEOUT";
        return probes[READ_STATE].result==XMSG_OK?"BAT2 OK EST OK":
               probes[READ_STATE].result==XMSG_REJECTED?"BAT2 OK EST NEG":
               probes[READ_STATE].malformed?"BAT2 OK EST FORM":"BAT2 OK EST TIME";
    }
    if((state==XBLE_SEND||state==XBLE_WAIT)&&health_started)
        return (health_requested||health_stop_sent)?"SAUDE PARANDO":"SAUDE AO VIVO";
    switch(state) {
    case XBLE_CCCD:return "FE95 NOTIFY";
    case XBLE_SEND:return stage==ST_START?"FE95 TX START":stage==ST_AUTH?"AUTH TX NONCE":
        stage==ST_CONFIRM?"AUTH TX CONF":stage==ST_BATTERY?"BAT PRIV TX":"BLE TX ACK";
    case XBLE_WAIT:return stage==ST_START?"FE95 AGUARDA":stage==ST_BATTERY?"BAT PRIV AGUARDA":"AUTH AGUARDA";
    case XBLE_OK:return encrypted_ok?"AUTH OK":proof_ok?"CHAVE OK":"FE95 START OK";
    case XBLE_FAIL:return start_ok?"AUTH FALHA":"FE95 FALHA";
    default:return "FE95 NAO TESTADO";
    }
}
void xble_report(void) {
    printf("[XIAOMI] %s MOTIVO=%s STATUS=%02X MTU=%u TX=%u/%u NOTIFY=%u BYTES=%u FRAMES=%u CRC_ERROS=%u FORMATO_ERROS=%u\n",
           xble_label(),reason,(unsigned)error,(unsigned)mtu,(unsigned)sent,(unsigned)total,
           n_notify,n_bytes,decoder.frames,decoder.crc_errors,decoder.format_errors);
    if(BLE_STATE_PROBE&&encrypted_ok) {
        printf("[CTRL] RESUMO BAT1=%u%% BAT2=%s ACK_BAT2=%s ESTADO=%s ACK_ESTADO=%s L2=%u\n",
               (unsigned)private_battery,query_result(REPEAT_BATTERY),
               probes[REPEAT_BATTERY].ack?"SIM":"NAO",query_result(READ_STATE),
               probes[READ_STATE].ack?"SIM":"NAO",l2_events);
    }
    if(health_started)printf("[SAUDE] RESUMO AMOSTRAS=%u COM_BPM=%u STOP_ENVIADO=%s STOP_CONFIRMADO=%s ACK_STOP_L1=%s\n",
        health_samples,health_with_hr,health_stop_sent?"SIM":"NAO",health_stop_confirmed?"SIM":"NAO",health_stop_ack?"SIM":"NAO");
    if(start_ok) {
        printf("[XIAOMI] START_RSP seq=%u TLV=%s VER=%u.%u.%u MPS=%u WIN=%u TIMEOUT_MS=%u\n",
            (unsigned)response_seq,config.tlv_ok?"OK":"PARCIAL",
            (unsigned)config.version[0],(unsigned)config.version[1],(unsigned)config.version[2],
            (unsigned)config.mps,(unsigned)config.window,(unsigned)config.timeout_ms);
        if(proof_ok) puts("[AUTH] CHAVE VALIDADA (HMAC OK)");
        if(confirm_seen) puts("[AUTH] DEVICECONFIRM RECEBIDO; TESTE DE LEITURA PRIVADA");
        if(encrypted_ok) printf("[AUTH] CANAL CRIPTOGRAFADO OK; BATERIA PRIVADA=%u%%\n",(unsigned)private_battery);
        else if(state==XBLE_OK && !proof_ok) puts("[AUTH] SEM CHAVE; AUTENTICACAO NAO EXECUTADA");
        else if(state==XBLE_FAIL) printf("[AUTH] ETAPA NAO CONCLUIDA: %s\n",reason);
        else puts("[AUTH] VERIFICACAO EM CURSO");
    }
}
void xble_start(hci_con_handle_t handle,const inventario_t *inv) {
    if(state!=XBLE_IDLE) return;
    conn=handle;
    if(conn==HCI_CON_HANDLE_INVALID) { fail("LINK AUSENTE",0);return; }
    unsigned matches=0;
    /* Aceita somente as duas caracteristicas no MESMO servico FE95. */
    for(unsigned s=0;s<inv->n_servicos;s++) {
        if(inv->servicos[s].gatt.uuid16!=0xfe95) continue;
        const gatt_client_characteristic_t *r=NULL,*t=NULL;
        unsigned nr=0,nt=0;
        for(unsigned i=0;i<inv->n_caract;i++) {
            const caract_info_t *c=&inv->caract[i];
            if(c->servico!=s) continue;
            if(c->gatt.uuid16==0x005e && (c->gatt.properties&ATT_PROPERTY_NOTIFY)) { r=&c->gatt;nr++; }
            if(c->gatt.uuid16==0x005f && (c->gatt.properties&ATT_PROPERTY_WRITE_WITHOUT_RESPONSE)) { t=&c->gatt;nt++; }
        }
        if(nr==1&&nt==1) { rx_ch=*r;tx_ch=*t;matches++; }
    }
    if(matches!=1) { fail("CANAL FE95 AUSENTE/AMBIGUO",0);return; }
    if(gatt_client_get_mtu(conn,&mtu)!=0 || mtu<23) mtu=23;
    stage=ST_START;total=xframe_start(frame);
    printf("[AUTH] PERFIL VALIDADO REQUEST_FIELD=%u RESPONSE_FIELD=%u SEQ=%u\n",
           (unsigned)XAUTH_REQUEST_FIELD,(unsigned)XAUTH_RESPONSE_FIELD,(unsigned)XAUTH_DATA_SEQ);
    printf("[AUTH] CONFIRMACAO EXPERIMENTAL FIELD=%u RSP=%u\n",
           (unsigned)XAUTH_CONFIRM_FIELD,(unsigned)XAUTH_CONFIRM_RESPONSE_FIELD);
    printf("[XIAOMI] CANAL FE95 RX=%04X TX=%04X MTU=%u\n",
            (unsigned)rx_ch.value_handle,(unsigned)tx_ch.value_handle,(unsigned)mtu);
    gatt_client_listen_for_characteristic_value_updates(&listener,evento,conn,&rx_ch);
    listening=true;step(XBLE_CCCD,"AGUARDA CCCD");
    uint8_t rc=gatt_client_write_client_characteristic_configuration(
            evento,conn,&rx_ch,GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION);
    if(rc) { unsubscribe_local();fail("INICIO CCCD",rc); }
}
/* Notificacoes podem chegar juntas, inclusive enquanto um ACK esta
   pendente. O callback apenas copia; processamento e envio no tick BLE. */
static void frame_rx(uint8_t tipo,uint8_t seq,const uint8_t *p,size_t n) {
    printf("[XIAOMI] RX FRAME TIPO=%u SEQ=%u LEN=%u CRC=OK\n",
           (unsigned)tipo,(unsigned)seq,(unsigned)n);
    if(state!=XBLE_WAIT&&state!=XBLE_SEND)return;
    if(tipo==1) {
        /* ACK separado da resposta de aplicacao, sem avancar a sonda. */
        if(!BLE_STATE_PROBE && health_stop_sent && n==0 &&
           seq==(uint8_t)(XAUTH_DATA_SEQ+4u) && !health_stop_ack) {
            health_stop_ack=true;
            printf("[SAUDE] ACK_L1 8/46 SEQ_TX=%u DT_MS=%lu\n",(unsigned)seq,
                   (unsigned long)(ms()-health_stop_since));
        }
        if(BLE_STATE_PROBE&&encrypted_ok&&n==0) {
            for(unsigned i=0;i<N_PROBES;i++){
                query_status_t *q=&probes[i];
                if(q->sent&&!q->ack&&seq==q->tx_seq){
                    q->ack=true;
                    printf("[CTRL] ACK_L1 %s SEQ_TX=%u DT_MS=%lu\n",query_name((query_t)i),
                           (unsigned)seq,(unsigned long)(ms()-q->start));
                    break;
                }
            }
        }
        return;
    }
    if(q_count>=4||n>XFRAME_LIMIT){fail("FILA RX CHEIA",0);return;}
    rx_item_t *it=&queue[(q_head+q_count)%4];
    it->type=tipo;it->seq=seq;it->n=(uint16_t)n;it->arrival=ms();
    if(n)memcpy(it->payload,p,n);
    q_count++;
}
static void ack(uint8_t seq,stage_t next_stage) {
    total=xframe_make(frame,sizeof frame,1,seq,NULL,0);sent=0;
    stage=next_stage;step(XBLE_SEND,"ENVIA ACK L1");
}
static void ack_other(uint8_t seq) {
    resume_stage=stage;resume_since=since;ack(seq,ST_ACK_OTHER);
}
static void health_send(bool enable) {
    uint8_t p[8];size_t len=xauth_health_command(p,sizeof p,&session,enable);
    total=len?xframe_make(frame,sizeof frame,3,(uint8_t)(XAUTH_DATA_SEQ+(enable?3:4)),p,len):0;
    xauth_zero(p,sizeof p);
    if(!total){fail("MONTAGEM COMANDO SAUDE",0);return;}
    sent=0;stage=enable?ST_HEALTH_START:ST_HEALTH_STOP;
    step(XBLE_SEND,enable?"ENVIA SAUDE 8/45":"ENVIA SAUDE 8/46");
}
static void probe_send(void) {
    uint8_t p[8];
    size_t len=current==REPEAT_BATTERY?xauth_battery_command(p,sizeof p,&session):
                                      xauth_device_state_command(p,sizeof p,&session);
    query_status_t *q=&probes[current];
    q->tx_seq=(uint8_t)(XAUTH_DATA_SEQ+3u+(unsigned)current);
    total=len?xframe_make(frame,sizeof frame,3,q->tx_seq,p,len):0;
    xauth_zero(p,sizeof p);
    if(!total){fail("MONTAGEM CONSULTA",0);return;}
    sent=0;stage=ST_PROBE_TX;step(XBLE_SEND,current==REPEAT_BATTERY?"ENVIA BAT2":"ENVIA ESTADO");
}
static void health_finish(const char *why) {
    clear_session();step(XBLE_OK,why);xble_report();
}
static void health_sample(const xstats_t *m,uint8_t seq,uint32_t arrival) {
#if BLE_MONITOR
    /* Uma retransmissao imediata recebe ACK, mas nao cria outro ponto. */
    if(total_hist && seq==seq_anterior && arrival-last_health_ms<ATRASO_MS) {
        puts("[MONITOR] SEQ 8/47 REPETIDA");
        return;
    }
    seq_anterior=seq;
#else
    (void)seq;
#endif
    last_health_ms=arrival;
    health_latest=*m;health_samples++;
    /* 0 e 255 nao representam uma medida de pulso; nao inventar BPM. */
    if(health_latest.heart_rate==0||health_latest.heart_rate>=255)
        health_latest.present&=~XSTAT_HEART;
    if(health_latest.present&XSTAT_HEART)health_with_hr++;
#if BLE_MONITOR
    historico[pos_hist]=(health_latest.present&XSTAT_HEART)?(uint8_t)health_latest.heart_rate:0;
    pos_hist=(pos_hist+1u)%sizeof historico;
    if(total_hist<sizeof historico)total_hist++;
#endif
    printf("[SAUDE] AMOSTRA=%u BPM=",health_samples);
    if(health_latest.present&XSTAT_HEART)printf("%lu",(unsigned long)health_latest.heart_rate);else printf("ND");
    printf(" PASSOS=");
    if(m->present&XSTAT_STEPS)printf("%lu",(unsigned long)m->steps);else printf("ND");
    printf(" CALORIAS=");
    if(m->present&XSTAT_CALORIES)printf("%lu",(unsigned long)m->calories);else printf("ND");
    printf(" HORAS_EM_PE=");
    if(m->present&XSTAT_STANDING)printf("%lu",(unsigned long)m->standing_hours);else printf("ND");
    puts("");
}
static void process_frame(const rx_item_t *it) {
    uint8_t tipo=it->type,seq=it->seq;
    const uint8_t *p=it->payload;size_t n=it->n;
    if(tipo==0){fail("NAK TRANSPORTE",0);return;}
    if(stage==ST_START) {
        if(tipo!=2||!xframe_start_response(p,n,&config)) return;
        response_seq=seq;start_ok=true;
        puts("[XIAOMI] FE95 START OK");
        if(!have_key) { step(XBLE_OK,"START RSP CRC OK");xble_report();return; }
        puts("[AUTH] MATERIAL PRESENTE APOS START");
        if(!config.tlv_ok) { fail("START TLV INVALIDO",0);return; }
        uint8_t payload[48];
        size_t len=xauth_request(payload,sizeof payload,material+16);
        total=len?xframe_make(frame,sizeof frame,3,XAUTH_DATA_SEQ,payload,len):0;
        xauth_zero(payload,sizeof payload);
        if(!total) { fail("MONTAGEM APPVERIFY",0);return; }
        stage=ST_AUTH;sent=0;step(XBLE_SEND,"ENVIA APPVERIFY");return;
    }
    if(tipo!=3)return;
    if(stage==ST_AUTH) {
        proof_result=xauth_verify_session(p,n,material,material+16,&session);
        if(proof_result==XAUTH_IGNORE){ack_other(seq);return;}
        if(proof_result==XAUTH_VALID) {
            proof_ok=true;puts("[AUTH] CHAVE VALIDADA (HMAC OK)");
            confirm_len=xauth_confirm(confirm_payload,sizeof confirm_payload,&session);
            xauth_zero(session.phone_proof,sizeof session.phone_proof);
        }
        xble_clear_key();ack(seq,ST_ACK_VERIFY);return;
    }
    if(stage==ST_CONFIRM) {
        xauth_confirm_t r;
        xauth_confirm_diagnostic(p,n);
        xmsg_result_t res=xauth_confirm_response(p,n,&r);
        if(res==XMSG_REJECTED){
            printf("[AUTH] APPCONFIRM STATUS NAO ZERO; STATUS100=%s%lu ACCOUNT_STATUS8=%s%lu\n",
                r.has_status?"":"AUSENTE/",(unsigned long)r.status,
                r.has_account_status?"":"AUSENTE/",(unsigned long)r.account_status);
            reject_reason="APPCONFIRM STATUS NAO ZERO";ack(seq,ST_ACK_REJECT);return;
        }
        if(res==XMSG_UNCONFIRMED){
            compact_seen=true;
            if(r.has_unknown3)printf("[AUTH] ACCOUNT CAMPO3=%lu (SEM SEMANTICA DOCUMENTADA)\n",(unsigned long)r.unknown3);
            puts("[AUTH] RESPOSTA SEM DEVICECONFIRM; NAO CONSULTA BATERIA");
            ack_other(seq);return;
        }
        if(res!=XMSG_OK){
            if(res==XMSG_FORMAT)puts("[AUTH] FORMATO CONFIRMACAO NAO RECONHECIDO");
            ack_other(seq);return;
        }
        confirm_seen=true;
        printf("[AUTH] DEVICECONFIRM RECEBIDO; STATUS100=%s%lu AUTH=%s STEP4=%s\n",
            r.has_status?"":"AUSENTE/",(unsigned long)r.status,
            r.has_auth?"SIM":"NAO",r.known_step4?"SIM":"NAO");
        if(r.known_step4)printf("[AUTH] STEP4 CAMPO1=%s%lu CAP=%s%lu CAP2=%s%lu\n",
            r.has_field1?"":"?",(unsigned long)r.field1,
            r.has_capability?"":"?",(unsigned long)r.capability,
            r.has_capability2?"":"?",(unsigned long)r.capability2);
        puts("[AUTH] TESTE DE LEITURA; CONFIRMACAO FINAL AINDA PENDENTE");
        ack(seq,ST_ACK_CONFIRM);return;
    }
    xl2_info_t info={0};
    bool parsed=false;
    if(BLE_STATE_PROBE && (stage==ST_BATTERY||stage==ST_PROBE_PAUSE||stage==ST_PROBE_WAIT)){
        parsed=xauth_l2_diagnostic(p,n,&session,seq,&info);
        if(parsed) l2_events++;
    }
    if(stage==ST_PROBE_PAUSE){ack_other(seq);return;}
    if(stage==ST_PROBE_WAIT){
        query_status_t *q=&probes[current];
        uint32_t elapsed=it->arrival-q->start;
        if(elapsed>PROBE_WAIT_MS||!parsed||info.type!=2||
           info.subtype!=(current==REPEAT_BATTERY?1u:78u)||n<2||p[1]!=2){
            ack_other(seq);return;
        }
        if(current==REPEAT_BATTERY&&seq==first_battery_seq){
            puts("[CTRL] REPETICAO DA PRIMEIRA BATERIA IGNORADA");
            ack_other(seq);return;
        }
        xdevice_state_t r={0};
        xmsg_result_t res=current==REPEAT_BATTERY?
            xauth_battery_response(p,n,&session,&second_battery):
            xauth_device_state_response(p,n,&session,&r);
        if(res!=XMSG_OK&&res!=XMSG_REJECTED){
            q->malformed=true;
            printf("[CTRL] FORMATO INESPERADO %s\n",query_name(current));
            ack_other(seq);return;
        }
        q->result=res;
        printf("[CTRL] DATA %s SEQ_RX=%u DT_MS=%lu RESULTADO=%s\n",query_name(current),
               (unsigned)seq,(unsigned long)elapsed,query_result(current));
        if(current==REPEAT_BATTERY&&res==XMSG_OK){
            printf("[CTRL] BAT1=%u%% BAT2=%u%%\n",(unsigned)private_battery,(unsigned)second_battery);
        }else if(current==READ_STATE){
            printf("[ESTADO] RESPOSTA 2/78 STATUS=%s%lu\n",r.has_status?"":"AUSENTE/",(unsigned long)r.status);
            if(res==XMSG_OK){
                printf("[ESTADO] BASIC_DEVICE_STATE48 MASCARA=0x%02lX\n",(unsigned long)r.present);
                for(unsigned i=0;i<4;i++)if(r.present&(1u<<i))
                    printf("[ESTADO] CAMPO%u=%lu (VALOR BRUTO)\n",i+1,(unsigned long)r.field[i]);
            }
        }
        ack(seq,ST_ACK_PROBE);return;
    }
    if(stage==ST_BATTERY){
        uint8_t bat=0;
        xmsg_result_t res=xauth_battery_response(p,n,&session,&bat);
        if(res==XMSG_REJECTED){
            reject_reason="BATERIA PRIVADA REJEITADA";ack(seq,ST_ACK_REJECT);return;
        }
        if(res!=XMSG_OK){
            if(res==XMSG_FORMAT)puts("[AUTH] DATA CRIPTOGRAFADO NAO RECONHECIDO");
            ack_other(seq);return;
        }
        private_battery=bat;first_battery_seq=seq;
        encrypted_ok=true;
        ack(seq,ST_ACK_BATTERY);return;
    }
    if(stage==ST_HEALTH_WAIT||stage==ST_HEALTH_STOP_WAIT) {
        xhealth_msg_t m;
        xmsg_result_t res=xauth_health_response(p,n,&session,&m);
        if(res==XMSG_REJECTED){
            printf("[SAUDE] RESPOSTA 8/%lu STATUS=%lu\n",(unsigned long)m.subtype,(unsigned long)m.status);
            if(stage==ST_HEALTH_STOP_WAIT&&m.subtype==46){ack(seq,ST_ACK_HEALTH_STOP);return;}
            if(stage==ST_HEALTH_WAIT&&m.subtype==45)health_abort=true;
        } else if(res==XMSG_OK){
            if(m.subtype==45&&stage==ST_HEALTH_WAIT)
                printf("[SAUDE] RESPOSTA 8/45 STATUS=%s%lu\n",m.has_status?"":"AUSENTE/",(unsigned long)m.status);
            else if(m.subtype==47&&stage==ST_HEALTH_WAIT)health_sample(&m.stats,seq,it->arrival);
            else if(m.subtype==46&&stage==ST_HEALTH_STOP_WAIT){
                /* Sem status explicitamente zero, nao alegar confirmacao. */
                health_stop_confirmed=m.has_status&&m.status==0;
                puts("[SAUDE] RESPOSTA 8/46 RECEBIDA");
                ack(seq,ST_ACK_HEALTH_STOP);return;
            }
        } else if(res==XMSG_FORMAT)puts("[SAUDE] MENSAGEM CRIPTOGRAFADA MALFORMADA");
        ack_other(seq);return;
    }
}
static void evento(uint8_t tipo,uint16_t canal,uint8_t *p,uint16_t n) {
    (void)canal;
    if(tipo!=HCI_EVENT_PACKET || n<2 || conn==HCI_CON_HANDLE_INVALID) return;
    switch(hci_event_packet_get_type(p)) {
    case GATT_EVENT_QUERY_COMPLETE:
        if(n<9 || state!=XBLE_CCCD || gatt_event_query_complete_get_handle(p)!=conn) break;
        error=gatt_event_query_complete_get_att_status(p);
        if(error) { fail("CCCD ATT",error);break; }
        puts("[XIAOMI] NOTIFY 005E OK");
        step(XBLE_SEND,"ENVIA START");
        break;
    case GATT_EVENT_CAN_WRITE_WITHOUT_RESPONSE:
        /* Ha somente um cliente GATT e um pedido pendente. */
        if(state!=XBLE_SEND || !requested) break;
        requested=false;
        {
            size_t chunk=total-sent;
            size_t max=(size_t)(mtu-3);
            if(chunk>max) chunk=max;
            uint8_t rc=gatt_client_write_value_of_characteristic_without_response(
                conn,tx_ch.value_handle,(uint16_t)chunk,frame+sent);
            if(rc) { fail("WRITE 005F",rc);break; }
            sent+=chunk;
            if(sent==total) {
                switch(stage) {
                case ST_START:
                    printf("[XIAOMI] START_REQ ENVIADO TOTAL=%u\n",(unsigned)total);
                    step(XBLE_WAIT,"AGUARDA START RSP");break;
                case ST_AUTH:
                    puts("[AUTH] APPVERIFY ENVIADO; AGUARDANDO DEVICEVERIFY");
                    step(XBLE_WAIT,"AGUARDA DEVICEVERIFY");break;
                case ST_ACK_VERIFY:
                    if(proof_result!=XAUTH_VALID){
                        fail(proof_result==XAUTH_BAD_PROOF?"HMAC NAO CONFERE":"FORMATO DEVICEVERIFY",0);
                        xble_report();break;
                    }
                    if(!confirm_len){fail("MONTAGEM APPCONFIRM",0);break;}
                    total=xframe_make(frame,sizeof frame,3,(uint8_t)(XAUTH_DATA_SEQ+1),confirm_payload,confirm_len);
                    xauth_zero(confirm_payload,sizeof confirm_payload);confirm_len=0;
                    if(!total){fail("QUADRO APPCONFIRM",0);break;}
                    sent=0;stage=ST_CONFIRM;step(XBLE_SEND,"ENVIA APPCONFIRM");break;
                case ST_CONFIRM:
                    puts("[AUTH] COMPANION DEVICE CAMPO2 WIRE=5 FLOAT32");
                    puts("[AUTH] APPCONFIRM ENVIADO; AGUARDANDO RESPOSTA 1/27");
                    step(XBLE_WAIT,"AGUARDA APPCONFIRM");break;
                case ST_ACK_CONFIRM: {
                    uint8_t payload[8];
                    size_t len=xauth_battery_command(payload,sizeof payload,&session);
                    total=len?xframe_make(frame,sizeof frame,3,(uint8_t)(XAUTH_DATA_SEQ+2),payload,len):0;
                    xauth_zero(payload,sizeof payload);
                    if(!total){fail("MONTAGEM BATERIA PRIVADA",0);break;}
                    sent=0;stage=ST_BATTERY;step(XBLE_SEND,"ENVIA BATERIA PRIVADA");break;
                }
                case ST_BATTERY:
                    puts("[AUTH] CONSULTA BATERIA CRIPTOGRAFADA ENVIADA 2/1");
                    step(XBLE_WAIT,"AGUARDA BATERIA PRIVADA");break;
                case ST_ACK_BATTERY:
                    if(BLE_STATE_PROBE) {
                        puts("[ESTADO] BATERIA PRIVADA OK; OBSERVACAO PASSIVA 3000 ms");
                        probe_since=ms();stage=ST_PROBE_PAUSE;step(XBLE_WAIT,"OBSERVA L2");break;
                    }
                    puts("[AUTH] CANAL CRIPTOGRAFADO OK; INICIANDO SONDA SAUDE");
                    health_send(true);break;
                case ST_PROBE_TX: {
                    query_status_t *q=&probes[current];
                    q->sent=true;q->start=ms();
                    printf("[CTRL] TX %s SEQ_TX=%u LIMITE_MS=%u\n",query_name(current),
                           (unsigned)q->tx_seq,(unsigned)PROBE_WAIT_MS);
                    stage=ST_PROBE_WAIT;step(XBLE_WAIT,"AGUARDA DATA");break;
                }
                case ST_ACK_PROBE:
                    if(current==REPEAT_BATTERY&&probes[current].result==XMSG_OK){
                        current=READ_STATE;probe_since=ms();
                        stage=ST_PROBE_PAUSE;step(XBLE_WAIT,"PAUSA ANTES DE 2/78");
                    }else if(current==REPEAT_BATTERY)health_finish("SEGUNDA BATERIA REJEITADA");
                    else health_finish(probes[current].result==XMSG_OK?"ESTADO RECEBIDO":"ESTADO REJEITADO");
                    break;
                case ST_HEALTH_START:
                    health_started=true;health_since=last_health_ms=ms();
#if BLE_MONITOR
                    puts("[SAUDE] COMANDO 8/45 ENVIADO; MONITOR CONTINUO");
                    puts("[MONITOR] A ANTERIOR / B PROXIMA / JOY PARAR");
#else
                    puts("[SAUDE] COMANDO 8/45 ENVIADO; JANELA 30s");
#endif
                    step(XBLE_WAIT,"AGUARDA SAUDE");stage=ST_HEALTH_WAIT;break;
                case ST_HEALTH_STOP:
                    health_stop_sent=true;health_stop_since=ms();
                    puts("[SAUDE] COMANDO 8/46 ENVIADO; AGUARDA RESPOSTA");
                    step(XBLE_WAIT,"AGUARDA STOP");stage=ST_HEALTH_STOP_WAIT;break;
                case ST_ACK_HEALTH_STOP:
                    health_finish(health_samples?"SONDA SAUDE FINALIZADA":"SEM AMOSTRAS SAUDE");break;
                case ST_ACK_REJECT:
                    fail(reject_reason,0);xble_report();break;
                case ST_ACK_OTHER:
                    stage=resume_stage;step(XBLE_WAIT,"AGUARDA RESPOSTA");since=resume_since;break;
                case ST_HEALTH_WAIT: case ST_HEALTH_STOP_WAIT: case ST_PROBE_PAUSE: case ST_PROBE_WAIT:
                    fail("ESTADO TX INCONSISTENTE",0);break;
                }
            }
        }
        break;
    case GATT_EVENT_NOTIFICATION:
        /* SDK 2.1.1 tem service_id/connection_id nos eventos GATT.
           Use os getters do SDK e valide o offset real antes dos demais. */
        if(n<8) break;
        {
            const uint8_t *value=gatt_event_notification_get_value(p);
            size_t offset=(size_t)(value-p);
            if(offset>n || gatt_event_notification_get_handle(p)!=conn ||
               gatt_event_notification_get_value_handle(p)!=rx_ch.value_handle) break;
            uint16_t l=gatt_event_notification_get_value_length(p);
            if(l>n-offset) break;
            n_notify++;n_bytes+=l;
            if(state==XBLE_WAIT||state==XBLE_SEND)
                xframe_rx_feed(&decoder,value,l,frame_rx);
        }
        break;
    default:break;
    }
}
void xble_tick(void) {
    /* Drenar quadros recebidos antes do prazo mesmo se o tick chegou tarde.
       A chegada de DATA estranhos nao renova a janela. */
    if(state==XBLE_WAIT&&stage==ST_PROBE_PAUSE&&!q_count&&ms()-probe_since>=PROBE_PAUSE_MS)
        probe_send();
    if(state==XBLE_WAIT&&stage==ST_PROBE_WAIT){
        query_status_t *q=&probes[current];
        if(ms()-q->start>=PROBE_WAIT_MS&&(!q_count||queue[q_head].arrival-q->start>PROBE_WAIT_MS)){
            q->timeout=true;
            printf("[CTRL] TIMEOUT %s ACK_L1=%s\n",query_name(current),q->ack?"SIM":"NAO");
            health_finish(current==REPEAT_BATTERY?"SEM SEGUNDA BATERIA":"SEM RESPOSTA ESTADO");return;
        }
    }
    /* Somente 8/47 decodificado renova o monitor. Os modos legados continuam
       com sua janela de 30 s. Drenar DATA enfileirado dentro do prazo. */
    if(state==XBLE_WAIT&&stage==ST_HEALTH_WAIT){
        const bool silencio=BLE_MONITOR && ms()-last_health_ms>=SILENCIO_MS &&
            (!q_count || queue[q_head].arrival-last_health_ms>SILENCIO_MS);
        const bool fim_teste=!BLE_MONITOR && ms()-health_since>=HEALTH_MS;
        if(silencio)puts("[MONITOR] 60s SEM AMOSTRAS; SOLICITANDO PARADA");
        if(health_requested||health_abort||silencio||fim_teste)health_send(false);
    }
    if(state==XBLE_WAIT&&stage==ST_HEALTH_STOP_WAIT&&ms()-health_stop_since>=HEALTH_STOP_MS &&
       (!q_count || queue[q_head].arrival-health_stop_since>HEALTH_STOP_MS)){
        puts("[SAUDE] STOP SEM CONFIRMACAO DE APLICACAO; ENCERRA LINK");
        health_finish(health_samples?"SONDA SAUDE FINALIZADA":"SEM AMOSTRAS SAUDE");return;
    }
    if((state==XBLE_CCCD||state==XBLE_SEND||state==XBLE_WAIT)&&
        !(state==XBLE_WAIT&&(stage==ST_HEALTH_WAIT||stage==ST_HEALTH_STOP_WAIT||stage==ST_PROBE_WAIT))) {
        if(ms()-since>10000u) {
            fail(stage==ST_AUTH?"TIMEOUT DEVICEVERIFY":stage==ST_CONFIRM?(compact_seen?"TIMEOUT DEVICECONFIRM":"TIMEOUT APPCONFIRM"):
                 stage==ST_BATTERY?"TIMEOUT BATERIA PRIVADA":"TIMEOUT",0);return;
        }
    }
    if(stage==ST_AUTH && (state==XBLE_SEND||state==XBLE_WAIT) && !have_key) { fail("MATERIAL AUSENTE",0);return; }
    if(state==XBLE_WAIT&&q_count){
        rx_item_t item=queue[q_head];xauth_zero(&queue[q_head],sizeof queue[q_head]);
        q_head=(q_head+1)%4;q_count--;
        process_frame(&item);xauth_zero(&item,sizeof item);
    }
    if(state==XBLE_SEND && !requested) {
        requested=true;
        uint8_t rc=gatt_client_request_can_write_without_response_event(evento,conn);
        if(rc) { requested=false;fail("CAN WRITE",rc); }
    }
}
