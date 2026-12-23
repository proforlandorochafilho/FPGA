#include "ble_data.h"
#include "scan_ble.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "Falha na linha %d: %s\n", __LINE__, #expr); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void test_hr(void) {
    hr_sample_t s = { 999, false };
    uint8_t v[] = {0x00, 72, 1, 4, 0, 0, 4, 0, 4};
    CHECK(!hr_parse(NULL, 2, &s));
    CHECK(!hr_parse(v, 2, NULL));
    CHECK(!hr_parse(v, 0, &s));
    CHECK(!hr_parse(v, 1, &s));
    CHECK(!hr_parse(v, 3, &s));
    CHECK(s.bpm == 999 && !s.no_contact);
    CHECK(hr_parse(v, 2, &s) && s.bpm == 72 && !s.no_contact);
    v[0] = 0x04;
    CHECK(hr_parse(v, 2, &s) && s.no_contact);
    v[0] = 0x06;
    CHECK(hr_parse(v, 2, &s) && !s.no_contact);
    v[0] = 0x02;
    CHECK(hr_parse(v, 2, &s) && !s.no_contact);
    v[0] = 0x01;
    CHECK(!hr_parse(v, 2, &s));
    CHECK(hr_parse(v, 3, &s) && s.bpm == 328);
    v[0] = 0x08;
    CHECK(!hr_parse(v, 3, &s));
    CHECK(hr_parse(v, 4, &s) && s.bpm == 72);
    v[0] = 0x10;
    CHECK(!hr_parse(v, 2, &s));
    CHECK(!hr_parse(v, 3, &s));
    CHECK(hr_parse(v, 4, &s) && s.bpm == 72);
    v[0] = 0x1d;  // 16 bits + mau contato + energia + RR
    CHECK(!hr_parse(v, 5, &s));
    CHECK(!hr_parse(v, 8, &s));
    CHECK(hr_parse(v, 9, &s) && s.bpm == 328 && s.no_contact);
    v[0] = 0x20;  // bit reservado, ignorado pelo coletor
    CHECK(hr_parse(v, 2, &s) && s.bpm == 72);
}

static void test_uuids(void) {
    uint8_t a[] = {2, 1, 6, 5, 3, 0x0f, 0x18, 0x0d, 0x18, 0};
    CHECK(adv_parse(a, sizeof a).hrs);
    a[4] = 2;
    CHECK(adv_parse(a, sizeof a).hrs);
    for (size_t i = 0; i < 9; ++i) CHECK(!adv_parse(a, i).hrs);
    a[4] = 0xff;
    CHECK(!adv_parse(a, sizeof a).hrs);  // dados do fabricante
    a[4] = 0x16;
    CHECK(!adv_parse(a, sizeof a).hrs);  // segundo par é carga útil
    a[5] = 0x0d;
    CHECK(adv_parse(a, sizeof a).hrs);

    uint8_t b[] = {17, 0x07, 0xfb, 0x34, 0x9b, 0x5f, 0x80, 0, 0, 0x80,
                   0, 0x10, 0, 0, 0x0d, 0x18, 0, 0};
    CHECK(adv_parse(b, sizeof b).hrs);
    b[1] = 0x06;
    CHECK(adv_parse(b, sizeof b).hrs);
    b[1] = 0x21;
    CHECK(adv_parse(b, sizeof b).hrs);
    b[3] = 0xff;
    CHECK(!adv_parse(b, sizeof b).hrs);
    uint8_t c[] = {5, 0x05, 0x0d, 0x18, 0, 0};
    CHECK(adv_parse(c, sizeof c).hrs);
    c[4] = 1;
    CHECK(!adv_parse(c, sizeof c).hrs);
    const uint8_t bad[] = {4, 3, 0x0d, 0x18, 1};
    CHECK(!adv_parse(bad, sizeof bad).hrs);
    const uint8_t end[] = {0, 3, 3, 0x0d, 0x18};
    CHECK(!adv_parse(end, sizeof end).hrs);
}

