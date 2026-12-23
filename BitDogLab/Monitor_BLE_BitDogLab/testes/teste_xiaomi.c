#include "xiaomi_ble.h"
#include "xiaomi_frame.h"
#include "xiaomi_auth.h"
#include "xiaomi_aes.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
uint32_t relogio;
static const char *usb="";
int getchar_timeout_us(uint32_t t) { (void)t;return *usb?(unsigned char)*usb++:-1; }
static void unhex(const char*s,uint8_t*out,size_t n) {
    for(size_t i=0;i<n;i++) { unsigned x;assert(sscanf(s+2*i,"%2x",&x)==1);out[i]=(uint8_t)x; }
}
static btstack_packet_handler_t cb;
static uint8_t tx[512];
static size_t tx_n;
static unsigned subs, requests, stops;
static uint8_t cccd_status, write_status;
static uint16_t mock_mtu=23;
static bool listened;
uint8_t gatt_client_get_mtu(hci_con_handle_t h,uint16_t *mtu) { assert(h==9);*mtu=mock_mtu;return 0; }
void gatt_client_listen_for_characteristic_value_updates(gatt_client_notification_t*l,btstack_packet_handler_t c,hci_con_handle_t h,gatt_client_characteristic_t*r) {
    (void)l;assert(h==9 && r->value_handle==0x16 && !listened);listened=true;cb=c;
}
void gatt_client_stop_listening_for_characteristic_value_updates(gatt_client_notification_t*l) {
    (void)l;assert(listened);listened=false;stops++;
}
uint8_t gatt_client_write_client_characteristic_configuration(btstack_packet_handler_t c,hci_con_handle_t h,gatt_client_characteristic_t*r,uint16_t v) {
    assert(h==9&&r->value_handle==0x16&&v==1&&listened&&c==cb);subs++;return cccd_status;
}
uint8_t gatt_client_request_can_write_without_response_event(btstack_packet_handler_t c,hci_con_handle_t h) {
    assert(h==9&&c==cb);requests++;return 0;
}
uint8_t gatt_client_write_value_of_characteristic_without_response(hci_con_handle_t h,uint16_t val,uint16_t n,uint8_t*p) {
    assert(h==9&&val==0x19&&n<=mock_mtu-3&&tx_n+n<=sizeof tx);
    if(write_status) return write_status;
    memcpy(tx+tx_n,p,n);tx_n+=n;return 0;
}
static void query_complete(uint8_t status) {
    uint8_t a[]={GATT_EVENT_QUERY_COMPLETE,7,9,0,0,0,0,0,status};
    cb(HCI_EVENT_PACKET,0,a,sizeof a);
}
static void can_write(void) {
    uint8_t a[]={GATT_EVENT_CAN_WRITE_WITHOUT_RESPONSE,2,9,0};
    cb(HCI_EVENT_PACKET,0,a,sizeof a);
}
static void notify(const uint8_t*p,size_t n,uint16_t val) {
    uint8_t a[128]={GATT_EVENT_NOTIFICATION,0,9,0,0,0,0,0,(uint8_t)val,(uint8_t)(val>>8),(uint8_t)n,(uint8_t)(n>>8)};
    assert(n+12<=sizeof a);
    a[1]=(uint8_t)(10+n);
    memcpy(a+12,p,n);
    cb(HCI_EVENT_PACKET,0,a,(uint16_t)(12+n));
    xble_tick();
}
static const uint8_t rsp[]={2,1,3,0,2,1,9,2,2,0,0,0x80,3,2,0,3,0,4,2,0,0x80,0x3e};
static unsigned decoded;
static void parse_cb(uint8_t type,uint8_t seq,const uint8_t*p,size_t n) {
    xframe_config_t cfg;
    assert(type==2&&seq==7&&xframe_start_response(p,n,&cfg));
    assert(cfg.tlv_ok&&cfg.version_known&&cfg.version[2]==9&&cfg.mps==32768&&cfg.window==3&&cfg.timeout_ms==16000);
    decoded++;
}
static void test_crypto(void) {
    uint8_t out[32],exp[32],key[20];
    xauth_sha256((const uint8_t*)"abc",3,out);
    unhex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",exp,32);
    assert(!memcmp(out,exp,32));
    memset(key,11,20);
    xauth_hmac(key,20,(const uint8_t*)"Hi There",8,out);
    unhex("b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7",exp,32);
    assert(!memcmp(out,exp,32));
    puts("OK - SHA256 e HMAC SHA256, vetores publicados");
    uint8_t k[16],nonce[12],plain[40],cipher[44],expected[44];
    for(unsigned i=0;i<40;i++)plain[i]=(uint8_t)i;
    for(unsigned i=0;i<16;i++)k[i]=(uint8_t)i;
    for(unsigned i=0;i<12;i++)nonce[i]=(uint8_t)i;
    unhex("00112233445566778899aabbccddeeff",plain,16);
    xaes_block(k,plain,cipher);
    unhex("69c4e0d86a7b0430d8cdb78070b4c55a",expected,16);
    assert(!memcmp(cipher,expected,16));
    for(unsigned i=0;i<40;i++)plain[i]=(uint8_t)i;
    assert(xaes_ccm4(k,nonce,plain,40,cipher,sizeof cipher));
    unhex("3314f164d885c2b6791ac3eb0ee78b8f7c470b21df11a12f567e5686ec3db5aed2646b3e30bb282aa4093125",expected,44);
    assert(!memcmp(cipher,expected,44));
    xaes_xiaomi_ctr(k,plain,cipher,40);
    unhex("0a9509b6456bf642f9ca9e53ca5ee4551272fe87720d648182c3e71457b911c33a0cb690353983df",expected,40);
    assert(!memcmp(cipher,expected,40));
    puts("OK - AES FIPS 197, CCM tag4 e CTR multibloco comparados com Python cryptography");
}
static void test_frames(void) {
    assert(xframe_crc((const uint8_t*)"123456789",9)==0xbb3d);
    uint8_t start[XFRAME_START_SIZE], rx[64], broken[64];
    const uint8_t payload[]={1,1,3,0,1,0,0,2,2,0,0,0xfc,3,2,0,0x20,0,4,2,
#if BLE_XIAOMI_START_CANONICAL
        0,
#endif
        0x10,0x27};
    size_t sn=xframe_start(start);
    assert(sn==8+sizeof payload&&start[0]==0xa5&&start[1]==0xa5&&start[2]==2&&start[3]==0&&start[4]==sizeof payload&&start[5]==0);
    assert(!memcmp(payload,start+8,sizeof payload));
    assert(test_u16(start+6)==xframe_crc(payload,sizeof payload));
    size_t len=xframe_make(rx,sizeof rx,2,7,rsp,sizeof rsp);
    xframe_rx_t f;xframe_rx_reset(&f);
    for(size_t i=0;i<len;i++) xframe_rx_feed(&f,rx+i,1,parse_cb);
    assert(decoded==1&&f.frames==1&&!f.crc_errors&&!f.format_errors);
    memcpy(broken,rx,len);broken[6]^=1;
    xframe_rx_feed(&f,broken,len,parse_cb);
    xframe_rx_feed(&f,rx,len,parse_cb);
    assert(decoded==2&&f.crc_errors==1&&f.frames==2);
    xframe_config_t cfg;
    uint8_t bad[]={2,1,9,0,1};
    assert(xframe_start_response(bad,sizeof bad,&cfg)&&!cfg.tlv_ok);
    assert(!xframe_start_response(payload,sizeof payload,&cfg));
    puts("OK - CRC16, quadro START, resposta, fragmentos e erro de CRC");
}
static void inventory(inventario_t *i) {
    memset(i,0,sizeof *i);
    i->n_servicos=1;i->servicos[0].gatt.uuid16=0xfe95;
    i->n_caract=2;
    i->caract[0].gatt.uuid16=0x005e;i->caract[0].gatt.value_handle=0x16;i->caract[0].gatt.properties=0x14;
    i->caract[1].gatt.uuid16=0x005f;i->caract[1].gatt.value_handle=0x19;i->caract[1].gatt.properties=0x14;
}
static void test_usb_lifecycle(void) {
    const char* msg="K000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F\n";
    xble_reset();usb=msg;
    xble_usb_tick(false);assert(!xble_key_ready()); /* scan: descartar */
    xble_reset();usb=msg;
    xble_usb_tick(true);assert(xble_key_ready()); /* janela autorizada */
    usb="";xble_usb_tick(false);assert(xble_key_ready()); /* fechar janela sem perder chave */
    xble_link_lost();assert(!xble_key_ready());
    xble_reset();usb=msg;xble_usb_tick(true);assert(xble_key_ready());
    xble_cancel();assert(!xble_key_ready());
    xble_reset();usb=msg;xble_usb_tick(true);assert(xble_key_ready());
    relogio+=120001;xble_usb_tick(false);assert(!xble_key_ready());
    xble_reset();
    puts("OK - USB negada durante busca, material preservado ao fechar janela, limpeza em perda/cancelamento/timeout");
}
static void test_confirm_parser(void) {
    xauth_confirm_t r;
    /* Vetores sinteticos - nao sao captura da pulseira. */
    const uint8_t compact[]={1,1,8,1,16,27,26,2,24,3};
    const uint8_t account_err[]={1,1,8,1,16,27,26,2,64,3};
    const uint8_t valid[]={1,1,8,1,16,27,26,9,64,0,0x8a,2,4,8,1,16,7};
    const uint8_t invalid_bool[]={1,1,8,1,16,27,26,5,0x8a,2,2,8,2};
    const uint8_t missing_bool[]={1,1,8,1,16,27,26,5,0x8a,2,2,16,7};
    const uint8_t status_ok[]={1,1,8,1,16,27,0xa0,6,0};
    const uint8_t status_err[]={1,1,8,1,16,27,0xa0,6,0x80,1};
    const uint8_t double_status[]={1,1,8,1,16,27,0xa0,6,0,0xa0,6,0};
    const uint8_t bad_auth[]={1,1,8,1,16,27,26,2,8,0x80};
    const uint8_t bad_status[]={1,1,8,1,16,27,0xa2,6,1,0};
    const uint8_t no_sub[]={1,1,8,1,0xa0,6,0};
    const uint8_t other[]={1,1,8,2,16,27,0xa0,6,0};
    assert(xauth_confirm_response(compact,sizeof compact,&r)==XMSG_UNCONFIRMED&&r.has_auth&&!r.known_step4&&!r.has_status&&r.has_unknown3&&r.unknown3==3);
    assert(xauth_confirm_response(status_ok,sizeof status_ok,&r)==XMSG_UNCONFIRMED&&r.has_status&&r.status==0);
    assert(xauth_confirm_response(status_err,sizeof status_err,&r)==XMSG_REJECTED&&r.has_status&&r.status==128);
    assert(xauth_confirm_response(double_status,sizeof double_status,&r)==XMSG_FORMAT);
    assert(xauth_confirm_response(bad_auth,sizeof bad_auth,&r)==XMSG_FORMAT);
    assert(xauth_confirm_response(bad_status,sizeof bad_status,&r)==XMSG_FORMAT);
    assert(xauth_confirm_response(no_sub,sizeof no_sub,&r)==XMSG_FORMAT);
    assert(xauth_confirm_response(other,sizeof other,&r)==XMSG_OTHER);
    assert(xauth_confirm_response(account_err,sizeof account_err,&r)==XMSG_REJECTED&&r.has_account_status&&r.account_status==3);
    assert(xauth_confirm_response(valid,sizeof valid,&r)==XMSG_OK&&r.has_account_status&&r.account_status==0&&r.known_step4&&r.has_field1&&r.field1==1&&r.capability==7);
    assert(xauth_confirm_response(invalid_bool,sizeof invalid_bool,&r)==XMSG_FORMAT);
    assert(xauth_confirm_response(missing_bool,sizeof missing_bool,&r)==XMSG_FORMAT);
    xauth_confirm_diagnostic(compact,sizeof compact);
    xauth_confirm_diagnostic(status_err,sizeof status_err);
    puts("OK - Account campo 3 desconhecido, status 8/100, DeviceConfirm bool obrigatorio e formato");
}
static void test_health_parser(void) {
    uint8_t k[16],phone[16],challenge[63],p[64],out[8],expected[8];
    for(unsigned i=0;i<16;i++){k[i]=(uint8_t)i;phone[i]=(uint8_t)(i+16);}
    unhex("01010801101a1a37fa01340a10202122232425262728292a2b2c2d2e2f122017aa8eecac21d9d71cba6ea653d126d77abc2f4d0357f1cce01d433d40e42235",challenge,63);
    xauth_session_t session;xhealth_msg_t msg;
    assert(xauth_verify_session(challenge,63,k,phone,&session)==XAUTH_VALID);
    unhex("0102b7ec5011",expected,6);assert(xauth_health_command(out,sizeof out,&session,true)==6&&!memcmp(out,expected,6));
    unhex("0102b7ec5012",expected,6);assert(xauth_health_command(out,sizeof out,&session,false)==6&&!memcmp(out,expected,6));
    unhex("01020d0204ee608136fd3c1e64c74b0efaab2b6c43",p,21);
    assert(xauth_health_response(p,21,&session,&msg)==XMSG_OK&&msg.subtype==47&&msg.stats.present==15);
    assert(msg.stats.steps==2345&&msg.stats.calories==182&&msg.stats.heart_rate==76&&msg.stats.standing_hours==2);
    unhex("01020d0204ee608936fd341ecd",p,13);
    assert(xauth_health_response(p,13,&session,&msg)==XMSG_OK&&msg.stats.present==XSTAT_STEPS&&msg.stats.steps==0);
    unhex("01020d0204ee608a36fd353632d4",p,14);
    assert(xauth_health_response(p,14,&session,&msg)==XMSG_OK&&msg.stats.heart_rate==255);
    unhex("01020d0204ee608b36fd321eccdd59",p,15);
    assert(xauth_health_response(p,15,&session,&msg)==XMSG_FORMAT&&msg.stats.present==0);
    unhex("01020d0204ee608136fd3c1e64c74b0efaab2b6c",p,20);
    assert(xauth_health_response(p,20,&session,&msg)==XMSG_FORMAT);
    unhex("01020d0204ec928a8c",p,9);
    assert(xauth_health_response(p,9,&session,&msg)==XMSG_OK&&msg.subtype==45&&msg.has_status&&!msg.status);
    unhex("01020d0204ef928a8c",p,9);
    assert(xauth_health_response(p,9,&session,&msg)==XMSG_OK&&msg.subtype==46);
    unhex("01020d0204ec928a8f",p,9);
    assert(xauth_health_response(p,9,&session,&msg)==XMSG_REJECTED&&msg.subtype==45&&msg.status==3);
    xauth_zero(&session,sizeof session);
    puts("OK - vetores independentes de comandos 8/45, 8/46, 8/47, ausentes, duplicatas, truncagem e status");
}
static void test_probe_parser(void){
    uint8_t k[16],phone[16],challenge[63],p[64],out[8],expected[8];
    for(unsigned i=0;i<16;i++){k[i]=(uint8_t)i;phone[i]=(uint8_t)(i+16);}
    unhex("01010801101a1a37fa01340a10202122232425262728292a2b2c2d2e2f122017aa8eecac21d9d71cba6ea653d126d77abc2f4d0357f1cce01d433d40e42235",challenge,63);
    xauth_session_t session;xdevice_state_t r;xl2_info_t info;
    assert(xauth_verify_session(challenge,63,k,phone,&session)==XAUTH_VALID);
    unhex("0102b7e65072",expected,6);
    assert(xauth_device_state_command(out,sizeof out,&session)==6&&!memcmp(out,expected,6));
    unhex("01020d08048f10870efc3e1ecdc53fa0faab67",p,19);
    assert(xauth_l2_diagnostic(p,19,&session,3,&info)&&info.type==2&&info.subtype==78&&!info.has_status);
    assert(xauth_device_state_response(p,19,&session,&r)==XMSG_OK&&r.present==15&&r.field[0]==0&&r.field[1]==100&&r.field[2]==1&&r.field[3]==0);
    unhex("01020d08048f928a8f",p,9);
    assert(xauth_device_state_response(p,9,&session,&r)==XMSG_REJECTED&&r.has_status&&r.status==3&&!r.present);
    unhex("01020d0e04c0008eacfe",p,10);
    assert(xauth_l2_diagnostic(p,10,&session,4,&info)&&info.type==4&&info.subtype==1);
    assert(xauth_device_state_response(p,10,&session,&r)==XMSG_OTHER);
    unhex("01020d1d04d0188986fc5774ae",p,13);
    assert(xauth_l2_diagnostic(p,13,&session,5,&info)&&info.type==23&&info.subtype==17);
    unhex("01010804100132022001",p,10);
    assert(xauth_l2_diagnostic(p,10,&session,6,&info)&&info.type==4&&info.subtype==1);
    unhex("01020d08048f108b0efc321ecddd5a",p,15);
    assert(xauth_device_state_response(p,15,&session,&r)==XMSG_FORMAT&&!r.present);
    unhex("01020d08048f10870efc3e1ecdc53fa0faab",p,18);
    assert(xauth_device_state_response(p,18,&session,&r)==XMSG_FORMAT);
    assert(!xauth_l2_diagnostic(p,18,&session,7,&info));
    xauth_zero(&session,sizeof session);
    puts("OK - 2/78 vetor independente; L2 metadados claros/CTR; outras mensagens, status, duplicata e truncagem");
}
static void test_auth(unsigned mode) {
    bool wrong=mode==1;
    if(mode==10)relogio=UINT32_MAX-5000u;
    inventario_t inv;inventory(&inv);
    xble_reset();tx_n=0;mock_mtu=23;
    usb="K000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F\n";
    xble_usb_tick(true);assert(xble_key_ready());
    xble_usb_tick(false);assert(xble_key_ready());
    xble_start(9,&inv);query_complete(0);
    while(xble_state()==XBLE_SEND) { xble_tick();can_write(); }
    uint8_t rx[128];size_t len=xframe_make(rx,sizeof rx,2,0,rsp,sizeof rsp);
    notify(rx,len,0x16);assert(xble_state()==XBLE_SEND);
    while(xble_state()==XBLE_SEND) { xble_tick();can_write(); }
    assert(xble_state()==XBLE_WAIT);
    uint8_t phone[16],challenge[64];
    unhex("101112131415161718191a1b1c1d1e1f",phone,16);
    size_t n=xauth_request(challenge,sizeof challenge,phone);
    uint8_t challenge_expected[64],wire[64];
    unhex("01010801101a1a15f201120a10101112131415161718191a1b1c1d1e1f",challenge_expected,n);
    assert(n==29&&!memcmp(challenge,challenge_expected,n));
    size_t wire_n=xframe_make(wire,sizeof wire,3,0,challenge,n);
    assert(!memcmp(tx+(tx_n-wire_n),wire,wire_n));
    /* Vetor gerado independentemente por Python hashlib/hmac; chave ficticia. */
    const char *resp="01010801101a1a37fa01340a10202122232425262728292a2b2c2d2e2f122017aa8eecac21d9d71cba6ea653d126d77abc2f4d0357f1cce01d433d40e42235";
    uint8_t p[63];unhex(resp,p,sizeof p);
    if(wrong) p[62]^=1;
    len=xframe_make(rx,sizeof rx,3,0,p,sizeof p);
    notify(rx,11,0x16);notify(rx+11,len-11,0x16);
    assert(xble_state()==XBLE_SEND&&!xble_key_ready());
    xble_tick();can_write();
    assert(xble_proof_ok()==!wrong);
    assert(tx_n>=8&&tx[tx_n-6]==1);
    assert(xble_state()==(wrong?XBLE_FAIL:XBLE_SEND));
    uint8_t bat=0;
    assert(!xble_battery_private(&bat));
    if(wrong){xble_link_lost();return;}
    uint8_t expected[100],payload[100],exp_frame[128];
    size_t start_tx=tx_n;
    const char *confirm_hex="01010801101b1a448202410a207e6e4d786282c1af4441b2ed315da93c8ae2c820a72df584d62315d73913a9dc121d806cad1c238b04c04c682754cb42c3dad1dc3006e99aa6289d4d9d071a";
    unhex(confirm_hex,expected,76);
    size_t en=xframe_make(exp_frame,sizeof exp_frame,3,1,expected,76);
    while(xble_state()==XBLE_SEND){xble_tick();can_write();}
    assert(xble_state()==XBLE_WAIT&&tx_n-start_tx==en&&!memcmp(tx+start_tx,exp_frame,en));
    if(mode==2){relogio+=10001;xble_tick();assert(xble_state()==XBLE_FAIL&&!xble_battery_private(&bat));xble_link_lost();return;}
    size_t plen=15;
    if(mode==3){plen=10;unhex("01010801101b1a021803",payload,plen);}
    else if(mode==4){plen=10;unhex("01010801101ba0068001",payload,plen);}
    else if(mode==5){plen=10;unhex("01010801101b1a020880",payload,plen);}
    else if(mode==6){plen=10;unhex("01010801101b1a024003",payload,plen);}
    else unhex("01010801101b1a078a020408011007",payload,plen);
    len=xframe_make(rx,sizeof rx,3,1,payload,plen);
    notify(rx,len,0x16);
    start_tx=tx_n;
    while(xble_state()==XBLE_SEND){xble_tick();can_write();}
    if(mode==4||mode==6){
        assert(xble_state()==XBLE_FAIL&&tx_n==start_tx+8&&!xble_battery_private(&bat));
        xble_link_lost();puts("OK - status de rejeicao encerra sem consulta de bateria");return;
    }
    if(mode==3||mode==5){
        assert(xble_state()==XBLE_WAIT&&tx_n==start_tx+8&&!xble_battery_private(&bat));
        relogio+=10001;xble_tick();assert(xble_state()==XBLE_FAIL);
        xble_link_lost();puts("OK - resposta sem DeviceConfirm valido nao envia consulta");return;
    }
    assert(xble_state()==XBLE_WAIT);
    unhex("0102b7e6503d",expected,6);
    en=xframe_make(exp_frame,sizeof exp_frame,3,2,expected,6);
    assert(tx_n-start_tx==8+en&&!memcmp(tx+start_tx+8,exp_frame,en));
    unhex("01020d0804af",payload,6);
    len=xframe_make(rx,sizeof rx,3,2,payload,6);
    unhex("01020d0804c0108a9efb3c14c5b1",payload,14);
    len+=xframe_make(rx+len,sizeof rx-len,3,3,payload,14);
    notify(rx,len,0x16);
    start_tx=tx_n;
    for(unsigned i=0;i<20;i++){xble_tick();if(xble_state()==XBLE_SEND)can_write();}
    assert(xble_state()==XBLE_WAIT&&xble_battery_private(&bat)&&bat==100);
#if BLE_STATE_PROBE
    assert(tx_n-start_tx==16); /* ACK dos dois DATA, sem comando 8/45. */
    unhex("01020d0e04c0008eacfe",payload,10);
    len=xframe_make(rx,sizeof rx,3,4,payload,10);notify(rx,len,0x16);
    while(xble_state()==XBLE_SEND){xble_tick();can_write();}
    assert(xble_state()==XBLE_WAIT&&tx_n-start_tx==24);
    /* Segunda bateria na mesma sessao. Os exemplos sao sinteticos. */
    relogio+=2999; xble_tick(); assert(xble_state()==XBLE_WAIT&&tx_n-start_tx==24);
    relogio+=1; start_tx=tx_n; xble_tick();
    while(xble_state()==XBLE_SEND){xble_tick();can_write();}
    assert(xble_state()==XBLE_WAIT);
    unhex("0102b7e6503d",expected,6);
    en=xframe_make(exp_frame,sizeof exp_frame,3,3,expected,6);
    assert(tx_n-start_tx==en&&!memcmp(tx+start_tx,exp_frame,en));
    len=xframe_make(rx,sizeof rx,1,mode==11?2:3,NULL,0);
    notify(rx,len,0x16);assert(xble_state()==XBLE_WAIT);
    if(mode==9||mode==11||mode==12||mode==13||mode==14){
        size_t end=tx_n;
        if(mode==9){
            /* Repeticao da primeira resposta, mesma seq RX, nao vale como BAT2. */
            unhex("01020d0804c0108a9efb3c14c5b1",payload,14);
            len=xframe_make(rx,sizeof rx,3,3,payload,14);
            notify(rx,len,0x16);while(xble_state()==XBLE_SEND){xble_tick();can_write();}
            assert(xble_state()==XBLE_WAIT&&tx_n==end+8);end=tx_n;
        }
        if(mode==12){
            xble_link_lost();assert(xble_state()==XBLE_FAIL&&!listened);
            puts("OK - desconexao durante BAT2, cliente liberado");return;
        }
        if(mode==13){
            /* DATA reconhecido 2/1 sem payload, sem valor valido. */
            unhex("01020d0804c0",payload,6);
            len=xframe_make(rx,sizeof rx,3,5,payload,6);
            notify(rx,len,0x16);while(xble_state()==XBLE_SEND){xble_tick();can_write();}
            assert(xble_state()==XBLE_WAIT&&tx_n==end+8);end=tx_n;
        }
        if(mode==14){
            unhex("01020d0804c0928a8f",payload,9);
            len=xframe_make(rx,sizeof rx,3,5,payload,9);
            notify(rx,len,0x16);while(xble_state()==XBLE_SEND){xble_tick();can_write();}
            assert(xble_state()==XBLE_OK&&tx_n==end+8);end=tx_n;
            assert(!strcmp(xble_label(),"BAT2 REJEITADA"));
        }else{
            relogio+=7999;xble_tick();assert(xble_state()==XBLE_WAIT);
            relogio+=1;xble_tick();assert(xble_state()==XBLE_OK);
            assert(!strcmp(xble_label(),mode==13?"BAT2 FORMATO":"BAT2 TIMEOUT"));
        }
        assert(tx_n==end&&xble_battery_private(&bat)&&bat==100);
        puts("OK - BAT2 sem valor valido, nenhuma consulta 2/78");xble_link_lost();return;
    }
    /* DATA nao relacionado + bateria em rajada. Limite de 8000 ms inclusive. */
    unhex("01020d0e04c0008eacfe",payload,10);
    len=xframe_make(rx,sizeof rx,3,5,payload,10);
    unhex("01020d0804c0108a9efb3c14c5b1",payload,14);
    len+=xframe_make(rx+len,sizeof rx-len,3,6,payload,14);
    if(mode==10)relogio+=8000;
    notify(rx,len,0x16);
    if(mode==10)relogio+=2;
    for(unsigned j=0;j<8;j++){xble_tick();if(xble_state()==XBLE_SEND)can_write();}
    assert(tx_n==start_tx+en+16&&xble_state()==XBLE_WAIT);
    start_tx=tx_n;relogio+=3001;xble_tick();
    while(xble_state()==XBLE_SEND){xble_tick();can_write();}
    unhex("0102b7e65072",expected,6);
    en=xframe_make(exp_frame,sizeof exp_frame,3,4,expected,6);
    assert(tx_n-start_tx==en&&!memcmp(tx+start_tx,exp_frame,en));
    len=xframe_make(rx,sizeof rx,1,4,NULL,0);
    notify(rx,len,0x16);assert(xble_state()==XBLE_WAIT);
    if(mode==0||mode==10){
        if(mode==10)relogio+=7000;
        unhex("01020d08048f10870efc3e1ecdc53fa0faab67",payload,19);
        len=xframe_make(rx,sizeof rx,3,7,payload,19);notify(rx,len,0x16);
        while(xble_state()==XBLE_SEND){xble_tick();can_write();}
        assert(!strcmp(xble_label(),"BAT2 OK EST OK"));
    } else if(mode==8){
        unhex("01020d08048f928a8f",payload,9);
        len=xframe_make(rx,sizeof rx,3,7,payload,9);notify(rx,len,0x16);
        while(xble_state()==XBLE_SEND){xble_tick();can_write();}
        assert(!strcmp(xble_label(),"BAT2 OK EST NEG"));
    } else {
        relogio+=5001;xble_tick();assert(xble_state()==XBLE_WAIT);
        relogio+=2999;xble_tick();assert(!strcmp(xble_label(),"BAT2 OK EST TIME"));
    }
    assert(xble_state()==XBLE_OK&&xble_battery_private(&bat)&&bat==100);
    assert(!xble_health_snapshot(NULL,NULL,NULL));
    puts("OK - duas baterias 2/1, depois 2/78, ACKs e prazos, sem iniciar saude");
#else
    unhex("0102b7ec5011",expected,6);
    en=xframe_make(exp_frame,sizeof exp_frame,3,3,expected,6);
    assert(tx_n-start_tx==8+8+en&&!memcmp(tx+tx_n-en,exp_frame,en));
    xstats_t stats;unsigned samples;bool active;
    assert(xble_health_snapshot(&stats,&samples,&active)&&samples==0&&active);
    if(mode==0){
        unhex("01020d0204ec928a8c",payload,9);
        len=xframe_make(rx,sizeof rx,3,4,payload,9);notify(rx,len,0x16);
        while(xble_state()==XBLE_SEND){xble_tick();can_write();}
        const char *v="01020d0204ee608136fd3c1e64c74b0efaab2b6c43";
        plen=strlen(v)/2;unhex(v,payload,plen);
        len=xframe_make(rx,sizeof rx,3,5,payload,plen);notify(rx,len,0x16);
        while(xble_state()==XBLE_SEND){xble_tick();can_write();}
        assert(xble_health_snapshot(&stats,&samples,&active)&&samples==1&&active&&stats.heart_rate==76&&stats.steps==2345);
        v="01020d0204ee608a36fd353632d4";plen=strlen(v)/2;unhex(v,payload,plen);
        len=xframe_make(rx,sizeof rx,3,6,payload,plen);notify(rx,len,0x16);
        while(xble_state()==XBLE_SEND){xble_tick();can_write();}
        assert(xble_health_snapshot(&stats,&samples,&active)&&samples==2&&!(stats.present&XSTAT_HEART));
        relogio+=10001;xble_tick();assert(xble_state()==XBLE_WAIT);
    } else if(mode==8) {
        unhex("01020d0204ec928a8f",payload,9);
        len=xframe_make(rx,sizeof rx,3,4,payload,9);notify(rx,len,0x16);
        while(xble_state()==XBLE_SEND){xble_tick();can_write();}
    }
    if(mode!=8)relogio+=30001;
    start_tx=tx_n;xble_tick();while(xble_state()==XBLE_SEND){xble_tick();can_write();}
    assert(xble_state()==XBLE_WAIT);
    unhex("0102b7ec5012",expected,6);en=xframe_make(exp_frame,sizeof exp_frame,3,4,expected,6);
    assert(tx_n-start_tx==en&&!memcmp(tx+start_tx,exp_frame,en));
    if(mode==0){
        unhex("01020d0204ef928a8c",payload,9);
        len=xframe_make(rx,sizeof rx,3,7,payload,9);notify(rx,len,0x16);
        while(xble_state()==XBLE_SEND){xble_tick();can_write();}
        assert(xble_state()==XBLE_OK);
    } else {
        relogio+=5001;xble_tick();assert(xble_state()==XBLE_OK);
    }
    assert(xble_health_snapshot(&stats,&samples,&active)&&!active&&samples==(mode==0?2u:0u));
    assert(xble_battery_private(&bat)&&bat==100);
    puts("OK - bateria, stream 30s limitado, STOP enviado; resposta ou timeout preservam resultado");
#endif
    xble_link_lost();
}
int main(void) {
    test_crypto();test_frames();test_usb_lifecycle();test_confirm_parser();test_health_parser();test_probe_parser();
    inventario_t inv;inventory(&inv);
    xble_reset();xble_start(9,&inv);assert(xble_state()==XBLE_CCCD&&subs==1);
    query_complete(0);assert(xble_state()==XBLE_SEND);
    xble_tick();assert(requests==1);can_write();assert(tx_n==20);
    xble_tick();can_write();assert(xble_state()==XBLE_WAIT);
    uint8_t start[XFRAME_START_SIZE], rx[64];size_t start_n=xframe_start(start);assert(tx_n==start_n&&!memcmp(start,tx,start_n));
    size_t len=xframe_make(rx,sizeof rx,2,7,rsp,sizeof rsp);
    notify(rx,len,0x19);assert(xble_state()==XBLE_WAIT);
    notify(rx,4,0x16);assert(xble_state()==XBLE_WAIT);
    notify(rx+4,len-4,0x16);assert(xble_state()==XBLE_OK);
    xble_link_lost();assert(xble_state()==XBLE_OK&&!listened);
    xble_reset();xble_start(9,&inv);query_complete(5);assert(xble_state()==XBLE_FAIL);
    xble_link_lost();assert(!listened);
    xble_reset();xble_start(9,&inv);xble_link_lost();assert(xble_state()==XBLE_FAIL&&!listened);
    xble_reset();xble_start(9,&inv);query_complete(0);relogio+=10001;xble_tick();assert(xble_state()==XBLE_FAIL);
    xble_link_lost();
    xble_reset();inv.caract[1].gatt.properties=2;xble_start(9,&inv);assert(xble_state()==XBLE_FAIL&&!listened);
    puts("OK - FE95, CCCD, envio MTU 23, resposta fragmentada, erro ATT, timeout e desconexao");
    for(unsigned i=0;i<=(BLE_STATE_PROBE?14u:8u);i++)test_auth(i);
    xble_reset();usb="K000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F\n";
    xble_usb_tick(false);assert(!xble_key_ready());
    puts("OK - prova valida, HMAC incorreto, ACK e entrada USB restrita");
    return 0;
}
