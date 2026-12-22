#include "protocolo.h"
void rgb_encode(uint8_t out[RGB_FRAME_SIZE],uint8_t role,uint32_t pair,
                uint16_t seq,const controle_rgb_t *s) {
    out[0]=RGB_VERSION;out[1]=role;
    for(unsigned i=0;i<4;i++)out[2+i]=(uint8_t)(pair>>(8*i));
    out[6]=(uint8_t)seq;out[7]=(uint8_t)(seq>>8);
    out[8]=s->habilitados;
    for(unsigned i=0;i<3;i++)out[9+i]=s->percentual[i];
}
bool rgb_accept(rgb_rx_t *rx,const uint8_t *d,size_t size,uint8_t role,uint32_t pair,uint32_t now){
    if(size!=RGB_FRAME_SIZE || d[0]!=RGB_VERSION || d[1]!=role || (d[8]&~7u))return false;
    for(unsigned i=0;i<4;i++)if(d[2+i]!=(uint8_t)(pair>>(8*i)))return false;
    for(unsigned i=0;i<3;i++)if(d[9+i]>100u)return false;
    uint16_t seq=(uint16_t)(d[6]|((uint16_t)d[7]<<8));
    if(rx->valid){
        uint16_t delta=(uint16_t)(seq-rx->seq);
        if(!delta || delta>=0x8000u)return false;
    }
    rx->state.habilitados=d[8];
    for(unsigned i=0;i<3;i++)rx->state.percentual[i]=d[9+i];
    rx->seq=seq;rx->stamp=now;rx->valid=true;
    return true;
}
bool rgb_fresh(const rgb_rx_t *rx,uint32_t now){
    return rx->valid && (uint32_t)(now-rx->stamp)<RGB_TIMEOUT_MS;
}
controle_rgb_t rgb_output(const rgb_rx_t *rx,uint32_t now){
    if(rgb_fresh(rx,now))return rx->state;
    return (controle_rgb_t){0};
}
