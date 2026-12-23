#include "scan_ble.h"
#include <string.h>

static int hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}
static bool parse_mac(const char *p, uint8_t out[6]) {
    if (!p || strlen(p) != 17) return false;
    for (unsigned i=0; i<6; ++i) {
        int h=hex(p[i*3]), l=hex(p[i*3+1]);
        if (h<0 || l<0 || (i<5 && p[i*3+2]!=':')) return false;
        out[i]=(uint8_t)(h*16+l);
    }
    return true;
}
void scan_limpar(scan_t *s, const char *mac) {
    memset(s,0,sizeof *s);
    s->tem_mac=parse_mac(mac,s->mac);
}
unsigned scan_prioridade(const alvo_t *a) {
    if (a->mac) return 4;
    if (a->band) return 3;
    if (a->fe95 || a->fdab || a->hrs) return 2;
    return 0;
}
bool scan_conectavel(const alvo_t *a, uint32_t agora) {
    // ADV_IND (0) aceita conexao nao direcionada. SCAN_RSP (4)
    // complementa os dados; nao transforma um anuncio em conectavel.
    return a->conecta && agora-a->visto_conectavel<=SCAN_FRESCOR_MS &&
           agora-a->visto<=SCAN_FRESCOR_MS;
}
const char *scan_tipo(const alvo_t *a, uint32_t agora) {
    if (agora-a->visto>SCAN_FRESCOR_MS) return "VELHO";
    if (scan_conectavel(a,agora)) return "CON";
    if (a->adv_tipo==1) return "DIR";
    return "NCON";
}
static unsigned score(const alvo_t *a, uint32_t agora) {
    return scan_prioridade(a)*1024u +
           (agora-a->visto<=SCAN_FRESCOR_MS?256u:0u) +
           (unsigned)(a->rssi+128);
}
void scan_observar(scan_t *s, const uint8_t addr[6], uint8_t tipo,
                   uint8_t adv_tipo, const adv_data_t *ad, int8_t rssi,
                   uint32_t agora) {
    if (adv_tipo>4 || tipo>1) return; // relatorios legados, PUBLIC/RANDOM
    if (rssi==127 || rssi>20) rssi=-128; // RSSI nao disponivel/invalido
    unsigned i=0;
    while (i<s->total && (s->lista[i].tipo!=tipo ||
           memcmp(s->lista[i].addr,addr,6))) ++i;
    if (i==s->total) {
        alvo_t candidato={.rssi=rssi,.visto=agora,.band=ad->band,.hrs=ad->hrs,
                          .fe95=ad->fe95,.fdab=ad->fdab,
                          .mac=s->tem_mac && !memcmp(addr,s->mac,6)};
        if (s->total<SCAN_MAX_ALVOS) ++s->total;
        else {
            // Nunca substituir o alvo que o usuario esta observando.
            unsigned pior=SCAN_MAX_ALVOS;
            for (unsigned j=0;j<s->total;++j)
                if (j!=s->atual && (pior==SCAN_MAX_ALVOS ||
                    score(&s->lista[j],agora)<score(&s->lista[pior],agora))) pior=j;
            ++s->descartados;
            if (pior==SCAN_MAX_ALVOS || score(&candidato,agora)<=score(&s->lista[pior],agora))
                return;
            i=pior;
        }
        s->lista[i]=candidato;
        memcpy(s->lista[i].addr,addr,6);
        s->lista[i].tipo=tipo;
    }
    alvo_t *a=&s->lista[i];
    if (strlen(ad->name)>strlen(a->nome)) memcpy(a->nome,ad->name,sizeof a->nome);
    a->hrs |= ad->hrs; a->band |= ad->band;
    a->fe95 |= ad->fe95; a->fdab |= ad->fdab;
    a->visto=agora; a->rssi=rssi;
    if (adv_tipo!=4) {
        a->adv_tipo=adv_tipo;
        a->conecta=(adv_tipo==0);
        if (a->conecta) a->visto_conectavel=agora;
    } else if (!a->conecta && a->adv_tipo==0) {
        a->adv_tipo=4; // so foi recebida resposta de varredura
    }
    if (!s->escolha_manual && scan_prioridade(a)>scan_prioridade(&s->lista[s->atual]))
        s->atual=i;
}
void scan_proximo(scan_t *s) {
    if (!s->total) return;
    s->escolha_manual=true;
    s->atual=(s->atual+1)%s->total;
}
