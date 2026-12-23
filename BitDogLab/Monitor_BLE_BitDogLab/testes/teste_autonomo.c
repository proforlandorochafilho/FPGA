/* Integra central, SMP, GATT, protocolo, monitor e OLED. Sem radio nem USB.
 * Os valores deste teste sao ficticios. Cada reativacao tem de fazer um
 * novo pedido assincrono ao gerador do BTstack. Apenas o duble repete o
 * mesmo vetor de teste para reutilizar as respostas antigas do simulador. */
#include "duble_enlace/monitor_simulado.h"
#include "btstack_crypto.h"
#include "credencial.h"

#if !BLE_AUTONOMO || !BLE_MONITOR || defined(BLE_TARGET_MAC)
#error "O teste precisa do monitor autonomo sem MAC compilado."
#endif

static void (*finalizar_rng)(void *);
static void *arg_rng;
static uint8_t *saida_rng;
static bool chave_incorreta;
static unsigned nonces, acessos_chave, acessos_mac;

cred_estado_t cred_ler(uint8_t *mac,uint8_t *chave) {
    if(mac) {
        memcpy(mac,alvo,sizeof alvo);
        ++acessos_mac;
    }
    if(chave) {
        /* Proibido ler a chave no boot ou com enlace ainda nao protegido. */
        assert(autorizado && sc && tamanho==16 && consulta);
        for(unsigned i=0;i<16;i++) chave[i]=(uint8_t)i;
        if(chave_incorreta) chave[0]=42;
        ++acessos_chave;
    }
    return CRED_GRAVADO;
}

void btstack_crypto_random_generate(btstack_crypto_random_t *request,
    uint8_t *buffer,uint16_t size,void (*callback)(void *),void *arg) {
    assert(request && buffer && size==16 && callback && !finalizar_rng);
    assert(autorizado && sc && tamanho==16);
    saida_rng=buffer;
    finalizar_rng=callback;
    arg_rng=arg;
    ++nonces;
}

static void entregar_nonce(void) {
    assert(finalizar_rng);
    for(unsigned i=0;i<16;i++) saida_rng[i]=(uint8_t)(16+i);
    void (*pronto)(void *)=finalizar_rng;
    finalizar_rng=NULL;
    pronto(arg_rng);
}

static void anuncio_certo(void) {
    const unsigned antes=conexoes;
    assert(busca);
    ADV(0,0xa5);
    central_tick(NENHUMA);
    assert(!busca && conexoes==antes+1);
}

static void verificar_filtro(void) {
    assert(busca && !conexoes && !acessos_chave && acessos_mac);
    ADV(0,0x55);                         /* MAC de outra pulseira */
    ADV(1,0xa5);                         /* tipo aleatorio */
    EVENTO(hci,GAP_EVENT_ADVERTISING_REPORT,0,0,0,0xa5,0x42,3,4,5,9,201,4,3,3,0x95,0xfe);
    central_tick(NENHUMA);               /* mesmo sufixo, MAC diferente */
    assert(busca && !conexoes);
    EVENTO(hci,GAP_EVENT_ADVERTISING_REPORT,0,3,0,0xa5,0x42,3,4,5,6,201,4,3,3,0x95,0xfe);
    central_tick(NENHUMA);               /* ADV_NONCONN_IND */
    assert(busca && !conexoes);
    ADV(0,0xa5);relogio+=701;central_tick(NENHUMA);
    assert(busca && !conexoes && !acessos_chave);
    anuncio_certo();
    puts("OK - boot sem USB, MAC completo da Flash, tipo publico e ADV_IND recente");
}

static void aguardar_reconexao(uint32_t espera_ms) {
    const unsigned antes=conexoes;
    autorizado=false;sc=false;tamanho=0;consulta=NULL;
    relogio+=espera_ms-1;central_tick(NENHUMA);
    assert(!busca && conexoes==antes && !xble_key_ready());
    relogio++;central_tick(NENHUMA);
    assert(busca && conexoes==antes);
    ADV(0,0x21);central_tick(NENHUMA);
    assert(busca && conexoes==antes);
    anuncio_certo();
}

static void iniciar_sessao(bool primeiro_vinculo) {
    const unsigned aceitos=aceites, anterior=pedidos, antes=acessos_chave, gerados=nonces;
    tx_n=0;consulta=NULL;
    CONEXAO(0);
    relogio+=4999;central_tick(NENHUMA);
    assert(pedidos==anterior && !consulta && acessos_chave==antes);
    relogio++;central_tick(NENHUMA);
    assert(pedidos==anterior+1 && !consulta && nonces==gerados);
    if(primeiro_vinculo) {
        JUST_WORKS(1);
        relogio+=2000;central_tick(NENHUMA);
        assert(aceites==aceitos && !consulta && acessos_chave==antes);
        central_tick(CONECTAR);
        assert(aceites==aceitos+1 && !consulta);
    }
    sc=true;tamanho=16;autorizado=true;
    if(primeiro_vinculo) { PAREADO(0); }
    else { REATIVADO(0); }
    central_tick(NENHUMA);
    assert(consulta && acessos_chave==antes);
    /* Simular ambas as ordens de chegada: RNG antes ou depois do GATT. */
    assert(nonces==gerados+1 && finalizar_rng);
    if(primeiro_vinculo) {
        entregar_nonce();central_tick(NENHUMA);
        assert(acessos_chave==antes && !xble_key_ready());
    }
    inventario_simulado();
    central_tick(NENHUMA);
    if(!primeiro_vinculo) entregar_nonce();
    central_tick(NENHUMA);
    assert(acessos_chave==antes+1);
    if (chave_incorreta) ate_verificacao();
    else autenticar_monitor();
}

