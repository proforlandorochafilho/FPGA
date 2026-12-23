#include "central.h"
#ifndef BLE_MONITOR
#define BLE_MONITOR 0
#endif
#ifndef BLE_INVENTARIO
#define BLE_INVENTARIO 0
#endif
#if BLE_INVENTARIO
#include "hrs.h"
#endif
#include "ble_data.h"
#include "scan_ble.h"
#include "seguranca_ble.h"
#include "gatt_inventario.h"
#include "bateria.h"
#if !BLE_INVENTARIO
#include "xiaomi_ble.h"
#endif
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "btstack.h"
#if BLE_AUTONOMO
#include "btstack_crypto.h"
#include "credencial.h"
#if !BLE_SMP || !BLE_MONITOR || !BLE_PAIR_TEST || !BLE_BOND_TEST || BLE_INVENTARIO || BLE_STATE_PROBE || BLE_LINK_ONLY
#error V18 requer monitor seguro com vinculo e FreeRTOS SMP
#endif
#endif
#include <stdio.h>
#include <string.h>

typedef enum {
    INICIO, BUSCA, CONEXAO, SEGURANCA, SERVICOS, CAMPOS, BATERIA,
    INVENTARIO, CANCELANDO, SAINDO, FALHA, ENLACE
} fase_t;

#ifndef BLE_BOND_TEST
#define BLE_BOND_TEST 0
#endif
#ifndef BLE_LINK_ONLY
#define BLE_LINK_ONLY 0
#endif
#ifndef BLE_INTERVAL_B
#define BLE_INTERVAL_B 0
#endif
static unsigned tentativas;
static bool perfil_b,medido;
#ifndef BLE_STATE_PROBE
#define BLE_STATE_PROBE 1
#endif
#ifndef BLE_TARGET_MAC
#define BLE_TARGET_MAC ""
#endif
#ifndef BLE_PAIR_TEST
#define BLE_PAIR_TEST 0
#endif
#ifndef BLE_LINK_PROBE_MS
#define BLE_LINK_PROBE_MS 5000u
#endif
static uint32_t link_inicio;
static scan_t scan;
static seg_t seg;
static btstack_packet_callback_registration_t sm_eventos;
static bool desc_valid, gatt_iniciado;
#if !BLE_INVENTARIO
static bool xiaomi_pendente, xiaomi_testado, xiaomi_desliga;
#endif
/* A chave pertence somente ao enlace atual com o MAC configurado. */
static bool alvo_link;
#if BLE_AUTONOMO
/* O controlador fornece 16 bytes novos por sessao. A requisicao do
 * BTstack continua valida mesmo se o enlace cair antes do callback. */
static btstack_crypto_random_t pedido;
static uint8_t nonce[16];
static enum { LIVRE, PENDENTE, PRONTO, DESCARTAR } sorteio;
static bool automatico=true;
static const char *pausa="PAUSADO";
static uint32_t atraso;
static void aleatorio_pronto(void *arg) {
    (void)arg;
    if (sorteio == PENDENTE) sorteio = PRONTO;
    else {
        xauth_zero(nonce, sizeof nonce);
        sorteio = LIVRE;
    }
}
static void invalidar_material(void) {
    if (sorteio == PENDENTE || sorteio == DESCARTAR) sorteio = DESCARTAR;
    else {
        xauth_zero(nonce, sizeof nonce);
        sorteio = LIVRE;
    }
    xble_clear_key();
}
#elif !BLE_INVENTARIO
static bool janela_usb;
static uint32_t ultimo_pedido_usb;
#endif
static uint8_t desc_status, desc_reason;
static unsigned dump_pos;
static uint32_t ultimo_dump, inicio_dump;
static bool dump_ativo;
static uint32_t rx, ultima_mudanca, ultimo_log;
static fase_t fase;
static const char *motivo;
static unsigned codigo;
static bool inicializado, pronto, nova_busca;
static hci_con_handle_t link_id = HCI_CON_HANDLE_INVALID;
static btstack_packet_callback_registration_t eventos;
static inventario_t inv;
static unsigned consultando, selecionado, print_pos;
static bool print_ativo;
static uint32_t ultimo_print;
static gatt_client_characteristic_t bat_campo;
static uint8_t bat_valor, bat_status;
static bool bat_validada, bat_recebida;
static const char *bat_motivo;

static uint32_t agora(void) { return to_ms_since_boot(get_absolute_time()); }
static void gatt_evento(uint8_t, uint16_t, uint8_t *, uint16_t);
static void inventario_pronto(void);

