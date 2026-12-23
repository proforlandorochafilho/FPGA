#include "xiaomi_auth.h"
#include "xiaomi_aes.h"
#include <string.h>
#include <stdio.h>
#include <float.h>

_Static_assert(sizeof(float)==4 && FLT_RADIX==2 && FLT_MANT_DIG==24 && FLT_MAX_EXP==128,
               "IEEE 754 float32 required");

/* SHA-256 (FIPS 180-4), HMAC (RFC 2104), HKDF (RFC 5869).
   Implementacao C independente, limitada a mensagens pequenas nesta sonda. */
void xauth_zero(void *p,size_t n) {
    volatile uint8_t *v=p;
    while(n--) *v++=0;
}
typedef struct { uint32_t h[8]; uint64_t bytes; uint8_t b[64]; size_t used; } sha_t;
static const uint32_t k[64]={
0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
static uint32_t rr(uint32_t v,unsigned n) { return (v>>n)|(v<<(32-n)); }
static void block(sha_t *s) {
    uint32_t w[64];
    for(unsigned i=0;i<16;i++) {
        const uint8_t *p=s->b+i*4;
        w[i]=((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];
    }
    for(unsigned i=16;i<64;i++) {
        uint32_t x=w[i-15],y=w[i-2];
        w[i]=w[i-16]+(rr(x,7)^rr(x,18)^(x>>3))+w[i-7]+(rr(y,17)^rr(y,19)^(y>>10));
    }
    uint32_t a=s->h[0],b=s->h[1],c=s->h[2],d=s->h[3],e=s->h[4],f=s->h[5],g=s->h[6],h=s->h[7];
    for(unsigned i=0;i<64;i++) {
        uint32_t t=h+(rr(e,6)^rr(e,11)^rr(e,25))+((e&f)^(~e&g))+k[i]+w[i];
        uint32_t u=(rr(a,2)^rr(a,13)^rr(a,22))+((a&b)^(a&c)^(b&c));
        h=g;g=f;f=e;e=d+t;d=c;c=b;b=a;a=t+u;
    }
    s->h[0]+=a;s->h[1]+=b;s->h[2]+=c;s->h[3]+=d;s->h[4]+=e;s->h[5]+=f;s->h[6]+=g;s->h[7]+=h;
    xauth_zero(w,sizeof w);
}
static void sha_init(sha_t*s) {
    *s=(sha_t){.h={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}};
}
static void sha_update(sha_t*s,const uint8_t*p,size_t n) {
    s->bytes+=n;
    while(n) {
        size_t take=64-s->used;
        if(take>n) take=n;
        memcpy(s->b+s->used,p,take);s->used+=take;p+=take;n-=take;
        if(s->used==64) { block(s);s->used=0; }
    }
}
static void sha_final(sha_t*s,uint8_t out[32]) {
    uint64_t bits=s->bytes*8;
    s->b[s->used++]=0x80;
    if(s->used>56) { memset(s->b+s->used,0,64-s->used);block(s);s->used=0; }
    memset(s->b+s->used,0,56-s->used);
    for(unsigned i=0;i<8;i++) s->b[63-i]=(uint8_t)(bits>>(8*i));
    block(s);
    for(unsigned i=0;i<32;i++) out[i]=(uint8_t)(s->h[i/4]>>(24-8*(i%4)));
    xauth_zero(s,sizeof *s);
}
void xauth_sha256(const uint8_t*p,size_t n,uint8_t out[32]) {
    sha_t s;sha_init(&s);sha_update(&s,p,n);sha_final(&s,out);
}
void xauth_hmac(const uint8_t *key,size_t kn,const uint8_t *p,size_t n,uint8_t out[32]) {
    uint8_t pad[64]={0},inner[32];sha_t s;
    if(kn>64) xauth_sha256(key,kn,pad); else if(kn) memcpy(pad,key,kn);
    for(unsigned i=0;i<64;i++) pad[i]^=0x36;
    sha_init(&s);sha_update(&s,pad,64);sha_update(&s,p,n);sha_final(&s,inner);
    for(unsigned i=0;i<64;i++) pad[i]^=0x36^0x5c;
    sha_init(&s);sha_update(&s,pad,64);sha_update(&s,inner,32);sha_final(&s,out);
    xauth_zero(pad,sizeof pad);xauth_zero(inner,sizeof inner);
}

static size_t put_var(uint8_t *p,uint32_t v) {
    size_t n=0;
    while(v>=128) { p[n++]=(uint8_t)(v|128u);v>>=7; }
    p[n++]=(uint8_t)v;return n;
}
/* L2: canal 1, opcode 1. Command: type=1, subtype=26, auth=3.
   Tags internos parametrizados: ainda precisam de confirmacao no dispositivo. */
size_t xauth_request(uint8_t *out,size_t cap,const uint8_t nonce[16]) {
    uint8_t inner[28];size_t len=put_var(inner,(XAUTH_REQUEST_FIELD<<3)|2u);
    inner[len++]=18;inner[len++]=0x0a;inner[len++]=16;
    memcpy(inner+len,nonce,16);len+=16;
    if(cap<8+len) return 0;
    const uint8_t head[]={1,1,8,1,16,26,26,(uint8_t)len};
    memcpy(out,head,sizeof head);memcpy(out+8,inner,len);xauth_zero(inner,sizeof inner);
    return 8+len;
}
typedef struct { const uint8_t*p;size_t n; } span;
typedef struct { uint32_t id;unsigned wire;uint64_t num;span bytes; } field;
static bool read_var(span*s,uint64_t*v) {
    *v=0;
    for(unsigned i=0;i<10;i++) {
        if(!s->n) return false;
        uint8_t b=*s->p++;s->n--;
        if(i==9 && b>1) return false;
        *v|=(uint64_t)(b&127)<<(7*i);
        if(!(b&128)) return true;
    }
    return false;
}
static bool next(span*s,field*f) {
    uint64_t tag,v;*f=(field){0};
    if(!read_var(s,&tag)||!tag||tag>UINT32_MAX||!(tag>>3)) return false;
    f->id=(uint32_t)(tag>>3);f->wire=(unsigned)(tag&7);
    size_t len;
    switch(f->wire) {
    case 0:return read_var(s,&f->num);
    case 1:len=8;break;
    case 5:len=4;break;
    case 2:if(!read_var(s,&v)||v>s->n) return false;len=(size_t)v;break;
    default:return false;
    }
    if(len>s->n) return false;
    f->bytes=(span){s->p,len};s->p+=len;s->n-=len;return true;
}
static bool extract(span s,uint32_t id,size_t exact,span*out) {
    bool seen=false;field f;
    while(s.n) {
        if(!next(&s,&f)) return false;
        if(f.id!=id) continue;
        if(seen||f.wire!=2||(exact&&f.bytes.n!=exact)) return false;
        seen=true;*out=f.bytes;
    }
    return seen;
}
xauth_result_t xauth_verify_session(const uint8_t *p,size_t n,const uint8_t key[16],const uint8_t phone[16],xauth_session_t *session) {
    if(session) xauth_zero(session,sizeof *session);
    if(n<2||p[0]!=1||p[1]!=1) return XAUTH_IGNORE;
    span s={p+2,n-2},auth={0},dev={0},nonce={0},proof={0};field f;
    uint64_t type=0,sub=0;unsigned seen=0;
    while(s.n) {
        if(!next(&s,&f)) return XAUTH_FORMAT;
        if(f.id>3) continue;
        unsigned bit=1u<<f.id;
        if(seen&bit) return XAUTH_FORMAT;
        seen|=bit;
        if(f.id==1&&f.wire==0) type=f.num;
        else if(f.id==2&&f.wire==0) sub=f.num;
        else if(f.id==3&&f.wire==2) auth=f.bytes;
        else return XAUTH_FORMAT;
    }
    if(type!=1||sub!=26) return XAUTH_IGNORE;
    if(!auth.p||!extract(auth,XAUTH_RESPONSE_FIELD,0,&dev)||
       !extract(dev,1,16,&nonce)||!extract(dev,2,32,&proof)) return XAUTH_FORMAT;
    uint8_t salt[32],prk[32],t1[32],expected[32];
    memcpy(salt,phone,16);memcpy(salt+16,nonce.p,16);
    xauth_hmac(salt,32,key,16,prk);
    static const uint8_t info[]="miwear-auth\x01";
    xauth_hmac(prk,32,info,sizeof info-1,t1);
    memcpy(salt,nonce.p,16);memcpy(salt+16,phone,16);
    xauth_hmac(t1,16,salt,32,expected);
    unsigned diff=0;
    for(unsigned i=0;i<32;i++) diff|=expected[i]^proof.p[i];
    if(!diff && session) {
        /* HKDF expand T2 = HMAC(PRK,T1 || info || 02). */
        uint8_t expand[44],t2[32];
        memcpy(expand,t1,32);memcpy(expand+32,"miwear-auth",11);expand[43]=2;
        xauth_hmac(prk,32,expand,sizeof expand,t2);
        memcpy(session->rx_key,t1,16);memcpy(session->tx_key,t1+16,16);
        memcpy(session->rx_nonce,t2,4);memcpy(session->tx_nonce,t2+4,4);
        memcpy(salt,phone,16);memcpy(salt+16,nonce.p,16);
        xauth_hmac(session->tx_key,16,salt,32,session->phone_proof);
        session->valid=true;
        xauth_zero(expand,sizeof expand);xauth_zero(t2,sizeof t2);
    }
    xauth_zero(salt,sizeof salt);xauth_zero(prk,sizeof prk);
    xauth_zero(t1,sizeof t1);xauth_zero(expected,sizeof expected);
    return diff?XAUTH_BAD_PROOF:XAUTH_VALID;
}

xauth_result_t xauth_verify(const uint8_t*p,size_t n,const uint8_t key[16],const uint8_t phone[16]) {
    return xauth_verify_session(p,n,key,phone,NULL);
}

/* Perfil de compatibilidade BLE (tipo 1 documentado em clientes iOS).
   Os campos CompanionDevice e os tags do passo final ainda precisam
   passar pelo teste fisico. Nao afirmamos que a placa executa iOS. */
#ifndef XAUTH_COMPANION_TYPE
#define XAUTH_COMPANION_TYPE 1u
#endif
#ifndef XAUTH_COMPANION_API
#define XAUTH_COMPANION_API 33u
#endif
#ifndef XAUTH_COMPANION_CAP
#define XAUTH_COMPANION_CAP 224u
#endif
#ifndef XAUTH_COMPANION_REGION
#define XAUTH_COMPANION_REGION "US"
#endif
static size_t pb_num(uint8_t*p,uint32_t fieldno,uint32_t value){
    size_t a=put_var(p,fieldno<<3);return a+put_var(p+a,value);
}
/* Proto2 float: wire type 5, IEEE-754 little endian. */
static size_t pb_float(uint8_t*p,uint32_t fieldno,float value){
    uint32_t bits;memcpy(&bits,&value,sizeof bits);
    size_t a=put_var(p,(fieldno<<3)|5u);
    for(unsigned i=0;i<4;i++)p[a+i]=(uint8_t)(bits>>(8*i));
    return a+4;
}
static size_t pb_bytes(uint8_t*p,uint32_t fieldno,const uint8_t*bytes,size_t n){
    size_t a=put_var(p,(fieldno<<3)|2);
    a+=put_var(p+a,(uint32_t)n);memcpy(p+a,bytes,n);return a+n;
}
size_t xauth_confirm(uint8_t*out,size_t cap,const xauth_session_t*s){
    if(!s->valid)return 0;
    static const uint8_t name[]="BitDogLab",region[]=XAUTH_COMPANION_REGION;
    uint8_t companion[64],sealed[68],inner[116],auth[124],nonce[12]={0};
    size_t cn=0;
    if(sizeof region>9)return 0;
    cn+=pb_num(companion+cn,1,XAUTH_COMPANION_TYPE);
    cn+=pb_float(companion+cn,2,(float)XAUTH_COMPANION_API);
    cn+=pb_bytes(companion+cn,3,name,sizeof name-1);
    cn+=pb_num(companion+cn,4,XAUTH_COMPANION_CAP);
    cn+=pb_bytes(companion+cn,5,region,sizeof region-1);
    memcpy(nonce,s->tx_nonce,4);
    if(!xaes_ccm4(s->tx_key,nonce,companion,cn,sealed,sizeof sealed)){
        xauth_zero(companion,sizeof companion);xauth_zero(nonce,sizeof nonce);return 0;
    }
    size_t in=pb_bytes(inner,1,s->phone_proof,32);
    in+=pb_bytes(inner+in,2,sealed,cn+4);
    size_t an=pb_bytes(auth,XAUTH_CONFIRM_FIELD,inner,in);
    /* Campos pequenos, o tamanho de auth ocupa um byte. */
    size_t result=0;
    if(an<128&&cap>=8+an){
        const uint8_t head[]={1,1,8,1,16,27,26,(uint8_t)an};
        memcpy(out,head,sizeof head);memcpy(out+8,auth,an);result=8+an;
    }
    xauth_zero(companion,sizeof companion);xauth_zero(sealed,sizeof sealed);
    xauth_zero(inner,sizeof inner);xauth_zero(auth,sizeof auth);xauth_zero(nonce,sizeof nonce);
    return result;
}
/* Envelope Command: type=1, subtype=2, status=100 (0 = sucesso).
   Distingue resposta de erro de mensagem malformada. Nunca considera
   bytes desconhecidos como prova de autenticacao. */
typedef struct { span payload;bool has_status;uint32_t status; } command_info_t;
static xmsg_result_t command(span s,uint32_t want_type,uint32_t want_sub,
                             uint32_t payload_field,command_info_t*out){
    field f;unsigned seen=0;uint64_t type=0,sub=0;*out=(command_info_t){0};
    while(s.n){
        if(!next(&s,&f))return XMSG_FORMAT;
        unsigned bit=f.id==1?1u:f.id==2?2u:f.id==payload_field?4u:f.id==100?8u:0u;
        if(!bit)continue;
        if(seen&bit)return XMSG_FORMAT;
        seen|=bit;
        if(f.id==1&&f.wire==0&&f.num<=UINT32_MAX)type=f.num;
        else if(f.id==2&&f.wire==0&&f.num<=UINT32_MAX)sub=f.num;
        else if(f.id==payload_field&&f.wire==2)out->payload=f.bytes;
        else if(f.id==100&&f.wire==0&&f.num<=UINT32_MAX){
            out->has_status=true;out->status=(uint32_t)f.num;
        } else return XMSG_FORMAT;
    }
    if((seen&3u)!=3u)return XMSG_FORMAT;
    if(type!=want_type||sub!=want_sub)return XMSG_OTHER;
    return out->has_status&&out->status!=0?XMSG_REJECTED:XMSG_OK;
}
/* Inspecao limitada a envelope/estrutura de Auth. Apenas valores
   publicos de tipo/subtipo/status e pequenos escalares do retorno
   1/27. Nao imprime bytes de campos binarios ou dados criptograficos. */
static void diag_fields(span s,const char*path,unsigned depth,bool detail){
    const size_t initial=s.n;
    for(unsigned i=0;s.n&&i<12;i++){
        const size_t off=initial-s.n;field f;
        if(!next(&s,&f)){
            printf("[AUTH] PB %s ERRO_OFFSET=%u\n",path,(unsigned)off);return;
        }
        bool safe_value=f.wire==0&&f.num<=UINT32_MAX&&
            ((!depth&&(f.id==1||f.id==2||f.id==100))||
             (depth&&detail&&(f.id<=3||(depth==1&&f.id==8))));
        if(safe_value)printf("[AUTH] PB %s CAMPO=%lu WIRE=0 VAL=%lu\n",path,
            (unsigned long)f.id,(unsigned long)f.num);
        else if(f.wire==0)printf("[AUTH] PB %s CAMPO=%lu WIRE=0 VAL=OCULTO\n",
            path,(unsigned long)f.id);
        else printf("[AUTH] PB %s CAMPO=%lu WIRE=%u LEN=%u\n",
            path,(unsigned long)f.id,f.wire,(unsigned)f.bytes.n);
        if(detail&&f.wire==2&&depth==0&&f.id==3)
            diag_fields(f.bytes,"AUTH",1,detail);
        else if(f.wire==2&&depth==1&&f.id==XAUTH_CONFIRM_RESPONSE_FIELD)
            diag_fields(f.bytes,"STEP4",2,detail);
    }
    if(s.n)printf("[AUTH] PB %s LIMITE DE CAMPOS\n",path);
}
void xauth_confirm_diagnostic(const uint8_t*p,size_t n){
    if(n<2){printf("[AUTH] CONF RX LEN=%u CABECALHO INCOMPLETO\n",(unsigned)n);return;}
    printf("[AUTH] CONF RX LEN=%u CANAL=%u OPCODE=%u\n",
        (unsigned)n,(unsigned)p[0],(unsigned)p[1]);
    if(p[0]!=1||p[1]!=1)return;
    command_info_t c;
    xmsg_result_t res=command((span){p+2,n-2},1,27,3,&c);
    /* Somente a resposta 1/27 e inspecionada em profundidade. */
    diag_fields((span){p+2,n-2},"ROOT",0,res==XMSG_OK||res==XMSG_REJECTED);
}
xmsg_result_t xauth_confirm_response(const uint8_t*p,size_t n,xauth_confirm_t*r){
    *r=(xauth_confirm_t){0};
    if(n<2||p[0]!=1||p[1]!=1)return XMSG_OTHER;
    command_info_t c;field f;
    xmsg_result_t res=command((span){p+2,n-2},1,27,3,&c);
    r->has_status=c.has_status;r->status=c.status;
    if(res!=XMSG_OK)return res;
    r->has_auth=c.payload.p!=NULL;
    /* Account.status=8 e DeviceConfirm=33, segundo wear_account.proto.
       O campo 3 observado na pulseira nao esta definido nesse Account.
       Nao infira sucesso nem o significado desse valor. */
    span auth=c.payload,step4={0};
    while(auth.n){
        if(!next(&auth,&f))return XMSG_FORMAT;
        if(f.id==8){
            if(r->has_account_status||f.wire!=0||f.num>UINT32_MAX)return XMSG_FORMAT;
            r->has_account_status=true;r->account_status=(uint32_t)f.num;
            continue;
        }
        if(f.id==3&&f.wire==0&&f.num<=UINT32_MAX){
            if(r->has_unknown3)return XMSG_FORMAT;
            r->has_unknown3=true;r->unknown3=(uint32_t)f.num;
            continue;
        }
        if(f.id!=XAUTH_CONFIRM_RESPONSE_FIELD)continue;
        if(r->known_step4||f.wire!=2)return XMSG_FORMAT;
        r->known_step4=true;step4=f.bytes;
    }
    if(r->has_account_status&&r->account_status!=0)return XMSG_REJECTED;
    if(!r->known_step4)return XMSG_UNCONFIRMED;
    unsigned seen=0;
    while(step4.n){
        if(!next(&step4,&f))return XMSG_FORMAT;
        if(f.id>3)continue;
        unsigned bit=1u<<f.id;
        if((seen&bit)||f.wire!=0||f.num>UINT32_MAX)return XMSG_FORMAT;
        seen|=bit;
        if(f.id==1){if(f.num>1)return XMSG_FORMAT;r->has_field1=true;r->field1=(uint32_t)f.num;}
        if(f.id==2){r->has_capability=true;r->capability=(uint32_t)f.num;}
        if(f.id==3){r->has_capability2=true;r->capability2=(uint32_t)f.num;}
    }
    return r->has_field1?XMSG_OK:XMSG_FORMAT;
}
size_t xauth_battery_command(uint8_t*out,size_t cap,const xauth_session_t*s){
    if(cap<6||!s->valid)return 0;
    const uint8_t plain[]={8,2,16,1};
    out[0]=1;out[1]=2;xaes_xiaomi_ctr(s->tx_key,plain,out+2,sizeof plain);return 6;
}
xmsg_result_t xauth_battery_response(const uint8_t*p,size_t n,const xauth_session_t*s,uint8_t *percent){
    if(n<2||p[0]!=1||p[1]!=2)return XMSG_OTHER;
    uint8_t plain[512];
    if(!s->valid||n-2>sizeof plain)return XMSG_FORMAT;
    xaes_xiaomi_ctr(s->rx_key,p+2,plain,n-2);
    command_info_t c;span power,bat;field f;bool found=false;uint8_t value=0;
    xmsg_result_t res=command((span){plain,n-2},2,1,4,&c);
    span sys=c.payload;
    if(res==XMSG_OK){
        if(!sys.p||!extract(sys,2,0,&power)||!extract(power,1,0,&bat))res=XMSG_FORMAT;
        else {
            while(bat.n){
                if(!next(&bat,&f)){res=XMSG_FORMAT;break;}
                if(f.id!=1)continue;
                if(found||f.wire!=0||f.num>100){res=XMSG_FORMAT;break;}
                value=(uint8_t)f.num;found=true;
            }
            if(!found)res=XMSG_FORMAT;
        }
    }
    if(res==XMSG_OK)*percent=value;
    xauth_zero(plain,sizeof plain);
    return res;
}

/* Comandos sem payload: Health type 8, subtype 45/46.
   Mesmo canal L2 criptografado e CTR ja testados com bateria. */
size_t xauth_health_command(uint8_t*out,size_t cap,const xauth_session_t*s,bool enable){
    if(cap<6||!s->valid)return 0;
    const uint8_t plain[]={8,8,16,enable?45:46};
    out[0]=1;out[1]=2;xaes_xiaomi_ctr(s->tx_key,plain,out+2,sizeof plain);
    return 6;
}
xmsg_result_t xauth_health_response(const uint8_t*p,size_t n,const xauth_session_t*s,xhealth_msg_t*r){
    *r=(xhealth_msg_t){0};
    if(n<2||p[0]!=1||p[1]!=2)return XMSG_OTHER;
    uint8_t plain[512];
    if(!s->valid||n-2>sizeof plain)return XMSG_FORMAT;
    xaes_xiaomi_ctr(s->rx_key,p+2,plain,n-2);
    command_info_t c; xmsg_result_t res=XMSG_OTHER;
    for(uint32_t sub=45;sub<=47;sub++){
        res=command((span){plain,n-2},8,sub,10,&c);
        if(res==XMSG_OTHER)continue;
        r->subtype=sub;r->has_status=c.has_status;r->status=c.status;
        if(res!=XMSG_OK||sub!=47)break;
        span stats={0};field f;
        if(!c.payload.p||!extract(c.payload,39,0,&stats)){
            res=XMSG_FORMAT;break;
        }
        while(stats.n){
            if(!next(&stats,&f)){res=XMSG_FORMAT;break;}
            unsigned bit=f.id==1?XSTAT_STEPS:f.id==2?XSTAT_CALORIES:
                f.id==4?XSTAT_HEART:f.id==6?XSTAT_STANDING:0;
            if(!bit)continue;
            if((r->stats.present&bit)||f.wire!=0||f.num>UINT32_MAX){res=XMSG_FORMAT;break;}
            r->stats.present|=bit;
            uint32_t v=(uint32_t)f.num;
            if(f.id==1)r->stats.steps=v;
            if(f.id==2)r->stats.calories=v;
            if(f.id==4)r->stats.heart_rate=v;
            if(f.id==6)r->stats.standing_hours=v;
        }
        if(!r->stats.present)res=XMSG_FORMAT;
        break;
    }
    if(res!=XMSG_OK)r->stats=(xstats_t){0};
    xauth_zero(plain,sizeof plain);return res;
}

/* Alguns firmwares enviam eventos espontaneos depois do DeviceConfirm.
   Inspecionar somente metadados: nao presumir semantica de campos
   desconhecidos e nunca mostrar bytes de campos length-delimited. */
bool xauth_l2_diagnostic(const uint8_t*p,size_t n,const xauth_session_t*s,uint8_t seq,xl2_info_t*info){
    *info=(xl2_info_t){0};
    if(n<2){printf("[L2] SEQ=%u LEN=%u CABECALHO CURTO\n",(unsigned)seq,(unsigned)n);return false;}
    printf("[L2] SEQ=%u LEN=%u CANAL=%u OPCODE=%u\n",(unsigned)seq,(unsigned)n,(unsigned)p[0],(unsigned)p[1]);
    if(p[0]!=1||(p[1]!=1&&p[1]!=2)||!s->valid||n-2>512)return false;
    uint8_t plain[512];span src={p+2,n-2};
    if(p[1]==2){xaes_xiaomi_ctr(s->rx_key,p+2,plain,n-2);src.p=plain;}
    span walk=src;field f;unsigned seen=0;bool valid=true;
    while(walk.n){
        if(!next(&walk,&f)){valid=false;break;}
        unsigned bit=f.id==1?1u:f.id==2?2u:f.id==100?4u:0;
        if(!bit)continue;
        if((seen&bit)||f.wire!=0||f.num>UINT32_MAX){valid=false;break;}
        seen|=bit;
        if(f.id==1)info->type=(uint32_t)f.num;
        else if(f.id==2)info->subtype=(uint32_t)f.num;
        else {info->has_status=true;info->status=(uint32_t)f.num;}
    }
    if((seen&3u)!=3u)valid=false;
    if(valid){
        printf("[L2] SEQ=%u TIPO=%lu SUBTIPO=%lu STATUS100=%s%lu\n",
            (unsigned)seq,(unsigned long)info->type,(unsigned long)info->subtype,
            info->has_status?"":"AUSENTE/",(unsigned long)info->status);
        /* O diagnostico de estrutura de nivel 1 nao mostra dados.
           Campos binarios podem ser strings/bytes, nao fazer recursao cega. */
        unsigned count=0;
        while(src.n&&count++<20&&next(&src,&f)){
            if(f.id==1||f.id==2||f.id==100)continue;
            if(f.wire==0)printf("[L2] ROOT CAMPO=%lu WIRE=0 VAL=OCULTO\n",(unsigned long)f.id);
            else printf("[L2] ROOT CAMPO=%lu WIRE=%u LEN=%u\n",(unsigned long)f.id,f.wire,(unsigned)f.bytes.n);
            if(info->type<=2045&&f.id==info->type+2&&f.wire==2){
                span nested=f.bytes;field g;unsigned k=0;
                while(nested.n&&k++<20&&next(&nested,&g)){
                    if(g.wire==0)printf("[L2] PAYLOAD CAMPO=%lu WIRE=0 VAL=OCULTO\n",(unsigned long)g.id);
                    else printf("[L2] PAYLOAD CAMPO=%lu WIRE=%u LEN=%u\n",(unsigned long)g.id,g.wire,(unsigned)g.bytes.n);
                }
                if(nested.n)puts("[L2] PAYLOAD PARCIAL");
            }
        }
        if(src.n)puts("[L2] ROOT PARCIAL");
    } else puts("[L2] ENVELOPE NAO RECONHECIDO");
    xauth_zero(plain,sizeof plain);
    if(!valid)*info=(xl2_info_t){0};
    return valid;
}
size_t xauth_device_state_command(uint8_t*out,size_t cap,const xauth_session_t*s){
    if(cap<6||!s->valid)return 0;
    const uint8_t plain[]={8,2,16,78};
    out[0]=1;out[1]=2;xaes_xiaomi_ctr(s->tx_key,plain,out+2,sizeof plain);return 6;
}
xmsg_result_t xauth_device_state_response(const uint8_t*p,size_t n,const xauth_session_t*s,xdevice_state_t*r){
    *r=(xdevice_state_t){0};
    if(n<2||p[0]!=1||p[1]!=2)return XMSG_OTHER;
    uint8_t plain[512];
    if(!s->valid||n-2>sizeof plain)return XMSG_FORMAT;
    xaes_xiaomi_ctr(s->rx_key,p+2,plain,n-2);
    command_info_t c;span st={0};field f;
    xmsg_result_t res=command((span){plain,n-2},2,78,4,&c);
    r->status=c.status;r->has_status=c.has_status;
    if(res==XMSG_OK){
        if(!c.payload.p||!extract(c.payload,48,0,&st))res=XMSG_FORMAT;
        while(res==XMSG_OK&&st.n){
            if(!next(&st,&f)){res=XMSG_FORMAT;break;}
            if(f.id<1||f.id>4)continue;
            unsigned bit=1u<<(f.id-1);
            if((r->present&bit)||f.wire!=0||f.num>UINT32_MAX){res=XMSG_FORMAT;break;}
            r->present|=bit;r->field[f.id-1]=(uint32_t)f.num;
        }
    }
    if(res!=XMSG_OK)r->present=0;
    xauth_zero(plain,sizeof plain);return res;
}