static void testar_amostras(void) {
    receber(5,passos);drenar();
    receber(6,regular);drenar();
    const visor_t v=tela();
    assert(v.ativo && v.amostras==2 && v.bpm==76 && v.passos==2345);
    assert(v.bat==100 && v.calorias==182 && v.horas==2);
    central_tick(CONECTAR);assert(tela().pagina==2);
    central_tick(CONECTAR);assert(tela().pagina==3);
    central_tick(PROXIMO);assert(tela().pagina==2);
    central_tick(PROXIMO);assert(tela().pagina==1);
}

static void parar_monitor(void) {
    const unsigned antes=conexoes;
    central_tick(REINICIAR);drenar();assert(tela().parando);
    receber(7,"01020d0204ef928a8c");drenar();
    assert(desligamentos==1 && xble_state()==XBLE_OK);
    QUEDA(0x16);
    sc=false;tamanho=0;autorizado=false;consulta=NULL;
    relogio+=30000;central_tick(NENHUMA);
    ADV(0,0xa5);central_tick(NENHUMA);
    assert(!busca && conexoes==antes && !tela().ativo && !xble_key_ready());
    central_tick(REINICIAR);central_tick(NENHUMA);
    anuncio_certo();
}

static void verificar_callback_tardio(void) {
    const unsigned antes=acessos_chave;
    CONEXAO(0);relogio+=5000;central_tick(NENHUMA);
    sc=true;tamanho=16;autorizado=true;
    REATIVADO(0);central_tick(NENHUMA);
    assert(consulta && finalizar_rng && acessos_chave==antes);
    QUEDA(8);
    sc=autorizado=false;tamanho=0;consulta=NULL;
    entregar_nonce();central_tick(NENHUMA);
    assert(!xble_key_ready() && acessos_chave==antes);
    for(unsigned i=0;i<16;i++)assert(!saida_rng[i]);
    aguardar_reconexao(2000);
    iniciar_sessao(false);
    testar_amostras();
    assert(acessos_chave==antes+1 && nonces==4);
}

int main(void) {
    relogio=UINT32_MAX-1000u;
    central_init();assert(configurado==15);
    EVENTO(hci,BTSTACK_EVENT_STATE,0,HCI_STATE_WORKING);
    central_tick(NENHUMA);
    verificar_filtro();
    CONEXAO(0x3e);
    aguardar_reconexao(1000);
    assert(conexoes==2 && !pedidos && !acessos_chave && !nonces);
    CONEXAO(0);relogio+=380;QUEDA(0x3e);
    aguardar_reconexao(2000);
    const uint32_t esperas[]={4000,8000,16000,30000,30000};
    for(unsigned i=0;i<sizeof esperas/sizeof esperas[0];i++) {
        CONEXAO(0x3e);aguardar_reconexao(esperas[i]);
    }
    assert(!pedidos && !acessos_chave && !nonces);
    puts("OK - falhas HCI 3E, espera de 1/2/4/8/16/30 s, limite de 30 s e novo anuncio");

    iniciar_sessao(false);
    testar_amostras();
    assert(!aceites && !recusas && !xble_key_ready());
    puts("OK - reativacao SC, nonce assincrono, autenticacao, amostras e telas A/B");
    QUEDA(8);
    aguardar_reconexao(1000);
    iniciar_sessao(true);
    testar_amostras();
    assert(acessos_chave==2 && nonces==2 && aceites==1);
    puts("OK - perda durante coleta, reconexao, nova sessao e Just Works somente com B");
    parar_monitor();
    puts("OK - JOY envia STOP, pausa reconexao e novo JOY retoma a busca");
    CONEXAO_PEER(0,0,0x55);
    relogio+=5000;central_tick(NENHUMA);
    assert(desligamentos==2 && pedidos==2 && !consulta && acessos_chave==2);
    puts("OK - endereco HCI divergente recusado antes de SMP, GATT e leitura da chave");
    QUEDA(0x16);aguardar_reconexao(1000);
    verificar_callback_tardio();
    puts("OK - descarte do nonce tardio apos queda e retomada com nova sessao");
    relogio+=10000; central_tick(NENHUMA);
    assert(!tela().bpm && tela().atrasado);
    relogio+=50000; drenar(); assert(tela().parando);
    relogio+=5001; drenar(); assert(xble_state()==XBLE_OK);
    QUEDA(0x16); aguardar_reconexao(1000);
    puts("OK - sem dados, oculta pulso aos 10 s, pede STOP aos 60 s e reinicia automaticamente");
    chave_incorreta=true;
    iniciar_sessao(false);
    assert(xble_state()==XBLE_FAIL && !xble_proof_ok() && !xble_key_ready());
    QUEDA(0x16); relogio+=60000; central_tick(NENHUMA);
    tela_t painel;
    central_tela(&painel);
    assert(!busca && !strcmp(painel.lin[2],"AUTH RECUSADA"));
    puts("OK - credencial sintetica incorreta suspende reconexao ate acao local");
    return 0;
}