#if BLE_MONITOR
/* Retentativas limitadas por intervalo e pela idade do anuncio. */
static unsigned repeticoes;
static bool repetir;
static uint32_t inicio_retentativa;
static uint8_t pagina_monitor=1;
#if !BLE_AUTONOMO
static uint8_t tipo_alvo;
#endif
enum { MAX_REPETICOES=3, JANELA_ADV_MS=20000u, FRESCOR_AUTO_MS=700u };
static uint32_t bateria_consulta;
static bool bateria_pendente, bateria_leu, bateria_atualizada;
static uint8_t bateria_nova, bateria_monitor;
#if !BLE_AUTONOMO
static void tentar_3e(uint8_t erro) {
    if(erro!=0x3e || !alvo_link || gatt_iniciado || nova_busca ||
       (fase!=ENLACE && fase!=CONEXAO)) return;
    if(repeticoes>=MAX_REPETICOES){
        puts("[MONITOR] LIMITE 3E. JOY PARA BUSCAR");
        return;
    }
    ++repeticoes;
    repetir=true;
    inicio_retentativa=agora();
    printf("[MONITOR] RETENTATIVA 3E %u/%u EM %u ms. JOY CANCELA\n",
           repeticoes,MAX_REPETICOES,1000u<<(repeticoes-1));
}
#endif
static void bateria_monitor_evento(uint8_t tipo,uint16_t canal,uint8_t *p,uint16_t n) {
    (void)canal;
    if(!bateria_pendente || tipo!=HCI_EVENT_PACKET || n<9 || fase!=INVENTARIO ||
       link_id==HCI_CON_HANDLE_INVALID)return;
    switch(hci_event_packet_get_type(p)){
    case GATT_EVENT_CHARACTERISTIC_VALUE_QUERY_RESULT:
        if(n>=13 && gatt_event_characteristic_value_query_result_get_handle(p)==link_id &&
           gatt_event_characteristic_value_query_result_get_value_handle(p)==bat_campo.value_handle){
            const uint8_t *v=gatt_event_characteristic_value_query_result_get_value(p);
            size_t len=gatt_event_characteristic_value_query_result_get_value_length(p);
            bateria_leu=(size_t)(v-p)<n && len<=n-(size_t)(v-p) &&
                        bateria_percentual(v,len,&bateria_nova);
        }
        break;
    case GATT_EVENT_QUERY_COMPLETE:
        if(gatt_event_query_complete_get_handle(p)!=link_id)return;
        bateria_pendente=false;
        if(bateria_leu && !gatt_event_query_complete_get_att_status(p)){
            bateria_atualizada=true;
            bateria_monitor=bateria_nova;
            printf("[MONITOR] BATERIA GATT=%u%%\n",(unsigned)bateria_monitor);
        } else puts("[MONITOR] BATERIA SEM ATUALIZACAO");
        break;
    default:break;
    }
}
static void atualizar_bateria(void) {
    /* Uma consulta GATT somente leitura, sem bloquear o processamento FE95. */
    bool ativa=false;
    if(fase!=INVENTARIO || link_id==HCI_CON_HANDLE_INVALID || !bat_validada ||
       bateria_pendente || agora()-bateria_consulta<120000u ||
       xble_state()!=XBLE_WAIT || !xble_health_snapshot(NULL,NULL,&ativa) || !ativa)return;
    bateria_consulta=agora();
    bateria_leu=false;
    bateria_pendente=true;
    if(gatt_client_read_value_of_characteristic(bateria_monitor_evento,link_id,&bat_campo))
        bateria_pendente=false;
}
#endif
static const char *rotulo(fase_t f) {
    static const char *const texto[] = {
        "INICIANDO HCI","BUSCANDO BLE","CONECTANDO","SEGURANCA BLE","BUSCA SERVICOS",
        "BUSCA CAMPOS","LE BATERIA","GATT INVENTARIO","CANCELANDO","DESCONECTANDO","FALHA","TESTE ENLACE"
    };
    return texto[f];
}
static void mudar(fase_t f) {
    fase = f;
    ultima_mudanca = agora();
#if BLE_AUTONOMO
    if (f == FALHA) {
        repetir = pronto && automatico && link_id == HCI_CON_HANDLE_INVALID;
        if (repetir) {
            atraso = repeticoes < 5 ? (1000u << repeticoes) : 30000u;
            if (repeticoes < 5) ++repeticoes;
            inicio_retentativa = ultima_mudanca;
            printf("[AUTO] NOVA BUSCA EM %lu ms\n",(unsigned long)atraso);
        }
    }
#endif
    printf("[BLE] %s\n", rotulo(f));
}
#if !BLE_AUTONOMO && !BLE_INVENTARIO
static void fechar_janela_usb(bool limpar) {
    janela_usb=false;
    if(limpar) xble_clear_key();
}
static void abrir_janela_usb(void) {
    if (!alvo_link || link_id==HCI_CON_HANDLE_INVALID) return;
    janela_usb=true;
    ultimo_pedido_usb=agora()-500u;
}
static void invalidar_material(void) { fechar_janela_usb(true); }
#elif BLE_INVENTARIO
static void invalidar_material(void) {}
#endif
static void buscar(void) {
#if BLE_INVENTARIO
    hrs_reset();
#endif
#if BLE_MONITOR
    pagina_monitor=1;
    bateria_pendente=bateria_leu=bateria_atualizada=false;
#endif
    rx = 0;
    alvo_link=false;invalidar_material();
#if !BLE_INVENTARIO
    xble_reset();
    xiaomi_pendente=xiaomi_testado=xiaomi_desliga=false;
#endif
    desc_valid=gatt_iniciado=false; desc_status=desc_reason=0;
#if BLE_AUTONOMO
    repetir=false;
    scan_limpar(&scan, "");
    if (cred_ler(scan.mac, NULL) != CRED_GRAVADO) {
        automatico=false; pausa="CADASTRO INVALID";
        mudar(FALHA);
        return;
    }
    scan.tem_mac=true;
#else
    scan_limpar(&scan, BLE_TARGET_MAC);
#endif
    dump_ativo=false; dump_pos=0;
    inicio_dump=agora()-8000u;
    nova_busca = false;
    inv_limpar(&inv);
    memset(&bat_campo,0,sizeof bat_campo);
    bat_validada=bat_recebida=false;
    bat_status=bat_valor=0;
    bat_motivo="NAO CONSULTADA";
    print_ativo = false;
    consultando = selecionado = 0;
    motivo = NULL;
    codigo = 0;
    mudar(BUSCA);
    gap_set_scan_parameters(1, 0x0030, 0x0030);
    gap_set_scan_duplicate_filter(false);
    gap_start_scan();
}
static void encerrar(const char *erro, unsigned cod) {
#if BLE_INVENTARIO
    hrs_reset();
#endif
    invalidar_material();
    motivo = erro;
    codigo = cod;
    nova_busca = !erro;
    if (erro) printf("[ERRO] %s 0x%02X\n", erro, cod);
    if (link_id != HCI_CON_HANDLE_INVALID) {
        mudar(SAINDO);
#if !BLE_INVENTARIO
        xble_cancel();
#endif
        seg_cancelar(&seg);
        if (gap_disconnect(link_id)) mudar(FALHA);
    } else if (fase == CONEXAO) {
        mudar(CANCELANDO);
        if (gap_connect_cancel()) mudar(FALHA);
    } else if (nova_busca && pronto) buscar();
    else mudar(FALHA);
}