static void test_names(void) {
    const char *names[] = {"XIAOMI", "Mi Band", "Band 9", "Smart Band",
                           "Smart Band9", "mi-band", "Smart_Band 9 NFC"};
    uint8_t p[256] = {0};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
        size_t n = strlen(names[i]);
        p[0] = (uint8_t)(n + 1);
        p[1] = 9;
        memcpy(p + 2, names[i], n);
        adv_data_t adv = adv_parse(p, n + 2);
        CHECK(adv.band && !adv.hrs && strcmp(adv.name, names[i]) == 0);
    }
    p[0] = 255;
    memset(p + 2, 'z', 254);
    CHECK(strlen(adv_parse(p, sizeof p).name) == 31);
    memcpy(p + 250, "Xiaomi", 6);
    CHECK(adv_parse(p, sizeof p).band);
    const uint8_t fields[] = {4, 9, 'A', 27, 'B', 3, 8, 'A', 'B', 3, 3, 13, 24};
    adv_data_t adv = adv_parse(fields, sizeof fields);
    CHECK(!adv.band && adv.hrs && strcmp(adv.name, "A?B") == 0);
    adv = adv_parse(NULL, 10);
    CHECK(!adv.name[0] && !adv.hrs && !adv.band);
}

static void test_xiaomi(void) {
    const uint8_t a[]={5,3,0x95,0xfe,0xab,0xfd};
    adv_data_t d=adv_parse(a,sizeof a);
    CHECK(d.fe95 && d.fdab && !d.hrs && !d.name[0]);
    const uint8_t b[]={5,0x16,0x95,0xfe,0xab,0xfd};
    d=adv_parse(b,sizeof b);
    CHECK(d.fe95 && !d.fdab);
    const uint8_t m[]={5,0xff,0x95,0xfe,0xab,0xfd};
    d=adv_parse(m,sizeof m);
    CHECK(!d.fe95 && !d.fdab);
    const uint8_t w[]={17,7,0xfb,0x34,0x9b,0x5f,0x80,0,0,0x80,0,0x10,0,0,0xab,0xfd,0,0};
    d=adv_parse(w,sizeof w);
    CHECK(d.fdab && !d.fe95);
    CHECK(!adv_parse(a, sizeof a-1).fe95);
}
static void test_scan(void) {
    scan_t s;
    const adv_data_t vazio={0}, x={.fe95=true}, y={.fdab=true},
        nome={.band=true,.name="Xiaomi"};
    uint8_t a[6]={1,2,3,4,5,6}, b[6]={0xa1,0xb2,0xc3,0xd4,0xe5,0xf6};
    scan_limpar(&s,"A1:B2:C3:D4:E5:F6");
    CHECK(s.tem_mac && !s.total);
    scan_observar(&s,a,0,3,&vazio,-42,100);
    CHECK(s.total==1 && !scan_conectavel(&s.lista[0],100));
    scan_observar(&s,a,0,0,&x,-38,120);
    CHECK(s.total==1 && s.lista[0].fe95 && scan_conectavel(&s.lista[0],120));
    scan_observar(&s,a,0,4,&y,-36,150);
    CHECK(s.lista[0].fdab && scan_conectavel(&s.lista[0],150));
    CHECK(!scan_conectavel(&s.lista[0],10121));
    scan_observar(&s,b,1,1,&vazio,-60,160);
    CHECK(s.total==2 && s.atual==1 && s.lista[1].mac);
    CHECK(!scan_conectavel(&s.lista[1],160) && !strcmp(scan_tipo(&s.lista[1],160),"DIR"));
    scan_proximo(&s);
    CHECK(s.atual==0 && s.escolha_manual);
    scan_observar(&s,b,1,0,&nome,-30,170);
    CHECK(s.atual==0 && scan_conectavel(&s.lista[1],170));
    // Endereco igual, tipo distinto: sao entradas distintas.
    scan_observar(&s,b,0,4,&vazio,-32,190);
    CHECK(s.total==3 && !scan_conectavel(&s.lista[2],190));
    // Tabela cheia: preserva o selecionado e aceita um alvo de alta prioridade.
    for (unsigned i=0;i<70;++i) {
        uint8_t c[6]={0x11,0x22,0x33,0x44,0x55,(uint8_t)i};
        scan_observar(&s,c,0,3,&vazio,-80,200+i);
    }
    CHECK(s.total==SCAN_MAX_ALVOS && s.descartados>0 && !memcmp(s.lista[0].addr,a,6));
    uint8_t c[6]={7,7,7,7,7,7};
    scan_observar(&s,c,0,0,&nome,-80,1000);
    bool achou=false;
    for (unsigned j=0;j<s.total;++j) if (!memcmp(s.lista[j].addr,c,6)) achou=true;
    CHECK(achou && s.atual==0);
    scan_limpar(&s,"INCORRETO");
    CHECK(!s.tem_mac && !s.total && !s.escolha_manual);
}
int main(void) {
    test_hr();
    test_uuids();
    test_names();
    test_xiaomi();
    test_scan();
    puts("OK: medições cardíacas, contato, RR, anúncios BLE, nomes, FE95/FDAB, MAC, conexão e tabela cheia.");
    return 0;
}
