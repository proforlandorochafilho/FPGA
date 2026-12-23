#include "xiaomi_frame.h"
#include <string.h>
static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0]|((uint16_t)p[1]<<8)); }
static void put16(uint8_t *p,uint16_t x) { p[0]=(uint8_t)x;p[1]=(uint8_t)(x>>8); }
uint16_t xframe_crc(const uint8_t *p,size_t n) {
    uint16_t crc=0;
    while(n--) {
        crc^=*p++;
        for(unsigned k=0;k<8;k++) crc=(uint16_t)((crc>>1)^((crc&1)?0xa001:0));
    }
    return crc;
}
size_t xframe_make(uint8_t *out,size_t cap,uint8_t tipo,uint8_t seq,const uint8_t *p,size_t n) {
    if(n>XFRAME_LIMIT || cap<XFRAME_HEADER+n || tipo>3 || (n && !p)) return 0;
    out[0]=out[1]=0xa5; out[2]=tipo; out[3]=seq;
    put16(out+4,(uint16_t)n); put16(out+6,xframe_crc(p,n));
    if(n) memcpy(out+8,p,n);
    return n+8;
}
size_t xframe_start(uint8_t out[XFRAME_START_SIZE]) {
    /* Formato observado na referencia Gadgetbridge arquivada, incluindo
       o campo final de timeout em formato curto. Reproduz o vetor de
       negociacao conhecido, nao presume que o ultimo TLV seja canonico. */
#ifndef BLE_XIAOMI_START_CANONICAL
#define BLE_XIAOMI_START_CANONICAL 0
#endif
    static const uint8_t start[]={
        1,
        1,3,0,1,0,0,
        2,2,0,0,0xfc,
        3,2,0,0x20,0,
#if BLE_XIAOMI_START_CANONICAL
        4,2,0,0x10,0x27
#else
        4,2,0x10,0x27
#endif
    };
    return xframe_make(out,XFRAME_START_SIZE,2,0,start,sizeof start);
}
void xframe_rx_reset(xframe_rx_t *r) { memset(r,0,sizeof *r); }
static void discard(xframe_rx_t *r,size_t n) {
    memmove(r->buf,r->buf+n,r->len-n);
    r->len-=n;
}
void xframe_rx_feed(xframe_rx_t *r,const uint8_t *p,size_t n,xframe_cb cb) {
    while(n--) {
        if(r->len==sizeof r->buf) { r->format_errors++; discard(r,1); }
        r->buf[r->len++]=*p++;
        for(;;) {
            if(!r->len) break;
            if(r->buf[0]!=0xa5) { discard(r,1);r->format_errors++;continue; }
            if(r->len<2) break;
            if(r->buf[1]!=0xa5) { discard(r,1);r->format_errors++;continue; }
            if(r->len<8) break;
            size_t payload_len=u16(r->buf+4);
            if(payload_len>XFRAME_LIMIT || (r->buf[2]&15)>3) {
                discard(r,1);r->format_errors++;continue;
            }
            if(r->len<8+payload_len) break;
            if(xframe_crc(r->buf+8,payload_len)!=u16(r->buf+6)) {
                discard(r,1);r->crc_errors++;continue;
            }
            r->frames++;
            if(cb) cb(r->buf[2]&15,r->buf[3],r->buf+8,payload_len);
            discard(r,8+payload_len);
        }
    }
}
bool xframe_start_response(const uint8_t *p,size_t n,xframe_config_t *c) {
    memset(c,0,sizeof *c);
    if(!n || p[0]!=2) return false;
    c->tlv_ok=true;
    size_t o=1;
    unsigned seen=0;
    while(o<n) {
        if(n-o<3) { c->tlv_ok=false;break; }
        uint8_t k=p[o++];
        size_t l=u16(p+o);o+=2;
        if(l>n-o) { c->tlv_ok=false;break; }
        if(k>=1 && k<=4) {
            if(seen&(1u<<k)) c->tlv_ok=false;
            seen|=1u<<k;
        }
        if(k==1 && l==3) { memcpy(c->version,p+o,3);c->version_known=true; }
        else if(k==2 && l==2) { c->mps=u16(p+o);c->mps_known=true; }
        else if(k==3 && (l==1||l==2)) { c->window=l==1?p[o]:u16(p+o);c->window_known=true; }
        else if(k==4 && l==2) { c->timeout_ms=u16(p+o);c->timeout_known=true; }
        else if(k>=1&&k<=4) c->tlv_ok=false;
        o+=l;
    }
    /* O opcode e CRC comprovam resposta; a validacao dos TLVs e separada. */
    return true;
}