static void anuncio(const uint8_t *p, uint16_t n) {
    if (n<12 || (unsigned)gap_event_advertising_report_get_data_length(p)>n-12u) return;
    ++rx;
    bd_addr_t addr;
    gap_event_advertising_report_get_address(p, addr);
#if BLE_AUTONOMO
    if (!automatico || !scan.tem_mac || gap_event_advertising_report_get_address_type(p) != 0 ||
        memcmp(addr,scan.mac,6)) return;
#endif
    adv_data_t ad = adv_parse(gap_event_advertising_report_get_data(p),
                             gap_event_advertising_report_get_data_length(p));
#if BLE_AUTONOMO
    ad.name[0]=0; // O nome anunciado nao e usado nem enviado ao terminal.
#endif
    scan_observar(&scan, addr, gap_event_advertising_report_get_address_type(p),
                  gap_event_advertising_report_get_advertising_event_type(p),
                  &ad, (int8_t)gap_event_advertising_report_get_rssi(p), agora());
}
static void dump_tick(uint32_t t) {
    if (fase!=BUSCA) { dump_ativo=false; return; }
    if (!dump_ativo && t-inicio_dump>=8000u) {
        inicio_dump=t; ultimo_dump=t-100u; dump_pos=0; dump_ativo=true;
        printf("\n=== SCAN V18 RX=%lu DEV=%u DESCARTADOS=%lu ===\n",
               (unsigned long)rx,scan.total,(unsigned long)scan.descartados);
    }
    if (!dump_ativo || t-ultimo_dump<100u) return;
    ultimo_dump=t;
    if (dump_pos>=scan.total) { puts("=== FIM SCAN ==="); dump_ativo=false; return; }
    const alvo_t *a=&scan.lista[dump_pos];
    printf("[DEV %02u] ID=%02X%02X T=%u RSSI=%d %s FE95=%u FDAB=%u HR=%u MAC_ALVO=%u NOME=%.31s\n",
           ++dump_pos,(unsigned)a->addr[4],(unsigned)a->addr[5],(unsigned)a->tipo,
           a->rssi,scan_tipo(a,t),(unsigned)a->fe95,(unsigned)a->fdab,
           (unsigned)a->hrs,(unsigned)a->mac,a->nome[0]?a->nome:"(sem nome)");
}
static void conectar(bool automatica) {
    if (!scan.total) return;
    alvo_t *a = &scan.lista[scan.atual];
    if ((BLE_BOND_TEST || BLE_LINK_ONLY || scan.tem_mac) && !a->mac) {
        puts("[AUTH] SELECIONE MAC ALVO; CONEXAO BLOQUEADA");
        return;
    }
    if (!scan_conectavel(a,agora())) {
        printf("[BLE] Alvo %s: aguarde ADV_IND ou selecione outro.\n",scan_tipo(a,agora()));
        return;
    }
    invalidar_material();
    alvo_link=!BLE_INVENTARIO && a->mac;
#if BLE_MONITOR
#if !BLE_AUTONOMO
    if(!automatica){
        repeticoes=0;
        tipo_alvo=a->tipo;
    }
#endif
    repetir=false;
    printf("[ALVO] MODO=MONITOR MAC=OK ANUNCIO=CON IDADE_MS=%lu RSSI=%d SELECIONADO=SIM\n",
           (unsigned long)(agora()-a->visto_conectavel),(int)a->rssi);
#endif
    printf("[BLE] Conexao %s com ID=%02X%02X\n",automatica?"automatica":"manual",
           (unsigned)a->addr[4],(unsigned)a->addr[5]);
    gap_stop_scan();
    mudar(CONEXAO);
    /* ABBA, com um pedido manual por vez. Unidades HCI de 1,25 ms. */
    unsigned pos = tentativas % 4u;
    perfil_b = BLE_LINK_ONLY ? (pos==1u || pos==2u) : (BLE_INTERVAL_B != 0);
    medido=false;
    uint16_t imin=perfil_b?12u:24u,imax=perfil_b?12u:40u;
    printf("[LINK] TENTATIVA=%u PERFIL=%c PEDIDO_MS=%s ADV_IDADE_MS=%lu RSSI=%d\n",
            tentativas+1, perfil_b?'B':'A', perfil_b?"15":"30-50",
            (unsigned long)(agora()-a->visto_conectavel),(int)a->rssi);
    gap_set_connection_parameters(0x0060,0x0060,imin,imax,0,0x0190,0,0);
    uint8_t rc = gap_connect(a->addr, a->tipo);
    if (!rc) ++tentativas;
    if (rc) { motivo = "GAP CONNECT"; codigo = rc; mudar(FALHA); }
}

#if BLE_MONITOR
static void repetir_tick(void){
#if BLE_AUTONOMO
    if(!pronto || !automatico || link_id!=HCI_CON_HANDLE_INVALID)return;
    const uint32_t t=agora();
    if(fase==FALHA && repetir && t-inicio_retentativa>=atraso) buscar();
    if(fase!=BUSCA || !scan.tem_mac || !scan.total)return;
    const alvo_t *a=&scan.lista[scan.atual];
    if(a->mac && a->tipo==0 && scan_conectavel(a,t) &&
       t-a->visto_conectavel<=FRESCOR_AUTO_MS) conectar(true);
#else
    if(!repetir || !pronto)return;
    const uint32_t t=agora(), tempo=t-inicio_retentativa;
    if(fase==FALHA && tempo>=(1000u<<(repeticoes-1)))buscar();
    if(fase!=BUSCA)return;
    if(tempo>=JANELA_ADV_MS){
        repetir=false;
        puts("[MONITOR] SEM ANUNCIO RECENTE. AGUARDE MAC OK CON E USE B");
        return;
    }
    for(unsigned i=0;i<scan.total;i++){
        const alvo_t *a=&scan.lista[i];
        if(a->mac && a->tipo==tipo_alvo && scan_conectavel(a,t) &&
           t-a->visto_conectavel<=FRESCOR_AUTO_MS){
            scan.atual=i;
            conectar(true);
            break;
        }
    }
#endif
}
#endif

static void iniciar_gatt(void) {
    gatt_iniciado=true;
    mudar(SERVICOS);
    uint8_t rc=gatt_client_discover_primary_services(gatt_evento,link_id);
    if (rc) encerrar("INICIO GATT",rc);
}
static void sm_evento(uint8_t tipo,uint16_t canal,uint8_t *p,uint16_t n) {
    (void)canal;
    seg_evento(&seg,tipo,p,n);
}

