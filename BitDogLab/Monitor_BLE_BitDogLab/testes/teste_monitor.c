#include "duble_enlace/monitor_simulado.h"

static void escolher(void){
    assert(busca);
    ADV(0,0xa5); central_tick(CONECTAR); assert(!busca);
}
static void testar_retentativas(void){
    relogio=UINT32_MAX-1000u;
    escolher();assert(conexoes==1);
    for(unsigned i=0;i<3;i++){
        if(i==1){CONEXAO(0x3e);}else{CONEXAO(0);relogio+=384u;QUEDA(0x3e);}
        relogio+=(1000u<<i)-1u;central_tick(NENHUMA);assert(!busca);
        relogio++;central_tick(NENHUMA);assert(busca);
        ADV(0,0x55);ADV(1,0xa5);central_tick(NENHUMA);assert(busca); /* outro ou tipo errado */
        ADV(0,0xa5);relogio+=701;central_tick(NENHUMA);assert(busca); /* antigo */
        ADV(0,0xa5);central_tick(NENHUMA);assert(!busca && conexoes==i+2);
    }
    CONEXAO(0x3e);relogio+=30000;central_tick(NENHUMA);assert(!busca && conexoes==4);
    central_tick(REINICIAR);escolher();CONEXAO(0x3e);
    central_tick(REINICIAR);relogio+=2000;ADV(0,0xa5);central_tick(NENHUMA);
    assert(busca && conexoes==5); /* JOY cancela a retentativa */
    escolher();CONEXAO(0x3e);relogio+=1000;central_tick(NENHUMA);assert(busca);
    relogio+=20000;ADV(0,0xa5);central_tick(NENHUMA);assert(busca && conexoes==6);
    escolher();CONEXAO(0);QUEDA(8);relogio+=30000;central_tick(NENHUMA);
    assert(!busca && conexoes==7 && !pedidos && !descobertas && !xble_key_ready());
    central_tick(REINICIAR);
    puts("OK - retentativas 3E, limite, filtro, cancelamento, expiração e relógio circular");
}
static void iniciar_monitor(void){
    tx_n=0;
    escolher();CONEXAO(0);
    relogio+=5000;central_tick(NENHUMA);
    sc=true;tamanho=16;autorizado=true;
    REATIVADO(0);central_tick(NENHUMA);assert(consulta);
    usb="K000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F\n";
    central_tick(NENHUMA);assert(xble_key_ready());
    inventario_simulado();
    autenticar_monitor();
}
static void testar_monitor(void){
    relogio=UINT32_MAX-12000u;
    iniciar_monitor();
    central_tick(CONECTAR);assert(tela().pagina==2);
    central_tick(CONECTAR);assert(tela().pagina==3);
    central_tick(CONECTAR);assert(tela().pagina==1);
    central_tick(PROXIMO);assert(tela().pagina==3);
    central_tick(CONECTAR);assert(tela().pagina==1);
    receber(5,passos);drenar();assert(tela().passos==0 && !tela().bpm && tela().calorias==UINT32_MAX);
    receber(6,regular);drenar();receber(6,regular);drenar();
    visor_t t=tela();
    assert(t.amostras==2 && t.historico[0]==0 && t.historico[1]==76 &&
           t.bpm==76 && t.passos==2345 && t.calorias==182 && t.horas==2);
    relogio+=9999;central_tick(NENHUMA);assert(tela().bpm==76 && !tela().atrasado);
    relogio++;central_tick(NENHUMA);assert(!tela().bpm && tela().atrasado);
    for(unsigned i=0;i<300;i++){
        relogio+=2500;
        receber((uint8_t)(7+i),i%3?regular:passos);drenar();
        if(leitura)valor_bat(98);
        t=tela();assert(t.ativo && !t.atrasado && !t.parando && t.amostras==i+3);
    }
    assert(t.n==48 && t.bat==98 && leituras>=7);
    for(unsigned i=0;i<48;i++)assert(t.historico[i]==(i%3?76:0));
    /* JOY durante ACK. Deve sair um único STOP, após o ACK. */
    receber(51,regular);assert(xble_state()==XBLE_SEND);
    size_t base=tx_n;
    central_tick(REINICIAR);assert(tela().parando && !desligamentos);
    can_write();central_tick(REINICIAR);drenar();assert(tx_n==base+8+14);
    uint8_t ack[8];size_t n=xframe_make(ack,sizeof ack,1,4,NULL,0);
    notify(ack,n,0x16);assert(xble_state()==XBLE_WAIT);
    relogio+=4999;central_tick(NENHUMA);assert(!desligamentos);
    relogio++;central_tick(NENHUMA);assert(desligamentos==1);
    QUEDA(0x16);central_tick(NENHUMA);
    assert(!tela().ativo && tela().amostras==303 && !busca);
    central_tick(CONECTAR);assert(tela().pagina==2);
    central_tick(REINICIAR);assert(!tela().pagina && busca);
    puts("OK - monitor >12 minutos virtuais, bateria, historico, lacunas, seq 255/0, JOY e ACK sem confirmacao");
}
int main(void){
    central_init();assert(configurado==15);EVENTO(hci,BTSTACK_EVENT_STATE,0,HCI_STATE_WORKING);
    testar_retentativas();
    testar_monitor();
    iniciar_monitor();
    relogio+=59999;central_tick(NENHUMA);assert(tela().ativo && !tela().parando);
    relogio++;drenar();assert(tela().parando);
    receber(4,"01020d0204ef928a8c");drenar();
    assert(xble_state()==XBLE_OK && desligamentos==2);QUEDA(0x16);
    central_tick(REINICIAR);iniciar_monitor();receber(3,regular);drenar();QUEDA(0x3e);
    relogio+=6000;central_tick(NENHUMA);
    assert(!busca && !tela().ativo && tela().amostras==1 && !xble_key_ready());
    assert(pedidos==3 && descobertas==3 && !aceites && !recusas);
    puts("OK - silencio por 60s, STOP confirmado, perda durante coleta sem reconexao indevida");
    central_tick(REINICIAR);iniciar_monitor();
    EVENTO(hci,HCI_EVENT_ENCRYPTION_CHANGE,0,0,9,0,0);
    central_tick(NENHUMA);
    assert(desligamentos==3 && !xble_key_ready() && !tela().ativo);
    QUEDA(0x16);
    puts("OK - perda da criptografia BLE encerra o monitor");
    return 0;
}