static void hci_evento(uint8_t tipo, uint16_t canal, uint8_t *p, uint16_t n) {
    (void)canal; (void)n;
    if (tipo != HCI_EVENT_PACKET) return;
    switch (hci_event_packet_get_type(p)) {
    case BTSTACK_EVENT_STATE:
        if (!pronto && btstack_event_state_get_state(p) == HCI_STATE_WORKING) {
            pronto = true;
            puts("[BLE] HCI OK");
            buscar();
        }
        break;
    case GAP_EVENT_ADVERTISING_REPORT:
        if (fase == BUSCA) anuncio(p,n);
        break;
    case HCI_EVENT_META_GAP: {
        if (hci_event_gap_meta_get_subevent_code(p) != GAP_SUBEVENT_LE_CONNECTION_COMPLETE) break;
        uint8_t status = gap_subevent_le_connection_complete_get_status(p);
        if (status) {
            if(BLE_LINK_ONLY && fase==CONEXAO)
                printf("[LINK] RESULTADO=FALHA_HCI N=%u PERFIL=%c STATUS=%02X\n",tentativas,perfil_b?'B':'A',(unsigned)status);
#if BLE_MONITOR && !BLE_AUTONOMO
            tentar_3e(status);
#endif
            invalidar_material();alvo_link=false;
            printf("[HCI] CONNECT STATUS=%02X\n",(unsigned)status);
            if (fase == CANCELANDO && nova_busca) buscar();
            else if (fase == CANCELANDO) mudar(FALHA);
            else if (fase == CONEXAO) {
                motivo = "GAP STATUS"; codigo = status; mudar(FALHA);
            }
            break;
        }
        link_id = gap_subevent_le_connection_complete_get_connection_handle(p);
        if (fase != CONEXAO) {
            encerrar(motivo, codigo);
            break;
        }
#if BLE_AUTONOMO
        bd_addr_t remoto;
        if(n<14 || !alvo_link || !automatico || gap_subevent_le_connection_complete_get_peer_address_type(p)!=0) {
            encerrar("ALVO INVALIDO",0); break;
        }
        gap_subevent_le_connection_complete_get_peer_address(p,remoto);
        if(memcmp(remoto,scan.mac,6)) { encerrar("MAC DIVERGENTE",0); break; }
#endif
        link_inicio=agora();
        puts("[BLE] EVENTO HCI OK, ENLACE EM TESTE");
        seg_iniciar(&seg,link_id,false);
        mudar(ENLACE);
        printf("[LINK] OBSERVACAO %lu ms sem iniciar GATT ou SM\n",
               (unsigned long)BLE_LINK_PROBE_MS);
        break;
    }
    case HCI_EVENT_ENCRYPTION_CHANGE:
    case HCI_EVENT_ENCRYPTION_CHANGE_V2:
        if (n>=6 && hci_event_encryption_change_get_connection_handle(p)==link_id) {
#if BLE_MONITOR
            if(gatt_iniciado && (hci_event_encryption_change_get_status(p)!=0 ||
               !hci_event_encryption_change_get_encryption_enabled(p)))seg.estado=SEG_FALHA;
#endif
            printf("[HCI] ENCRYPTION status=%02X enabled=%u\n",
                (unsigned)hci_event_encryption_change_get_status(p),
                (unsigned)hci_event_encryption_change_get_encryption_enabled(p));
        }
        break;
    case HCI_EVENT_DISCONNECTION_COMPLETE:
        if (hci_event_disconnection_complete_get_connection_handle(p) != link_id) break;
#if BLE_INVENTARIO
        hrs_reset();
#endif
        desc_status=hci_event_disconnection_complete_get_status(p);
        desc_reason=hci_event_disconnection_complete_get_reason(p);
        desc_valid=true;
        if (BLE_LINK_ONLY && fase==ENLACE && !medido)
            printf("[LINK] RESULTADO=QUEDA N=%u PERFIL=%c MOTIVO=%02X DURACAO_MS=%lu\n",
                   tentativas,perfil_b?'B':'A',(unsigned)desc_reason,(unsigned long)(agora()-link_inicio));
        printf("[HCI] DISCONNECT status=%02X reason=%02X fase=%s DURACAO_MS=%lu GATT_INICIADO=%u\n",
               (unsigned)desc_status,(unsigned)desc_reason,rotulo(fase),
               (unsigned long)(agora()-link_inicio),(unsigned)gatt_iniciado);
#if BLE_MONITOR
        bateria_pendente=false;
#if !BLE_AUTONOMO
        if(!desc_status)tentar_3e(desc_reason);
#endif
#endif
        invalidar_material();alvo_link=false;
#if !BLE_INVENTARIO
        xiaomi_pendente=false;
        xble_link_lost();
#endif
        link_id = HCI_CON_HANDLE_INVALID;
        seg.handle=HCI_CON_HANDLE_INVALID;
        seg.permitido=false;
#if BLE_AUTONOMO
        print_ativo=false;
        if(!motivo) { motivo="LINK ENCERRADO"; codigo=desc_reason; }
        mudar(FALHA);
        break;
#else
        if (fase == INVENTARIO && !nova_busca) { puts("[BLE] LINK ENCERRADO; inventario preservado"); break; }
        if (fase == SERVICOS || fase == CAMPOS) { inv.parcial = true; inv.status_servicos=ATT_ERROR_HCI_DISCONNECT_RECEIVED; motivo = "LINK PERDIDO"; inventario_pronto(); break; }
        if (fase == BATERIA) { bat_motivo="LINK PERDIDO"; bat_validada=false; inventario_pronto(); break; }
        if (nova_busca) buscar();
        else {
            if (!motivo) {
                motivo = "LINK PERDIDO";
                codigo = hci_event_disconnection_complete_get_reason(p);
            }
            mudar(FALHA);
        }
        break;
#endif
    default: break;
    }
}

static void relatorio_iniciar(void) {
    print_pos = 0;
    ultimo_print = agora()-25;
    print_ativo = true;
}
static void relatorio_tick(void) {
    if (!print_ativo || agora()-ultimo_print < 25) return;
    ultimo_print = agora();
    unsigned pos = print_pos++;
    if (pos == 0) {
        printf("\n=== GATT %s === SERVICOS %u/%u CARACT %u/%u 180D=%s 2A37=%s STATUS=%02X\n",
               inv.parcial ? "PARCIAL" : "COMPLETO", inv.n_servicos, inv.total_servicos,
               inv.n_caract, inv.total_caract, inv.encontrou_hrs ? "SIM" : inv.parcial ? "?" : "NAO",
               inv.encontrou_hrm ? "SIM" : inv.parcial ? "?" : "NAO", (unsigned)inv.status_servicos);
    } else if (pos <= inv.n_servicos) inv_imprimir_servico(&inv, pos-1);
    else if (pos-inv.n_servicos <= inv.n_caract) inv_imprimir_caract(&inv, pos-1-inv.n_servicos);
    else if (pos-inv.n_servicos == inv.n_caract+1) {
        if (bat_validada) printf("[BATERIA] %u%% (UUID 2A19)\n",(unsigned)bat_valor);
        else printf("[BATERIA] %s status=%02X\n",bat_motivo,(unsigned)bat_status);
    } else {
        puts("=== FIM GATT ==="); print_ativo=false;
#if !BLE_INVENTARIO
        if(xiaomi_testado) {
            xble_report();
            uint8_t privada;
            if(xble_battery_private(&privada)&&bat_validada)
                printf("[BATERIA] GATT=%u%% PRIVADA=%u%% COMPARACAO=%s\n",(unsigned)bat_valor,
                       (unsigned)privada,privada==bat_valor?"IGUAL":"DIFERENTE");
        }
#endif
    }
}
static void inventario_pronto(void) {
    mudar(INVENTARIO);
    selecionado=0;
    relatorio_iniciar();
#if !BLE_INVENTARIO
    /* O alvo deve corresponder exatamente ao MAC fornecido pelo usuario.
       Nao escrever em outro dispositivo selecionado por engano. */
    xiaomi_pendente=!inv.parcial && link_id!=HCI_CON_HANDLE_INVALID &&
        alvo_link && !xiaomi_testado;
    if(!xiaomi_pendente && !xiaomi_testado) invalidar_material();
#endif
}
static void ler_bateria(void) {
    bat_validada=bat_recebida=false;
    bat_status=0;
    for (unsigned i=0;i<inv.n_caract;i++) {
        const caract_info_t *c=&inv.caract[i];
        if (c->gatt.uuid16 != 0x2a19 || inv.servicos[c->servico].gatt.uuid16 != 0x180f)
            continue;
        if (!(c->gatt.properties & ATT_PROPERTY_READ)) {
            bat_motivo="SEM READ";
            inventario_pronto();
            return;
        }
        bat_campo=c->gatt;
        mudar(BATERIA);
        uint8_t rc=gatt_client_read_value_of_characteristic(gatt_evento,link_id,&bat_campo);
        if (rc) {
            bat_status=rc;
            bat_motivo="ERRO INICIO";
            inventario_pronto();
        }
        return;
    }
    bat_motivo="SEM 2A19";
    inventario_pronto();
}
static void proximo_servico(void) {
    // Reiniciamos o tempo de cada consulta, e erros ficam no inventario.
    while (consultando < inv.n_servicos) {
        mudar(CAMPOS);
        uint8_t rc = gatt_client_discover_characteristics_for_service(
            gatt_evento, link_id, &inv.servicos[consultando].gatt);
        if (!rc) return;
        inv_encerrar_servico(&inv, consultando++, rc);
    }
    ler_bateria();
}
static void consulta_concluida(uint8_t status) {
    if (status==ATT_ERROR_HCI_DISCONNECT_RECEIVED) {
        inv.parcial=true; inv.status_servicos=status;
        bat_motivo="LINK PERDIDO";
        if (fase==BATERIA) { bat_status=status; bat_validada=false; }
        inventario_pronto();
        return;
    }
    if (fase == SERVICOS) {
        inv.status_servicos = status;
        if (status) inv.parcial = true;
        consultando=0;
        proximo_servico();
    } else if (fase == CAMPOS) {
        inv_encerrar_servico(&inv, consultando++, status);
        proximo_servico();
    } else if (fase == BATERIA) {
        bat_status=status;
        bat_validada=!status && bat_recebida;
        bat_motivo=status ? "ERRO ATT" : bat_recebida ? "OK" : "DADO INVALIDO";
        inventario_pronto();
    }
}
static void gatt_evento(uint8_t tipo, uint16_t canal, uint8_t *p, uint16_t n) {
    (void)canal; (void)n;
    if (tipo != HCI_EVENT_PACKET || link_id == HCI_CON_HANDLE_INVALID) return;
    switch (hci_event_packet_get_type(p)) {
    case GATT_EVENT_SERVICE_QUERY_RESULT:
        if (fase == SERVICOS && gatt_event_service_query_result_get_handle(p) == link_id) {
            gatt_client_service_t s;
            gatt_event_service_query_result_get_service(p, &s);
            inv_servico(&inv, &s);
        }
        break;
    case GATT_EVENT_CHARACTERISTIC_QUERY_RESULT:
        if (fase == CAMPOS && gatt_event_characteristic_query_result_get_handle(p) == link_id) {
            gatt_client_characteristic_t c;
            gatt_event_characteristic_query_result_get_characteristic(p, &c);
            inv_caracteristica(&inv, consultando, &c);
        }
        break;
    case GATT_EVENT_CHARACTERISTIC_VALUE_QUERY_RESULT:
        if (fase == BATERIA &&
            gatt_event_characteristic_value_query_result_get_handle(p) == link_id &&
            gatt_event_characteristic_value_query_result_get_value_handle(p) == bat_campo.value_handle) {
            bat_recebida=bateria_percentual(gatt_event_characteristic_value_query_result_get_value(p),
                    gatt_event_characteristic_value_query_result_get_value_length(p),&bat_valor);
        }
        break;
    case GATT_EVENT_QUERY_COMPLETE:
        if (gatt_event_query_complete_get_handle(p) == link_id)
            consulta_concluida(gatt_event_query_complete_get_att_status(p));
        break;
    default: break;
    }
}

void central_init(void) {
    mudar(INICIO);
    int rc = cyw43_arch_init();
    if (rc) { encerrar("ERRO CYW43", (unsigned)(-rc)); return; }
    inicializado = true;
    l2cap_init();
    sm_init();
    seg_init(&seg);
    sm_eventos.callback=sm_evento;
    sm_add_event_handler(&sm_eventos);
    // Servidor vazio para responder se o outro dispositivo iniciar consultas ATT.
    att_server_init(NULL, NULL, NULL);
    gatt_client_init();
    eventos.callback = hci_evento;
    hci_add_event_handler(&eventos);
    rc = hci_power_control(HCI_POWER_ON);
    if (rc) encerrar("ERRO HCI", (unsigned)rc);
}

void central_tick(tecla_t tecla) {
    if (inicializado) cyw43_arch_poll();
#if BLE_INVENTARIO
    hrs_tick(agora());
#endif
#if BLE_MONITOR
    if(gatt_iniciado && seg.estado==SEG_FALHA && link_id!=HCI_CON_HANDLE_INVALID &&
       fase!=SAINDO && fase!=FALHA) {
        encerrar("SEGURANCA BLE",seg.status);
        return;
    }
#endif
#if BLE_AUTONOMO
    if (tecla==REINICIAR && pronto) {
        tecla=NENHUMA;
        if (!automatico && fase==FALHA && link_id==HCI_CON_HANDLE_INVALID) {
            automatico=true; repeticoes=0; pausa="PAUSADO";
            puts("[AUTO] RETOMAR");
            buscar();
            return;
        }
        if (automatico) {
            automatico=false; pausa="PAUSADO"; repetir=false;
            puts("[AUTO] PAUSA");
            if (fase==BUSCA) gap_stop_scan();
            if (fase!=CANCELANDO && fase!=SAINDO &&
                !(fase==INVENTARIO && xiaomi_testado && xble_monitor_stop())) {
                encerrar("PAUSADO",0); return;
            }
        }
    }
    if(fase==INVENTARIO && !xiaomi_testado && !xiaomi_pendente) {
        encerrar("GATT PARCIAL",0); return;
    }
    if (fase==INVENTARIO && xiaomi_pendente) {
        if (sorteio==PRONTO) {
            if (!automatico || !alvo_link || seg.estado!=SEG_OK || link_id==HCI_CON_HANDLE_INVALID ||
                seg.handle!=link_id || !gap_secure_connection(link_id) || gap_encryption_key_size(link_id)!=16 ||
                !xble_material_local(scan.mac,nonce)) {
                automatico=false; pausa="REVEJA CADASTRO";
                encerrar("SESSAO INVALIDA",0); return;
            }
            xauth_zero(nonce, sizeof nonce); sorteio=LIVRE;
            xiaomi_pendente=false; xiaomi_testado=true;
            bateria_consulta=agora();
            puts("[AUTO] INICIANDO SESSAO LOCAL");
            xble_start(link_id,&inv);
        } else if(agora()-ultima_mudanca>=5000u) {
            encerrar("TEMPO ALEATORIO",0); return;
        }
    }
#elif !BLE_INVENTARIO
    /* Nunca receber segredo durante scan ou antes de enlace estavel.
       Durante GATT o PowerShell responde ao pedido USB; não atrasa o inventario. */
    bool pode_usb=janela_usb && alvo_link && link_id!=HCI_CON_HANDLE_INVALID &&
        (fase==SEGURANCA||fase==SERVICOS||fase==CAMPOS||fase==BATERIA||
         (fase==INVENTARIO&&xiaomi_pendente));
    xble_usb_tick(pode_usb && !xble_key_ready());
    if(fase==FALHA) invalidar_material();
    if(pode_usb && xble_key_ready()) {
        fechar_janela_usb(false);
    } else if(pode_usb && agora()-ultimo_pedido_usb>=500u) {
        ultimo_pedido_usb=agora();
        puts("[AUTH] SOLICITA MATERIAL USB V17");
    }
    if (fase==INVENTARIO && xiaomi_pendente &&
        (xble_key_ready() || !janela_usb || agora()-ultima_mudanca>=2500u)) {
#if BLE_MONITOR
        if(!xble_key_ready()) {
            xiaomi_pendente=false;
            encerrar("SEM CHAVE USB",0);
            return;
        }
#endif
        if(!xble_key_ready()) puts("[AUTH] SEM MATERIAL USB; MODO TRANSPORTE");
        else puts("[AUTH] MATERIAL PRESENTE ANTES DO START");
        fechar_janela_usb(false);
        xiaomi_pendente=false;xiaomi_testado=true;
#if BLE_MONITOR
        bateria_consulta=agora();
#endif
        xble_start(link_id,&inv);
    }
#endif
#if BLE_MONITOR
    if(tecla==REINICIAR)repetir=false;
    if(fase==INVENTARIO && xiaomi_testado && xble_health_snapshot(NULL,NULL,NULL)){
        if(tecla==REINICIAR && xble_monitor_stop())tecla=NENHUMA;
        if(tecla==PROXIMO || tecla==CONECTAR){
            pagina_monitor=tecla==CONECTAR ? pagina_monitor%3u+1u : (pagina_monitor+1u)%3u+1u;
            printf("[MONITOR] TELA=%u\n",(unsigned)pagina_monitor);
            tecla=NENHUMA;
        }
    }
#endif
#if !BLE_INVENTARIO
    xble_tick();
#if BLE_AUTONOMO
    unsigned amostras=0;
    if (repeticoes && xble_health_snapshot(NULL,&amostras,NULL) && amostras) repeticoes=0;
    if (fase==INVENTARIO && xiaomi_testado && xble_rejeitado()) {
        automatico=false; pausa="AUTH RECUSADA";
    }
#endif
#if BLE_MONITOR
    atualizar_bateria();
#endif
    /* Sonda de prova concluida: preservar somente resultado, nao sessao. */
    if(fase==INVENTARIO && xiaomi_testado && !xiaomi_desliga &&
       link_id!=HCI_CON_HANDLE_INVALID &&
       (xble_state()==XBLE_OK || xble_state()==XBLE_FAIL)) {
        xiaomi_desliga=true;
        uint8_t privada;
        if(xble_battery_private(&privada)&&bat_validada) {
            printf("[BATERIA] %sGATT=%u%% PRIVADA=%u%% COMPARACAO=%s\n",BLE_MONITOR?"INICIO ":"",
                   (unsigned)bat_valor,(unsigned)privada,privada==bat_valor?"IGUAL":"DIFERENTE");
        }
#if BLE_AUTONOMO
        mudar(SAINDO);
#endif
        uint8_t rc=gap_disconnect(link_id);
        printf("[XIAOMI] ENCERRAR SONDA STATUS=%02X\n",(unsigned)rc);
    }
#endif
    if (tecla == REINICIAR && pronto && fase != SAINDO && fase != CANCELANDO) {
        if (fase == BUSCA) gap_stop_scan();
        encerrar(NULL, 0);
    } else if (fase == BUSCA) {
#if BLE_MONITOR
#if BLE_AUTONOMO
        tecla=NENHUMA;
#else
        if(tecla==PROXIMO || tecla==CONECTAR)repetir=false;
#endif
#endif
        if (tecla == PROXIMO) scan_proximo(&scan);
        if (tecla == CONECTAR) conectar(false);
    } else if (fase == SEGURANCA) {
        if (tecla==CONECTAR) seg_confirmar(&seg);
    } else if (fase == INVENTARIO || fase == FALHA) {
        if (tecla == PROXIMO && inv.n_servicos) selecionado=(selecionado+1)%inv.n_servicos;
        if (tecla == CONECTAR && gatt_iniciado) {
#if BLE_INVENTARIO
            /* A primeira ação B seleciona o dispositivo. Só aceitar um novo
               toque depois da listagem completa, na presença de HRS Notify. */
            if (fase==INVENTARIO && link_id!=HCI_CON_HANDLE_INVALID && hrs_disponivel(&inv)) {
                if (!print_ativo) hrs_assinar(link_id,&inv,agora());
            } else
#endif
            relatorio_iniciar();
        }
        if (tecla == CONECTAR && !gatt_iniciado && desc_valid)
            printf("[HCI] DISCONNECT status=%02X reason=%02X (REPETICAO)\n",
                   (unsigned)desc_status,(unsigned)desc_reason);
    }
    if (fase==ENLACE && link_id!=HCI_CON_HANDLE_INVALID &&
        (uint32_t)(agora()-link_inicio)>=BLE_LINK_PROBE_MS) {
        if (BLE_LINK_ONLY) {
            medido=true;
            printf("[LINK] RESULTADO=ESTAVEL N=%u PERFIL=%c DURACAO_MS=%lu FIM_LOCAL=SIM\n",
                   tentativas,perfil_b?'B':'A',(unsigned long)(agora()-link_inicio));
            encerrar(NULL,0);
            return;
        }
        printf("[LINK] ESTAVEL %lu ms; iniciando proxima etapa\n",
               (unsigned long)(agora()-link_inicio));
#if !BLE_AUTONOMO && !BLE_INVENTARIO
        if (!BLE_PAIR_TEST) abrir_janela_usb();
#endif
        if (BLE_PAIR_TEST) {
            mudar(SEGURANCA);
            seg_iniciar(&seg,link_id,true);
        } else iniciar_gatt();
    }
    if (fase==SEGURANCA && seg.estado==SEG_OK) {
        if (BLE_BOND_TEST) puts("[LINK] BLE SEGURO OK. VINCULO XIAOMI A VERIFICAR");
        else puts("[LINK] BLE TEMPORARIO OK");
#if BLE_AUTONOMO
        if (sorteio!=LIVRE || !alvo_link || !automatico || seg.handle!=link_id ||
            !gap_secure_connection(link_id) || gap_encryption_key_size(link_id)!=16) {
            encerrar("SEGURANCA BLE",0); return;
        }
        sorteio=PENDENTE;
        btstack_crypto_random_generate(&pedido,nonce,sizeof nonce,aleatorio_pronto,NULL);
#elif !BLE_INVENTARIO
        abrir_janela_usb();
#endif
        iniciar_gatt();
    }
    else if (fase==SEGURANCA && seg.estado==SEG_FALHA) encerrar("FALHA SM",seg.status);
#if BLE_MONITOR
    repetir_tick();
#endif
    relatorio_tick();
    uint32_t t = agora();
    dump_tick(t);
    uint32_t tempo = t - ultima_mudanca;
    if (fase == INICIO && tempo > 15000u) encerrar("TEMPO HCI", 0);
    if (fase==SEGURANCA && tempo>25000u) encerrar("TEMPO SM",0);
    else if (fase >= CONEXAO && fase <= BATERIA && fase!=SEGURANCA && tempo > 15000u) {
        static const char *const timeout[] = {"TEMPO CONEXAO","TEMPO SM","TEMPO SERVICOS","TEMPO CAMPOS","TEMPO BATERIA"};
        if (fase >= SERVICOS) { if (fase == BATERIA) bat_motivo="TEMPO BATERIA"; else inv.parcial=true; relatorio_iniciar(); }
        encerrar(timeout[fase-CONEXAO], 0);
    } else if ((fase == CANCELANDO || fase == SAINDO) && tempo > 8000u) {
        motivo = "REINICIE PLACA"; codigo = 0; pronto = false; mudar(FALHA);
    }
    if (t - ultimo_log >= 2500u) {
        ultimo_log = t;
        if (fase == BUSCA) {
            /* Estado do alvo separado do cursor manual. Nenhum MAC no resumo. */
            const char *modo = BLE_INVENTARIO ? "INVENTARIO" : BLE_MONITOR ? "MONITOR" : BLE_LINK_ONLY ? "ENLACE" :
                BLE_BOND_TEST ? (BLE_STATE_PROBE ? "VINCULO" : "VINCULO_SAUDE") :
                BLE_STATE_PROBE ? "CONTROLE" : "SAUDE";
            unsigned encontrados = 0;
            for (unsigned i = 0; i < scan.total; ++i) {
                const alvo_t *a = &scan.lista[i];
                if (!a->mac) continue;
                ++encontrados;
                printf("[ALVO] MODO=%s MAC=OK ANUNCIO=%s IDADE_MS=%lu RSSI=%d SELECIONADO=%s\n",
                       modo, scan_tipo(a, t), (unsigned long)(t - a->visto),
                       (int)a->rssi, i == scan.atual ? "SIM" : "NAO");
            }
            if (!encontrados)
                printf("[ALVO] MODO=%s MAC=%s RX=%lu\n", modo,
                       scan.tem_mac ? "NAO_VISTO" : "NAO_CONFIGURADO", (unsigned long)rx);
        }
        printf("[V18 %s] %s %s RX=%lu dispositivos=%u", BLE_SMP ? "SMP" : "DIAG",
               pronto ? "HCI OK" : "HCI --", rotulo(fase), (unsigned long)rx, scan.total);
        if (fase == BUSCA && scan.total) {
            alvo_t *a = &scan.lista[scan.atual];
            printf(" #%u %.31s ID=%02X%02X RSSI=%d 180D=%s", scan.atual+1, a->nome,
                   (unsigned)a->addr[4], (unsigned)a->addr[5], a->rssi, a->hrs ? "sim" : "?");
        } else if (fase == FALHA && motivo) printf(" %s 0x%02X", motivo, codigo);
        else if (fase == INVENTARIO) printf(" S=%u C=%u 180D=%s",
                                               inv.total_servicos, inv.total_caract,
                                               inv.encontrou_hrs ? "SIM" : "?");
#if !BLE_INVENTARIO
        if(fase==INVENTARIO && xiaomi_testado) printf(" %s",xble_label());
#endif
        puts("");
    }
}

void central_tela(tela_t *t) {
    memset(t, 0, sizeof *t);
    #define LIN(i, ...) ((void)snprintf(t->lin[i], sizeof t->lin[i], __VA_ARGS__))
    LIN(0, "V18 %s HCI %s", BLE_SMP ? "SMP" : "DIAG", pronto ? "OK" : "--");
    LIN(1, "%s", rotulo(fase));
#if BLE_MONITOR
    if(fase==INVENTARIO && xiaomi_testado && xble_monitor_view(&t->monitor,pagina_monitor)){
        if(bateria_atualizada)t->monitor.bat=bateria_monitor;
        return;
    }
#if BLE_AUTONOMO
    if (fase==FALHA && pronto && !automatico) {
        LIN(2,"%s",pausa);
        LIN(5,"JOY RETOMA");
        LIN(7,"A NO BOOT: USB");
        return;
    }
    if (fase==BUSCA || (fase==FALHA && repetir)) {
        LIN(1,"AUTO BUSCA");
        LIN(2,"SMART BAND 9");
        LIN(3,"ID %02X%02X",scan.mac[4],scan.mac[5]);
        if (fase==FALHA) {
            LIN(4,"%.16s",motivo?motivo:"AGUARDE");
            uint32_t d=agora()-inicio_retentativa;
            LIN(5,"REPETE EM %lus",(unsigned long)(d<atraso ? (atraso-d+999)/1000 : 0));
            if(desc_valid) LIN(6,"HCI %02X",desc_reason);
        } else LIN(5,"%s",scan.total?"AGUARDA ADV CON":"AGUARDA SINAL");
        LIN(7,"JOY PAUSA"); return;
    }
#else
    if(repetir && (fase==FALHA || fase==BUSCA)){
        LIN(1,"MONITOR AUTO");
        LIN(3,"HCI 3E  %u/%u",repeticoes,MAX_REPETICOES);
        LIN(5,"%s",fase==BUSCA?"BUSCANDO ALVO":"AGUARDE");
        LIN(7,"JOY CANCELA");
        return;
    }
#endif
#elif !BLE_INVENTARIO
    xstats_t stats;unsigned amostras;bool ativo;
    if(fase==INVENTARIO&&xiaomi_testado&&xble_health_snapshot(&stats,&amostras,&ativo)){
        LIN(1,"XIAOMI BAND 9");
        LIN(2,"%s",ativo?(amostras?"ULTIMO DADO RX":"AGUARDA DADOS"):link_id!=HCI_CON_HANDLE_INVALID?"ENCERRANDO":amostras?"ULTIMA AMOSTRA":"SEM AMOSTRAS");
        LIN(3,"BPM: --");
        if(stats.present&XSTAT_HEART)LIN(3,"BPM: %lu",(unsigned long)stats.heart_rate);
        LIN(4,"PASSOS: --");
        if(stats.present&XSTAT_STEPS)LIN(4,"PASS:%lu",(unsigned long)stats.steps);
        LIN(5,"CALORIAS: --");
        if(stats.present&XSTAT_CALORIES)LIN(5,"CAL:%lu",(unsigned long)stats.calories);
        uint8_t privada;
        if(xble_battery_private(&privada))LIN(6,"BATERIA %u%%",(unsigned)privada);
        LIN(7,"AMOSTRAS %u",amostras);
        return;
    }
#endif
#if BLE_INVENTARIO
    if(fase==INVENTARIO && hrs_tela(t,agora())) {
        if(bat_validada) LIN(6,"BAT INICIAL %u%%",(unsigned)bat_valor);
        return;
    }
#endif
    if (fase == BUSCA) {
        if(BLE_INVENTARIO) LIN(1,"INVENTARIO BLE");
        else if(BLE_MONITOR) LIN(1,"MONITOR BLE");
        else if(BLE_BOND_TEST) LIN(1,"%s",BLE_STATE_PROBE?"VINCULO CTRL":"VINCULO SAUDE");
        if(BLE_LINK_ONLY) LIN(1,"ENLACE ABBA");
        LIN(2, "RX %lu", (unsigned long)rx);
        if (scan.total) {
            const alvo_t *a = &scan.lista[scan.atual];
            LIN(3, "%u/%u %d dBm", scan.atual+1, scan.total, a->rssi);
            LIN(4, "%.16s", a->nome[0] ? a->nome : "SEM NOME");
            LIN(5, "MAC %02X%02X%02X%02X%02X%02X", (unsigned)a->addr[0],(unsigned)a->addr[1],
                (unsigned)a->addr[2],(unsigned)a->addr[3],(unsigned)a->addr[4],(unsigned)a->addr[5]);
            const char *indicio=a->mac?"MAC OK":a->fe95&&a->fdab?"FE95 FDAB":
                a->fe95?"FE95":a->fdab?"FDAB":a->hrs?"180D":a->band?"NOME":"SEM UUID";
            LIN(6, "%s %s",indicio,scan_tipo(a,agora()));
        } else {
            LIN(4, "SEM ANUNCIOS");
        }
    } else if (fase==ENLACE) {
        LIN(2,"SEM GATT LOCAL");
        if (BLE_LINK_ONLY) LIN(2,"TESTE %u %c",tentativas,perfil_b?'B':'A');
        LIN(3,"TEMPO %lu ms",(unsigned long)(agora()-link_inicio));
        LIN(5,"ALVO %lu ms",(unsigned long)BLE_LINK_PROBE_MS);
        LIN(6,"AGUARDE");
    } else if (fase==SEGURANCA) {
        LIN(2,"%s",BLE_BOND_TEST?"SC VINCULO":"SC SEM BOND");
        LIN(3,"%s",seg_rotulo(seg.estado));
        LIN(4,"VEJA A PULSEIRA");
        LIN(5,"JUST WORKS");
        LIN(6,"SEM MITM");
    } else if (fase == FALHA) {
        LIN(3, "%.16s", motivo ? motivo : "ERRO");
        if (codigo) LIN(4, "COD 0x%02X", codigo);
        if (desc_valid) LIN(6,"HCI DESC %02X",(unsigned)desc_reason);
    } else if (fase == INVENTARIO) {
        LIN(1, "%s", inv.parcial ? "GATT PARCIAL" : inv.n_servicos ? "GATT OK" : "GATT VAZIO");
        LIN(2, "S %u C %u HR %s", inv.total_servicos, inv.total_caract,
            inv.encontrou_hrs ? "S" : inv.parcial ? "?" : "N");
        if (inv.n_servicos) {
            const servico_info_t *v = &inv.servicos[selecionado];
            char hex[33];
            inv_uuid_hex(v->gatt.uuid128, hex);
            LIN(3, "S %u/%u C %u", selecionado+1, inv.n_servicos, v->n_caracteristicas);
            LIN(4, "%.16s", hex);
            LIN(5, "%.16s", hex+16);
        } else LIN(4, "SEM SERVICOS");
#if !BLE_INVENTARIO
#if BLE_AUTONOMO
        if (xiaomi_pendente) LIN(3,"SESSAO LOCAL");
#else
        if(xiaomi_pendente && janela_usb) {
            LIN(3,"AGUARDA USB");
            LIN(4,"CHAVE LOCAL");
        }
#endif
        if(xiaomi_testado) {
            LIN(3,"%s",xble_label());
            uint8_t privada;
            if(xble_battery_private(&privada)) LIN(4,"BAT PRIV %u%%",(unsigned)privada);
            else LIN(4,"%s",xble_proof_ok()?"HMAC OK":"LOGIN PENDENTE");
            LIN(5,"%s",link_id==HCI_CON_HANDLE_INVALID?"LINK ENCERRADO":"LINK ATIVO");
        } else if(!BLE_INVENTARIO && !xiaomi_pendente && inv.n_servicos && scan.total && !scan.lista[scan.atual].mac) {
            LIN(5,"FE95 REQUER MAC");
        }
#endif
        if (!inv.n_servicos && desc_valid) LIN(6,"HCI DESC %02X",(unsigned)desc_reason);
        else if (bat_validada) LIN(6, "BATERIA %u%%",(unsigned)bat_valor);
        else if (bat_status) LIN(6,"BAT ERRO %02X",(unsigned)bat_status);
        else LIN(6,"BAT %.12s",bat_motivo);
    } else if (scan.total) {
        LIN(2, "%.16s", scan.lista[scan.atual].nome[0] ? scan.lista[scan.atual].nome : "SEM NOME");
        LIN(4, "S %u C %u", inv.total_servicos, inv.total_caract);
    }
#if BLE_AUTONOMO
    if (fase==SEGURANCA && seg.estado==SEG_CONFIRME) LIN(7,"B OK JOY PAUSA");
    else LIN(7,"%s",pronto ? "JOY PAUSA" : fase==FALHA?"REINICIE PLACA":"AGUARDE");
#else
    if (fase==SEGURANCA) LIN(7,"%s",seg.estado==SEG_CONFIRME?"B OK JOY CANCELA":"JOY CANCELA");
    else if (fase == BUSCA && scan.total)
        LIN(7,"%s",scan_conectavel(&scan.lista[scan.atual],agora())?"A PROX B CONECT":"A PROX JOY BUSCA");
#if BLE_INVENTARIO
    else if(fase==INVENTARIO && link_id!=HCI_CON_HANDLE_INVALID && hrs_disponivel(&inv))
        LIN(7,"%s",print_ativo?"LENDO GATT":"B LER BPM");
#endif
    else if(fase==INVENTARIO) LIN(7,"B USB JOY BUSCA");
    else LIN(7, "%s", pronto ? "JOY NOVA BUSCA" : fase == FALHA ? "REINICIE PLACA" : "AGUARDE");
#endif
    #undef LIN
}
