#include "h8.h"
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef uint64_t u64;typedef int8_t s8;typedef int16_t s16;typedef int32_t s32;
enum{C_=1,V_=2,Z_=4,N_=8,H_=32,UI_=64,I_=128};
// ---------------------------------------------------------------- perifericos (FFFF00-FFFFFF)
static const u8 base_t[4]={0x64,0x6e,0x78,0x82};        // TCR de cada canal; +1 TIOR +2 TIER +3 TSR +4 TCNT
static u32 div_t(H8*h,int k){return h->es[base_t[k]]&3;}   // clock interno dividido por 1, 2, 4 ou 8
static u32 cont_t(H8*h,int k){if(!(h->es[0x60]>>k&1))return h->base[k];return h->base[k]+(u32)((h->ciclos-h->conta[k])>>div_t(h,k));}
static void acerta_t(H8*h,int k){u32 v=cont_t(h,k);if(h->es[0x60]>>k&1){if(v>>16)h->tsr[k]|=4;u32 d=div_t(h,k);h->conta[k]+=((h->ciclos-h->conta[k])>>d)<<d;}h->base[k]=(u16)v;}
static u8 es_ler(H8*h,u32 a){
    a&=255;
    for(int k=0;k<4;k++){u32 b=base_t[k];
        if(a==b+3){acerta_t(h,k);return h->tsr[k]|0xf8;}
        if(a==b+4){acerta_t(h,k);return h->base[k]>>8;}if(a==b+5){acerta_t(h,k);return (u8)h->base[k];}}
    switch(a){
    case 0xb4:return 0x84;                                              // serial 0 (JVS): sempre pronta e muda
    case 0xbc:return h->es[0xbc]|0x84|((h->es[0xba]&0x10)?0x40:0);      // serial 1: relogio e configuracoes
    case 0xbd:{u8 v=0;for(int i=0;i<8;i++,h->rtc_i++)if(h->rtc_i<56)v|=(h->rtc[h->rtc_i>>3]>>(h->rtc_i&7)&1)<<i;return v;}
    case 0xce:return 0xff;case 0xcf:return 0xee|(h->es[0xcf]&1);        // chaves DIP desligadas
    case 0xd3:return (h->es[0xd3]&0x5f)|0xa0;
    case 0xd6:return (h->es[0xd6]&0x7f)|h->vb<<7;
    case 0xe8:return 0x80|(h->es[0xe8]&0x1f);                           // conversor analogico: sempre pronto, valor 0
    case 0xe0:case 0xe1:case 0xe2:case 0xe3:case 0xe4:case 0xe5:case 0xe6:case 0xe7:case 0xf1:return 0;
    case 0xf6:return h->irq1<<1;}
    return h->es[a];}
static void es_gravar(H8*h,u32 a,u8 v){
    a&=255;
    if(a==0x60){for(int k=0;k<4;k++){acerta_t(h,k);h->conta[k]=h->ciclos;}}
    for(int k=0;k<4;k++){u32 b=base_t[k];
        if(a==b)acerta_t(h,k);
        else if(a==b+3){acerta_t(h,k);h->tsr[k]&=v;return;}
        else if(a==b+4||a==b+5){acerta_t(h,k);h->base[k]=a==b+4?(h->base[k]&0xff)|v<<8:(h->base[k]&0xff00)|v;h->conta[k]=h->ciclos;return;}}
    if((a==0xd3&&((v^h->es[a])&1))||(a==0xd6&&((v^h->es[a])&0x20))){h->rtc_i=0;h8_data(h->rtc);}
    if(a==0xf6){h->irq1&=v>>1&1;return;}
    h->es[a]=v;}
// ---------------------------------------------------------------- memoria, ordem alta primeiro
static u8 l8(H8*h,u32 a){
    a&=0xffffff;h->ciclos+=2;
    if(a<0x80000)return h->rom[a^1];
    if(a<0x90000)return h->ram[(a&0xffff)^1];
    if(a>=0xffff20)return es_ler(h,a);
    if(a>=0xfffd00)return h->interna[(a-0xfffd00)^1];
    if(a>=0x280000&&a<0x288000){u16 v=c352_ler(a&0x7ffe);return a&1?(u8)v:v>>8;}
    if(a>=0x300000&&a<0x300004){u16 v=h8_entrada(a&2);return a&1?(u8)v:v>>8;}
    return 0xff;}
static u16 l16(H8*h,u32 a){
    a&=0xfffffe;
    if(a<0x80000){h->ciclos+=2;return h->rom[a]|h->rom[a+1]<<8;}
    if(a<0x90000){h->ciclos+=2;return h->ram[a&0xffff]|h->ram[(a&0xffff)+1]<<8;}
    if(a>=0x280000&&a<0x288000){h->ciclos+=2;return c352_ler(a&0x7ffe);}
    u16 v=l8(h,a)<<8;h->ciclos-=2;return v|l8(h,a+1);}
static u32 l32(H8*h,u32 a){u32 v=(u32)l16(h,a)<<16;return v|l16(h,a+2);}
static void s8_(H8*h,u32 a,u8 v){
    a&=0xffffff;h->ciclos+=2;
    if(a>=0x80000&&a<0x90000)h->ram[(a&0xffff)^1]=v;
    else if(a>=0xffff20)es_gravar(h,a,v);
    else if(a>=0xfffd00)h->interna[(a-0xfffd00)^1]=v;}
static void s16_(H8*h,u32 a,u16 v){
    a&=0xfffffe;
    if(a>=0x80000&&a<0x90000){h->ciclos+=2;h->ram[a&0xffff]=(u8)v;h->ram[(a&0xffff)+1]=v>>8;return;}
    if(a>=0x280000&&a<0x288000){h->ciclos+=2;c352_gravar(a&0x7ffe,v);return;}
    s8_(h,a,v>>8);h->ciclos-=2;s8_(h,a+1,(u8)v);}
static void s32_(H8*h,u32 a,u32 v){s16_(h,a,v>>16);s16_(h,a+2,(u16)v);}
uint32_t h8_ler(H8*h,uint32_t a,int n){u64 c=h->ciclos;u32 v=n==1?l8(h,a):n==2?l16(h,a):l32(h,a);h->ciclos=c;return v;}
void h8_gravar(H8*h,uint32_t a,int n,uint32_t v){u64 c=h->ciclos;if(n==1)s8_(h,a,(u8)v);else if(n==2)s16_(h,a,(u16)v);else s32_(h,a,v);h->ciclos=c;}
static u32 lm(H8*h,u32 a,int n){return n==1?l8(h,a):n==2?l16(h,a):l32(h,a);}
static void sm(H8*h,u32 a,int n,u32 v){if(n==1)s8_(h,a,(u8)v);else if(n==2)s16_(h,a,(u16)v);else s32_(h,a,v);}
// ---------------------------------------------------------------- registradores e indicadores
#define ER(i) h->er[(i)&7]
static u32 lr(H8*h,int n,u32 i){
    if(n==4)return ER(i);if(n==2)return i&8?ER(i)>>16:ER(i)&0xffff;return i&8?ER(i)&0xff:ER(i)>>8&0xff;}
static void sr(H8*h,int n,u32 i,u32 v){
    u32*r=&ER(i);if(n==4)*r=v;else if(n==2)*r=i&8?(*r&0xffff)|v<<16:(*r&0xffff0000u)|(v&0xffff);
    else *r=i&8?(*r&0xffffff00u)|(v&0xff):(*r&0xffff00ffu)|(v&0xff)<<8;}
static const u32 masc[5]={0,0xff,0xffff,0,0xffffffffu};
#define TOPO(n) (8*(n)-1)
static void f_nz(H8*h,int n,u32 v){v&=masc[n];h->ccr=(h->ccr&~(N_|Z_|V_))|(v>>TOPO(n)?N_:0)|(v?0:Z_);}
static u32 f_soma(H8*h,int n,u32 a,u32 b,u32 c,int est){    // est: Z acumulado (ADDX)
    a&=masc[n];b&=masc[n];u64 q=(u64)a+b+c;u32 v=(u32)q&masc[n];int t=TOPO(n),m=8*n-4;
    u8 k=h->ccr&(I_|UI_|16);if(v>>t)k|=N_;if(!v&&(!est||(h->ccr&Z_)))k|=Z_;if((~(a^b)&(a^v))>>t&1)k|=V_;if(q>>(8*n)&1)k|=C_;if((a^b^v)>>m&1)k|=H_;h->ccr=k;return v;}
static u32 f_sub(H8*h,int n,u32 a,u32 b,u32 c,int est){
    a&=masc[n];b&=masc[n];u64 q=(u64)a-b-c;u32 v=(u32)q&masc[n];int t=TOPO(n),m=8*n-4;
    u8 k=h->ccr&(I_|UI_|16);if(v>>t)k|=N_;if(!v&&(!est||(h->ccr&Z_)))k|=Z_;if(((a^b)&(a^v))>>t&1)k|=V_;if(q>>(8*n)&1)k|=C_;if((a^b^v)>>m&1)k|=H_;h->ccr=k;return v;}
static u32 f_inc(H8*h,int n,u32 a,u32 b){a&=masc[n];u32 v=(a+b)&masc[n];f_nz(h,n,v);
    if((b>>31?((a^b)&masc[n]&0)|((a&~v)>>TOPO(n)):(~a&v)>>TOPO(n))&1)h->ccr|=V_;return v;}
static u32 oper(H8*h,int f,int n,u32 a,u32 b,int*grava){   // 0 mov 1 add 2 cmp 3 sub 4 or 5 xor 6 and
    *grava=1;u32 v;
    switch(f){case 0:v=b;break;case 1:return f_soma(h,n,a,b,0,0);case 2:*grava=0;return f_sub(h,n,a,b,0,0);case 3:return f_sub(h,n,a,b,0,0);
    case 4:v=a|b;break;case 5:v=a^b;break;default:v=a&b;}
    f_nz(h,n,v);return v;}
static u32 desloca(H8*h,u32 op,int alt,int n,u32 v){
    int t=TOPO(n);u32 m=masc[n],c,r,o=0,cy=h->ccr&C_;v&=m;
    switch(op*2+alt){
    case 0x20:c=v>>t;r=v<<1;break;                             // SHLL
    case 0x21:c=v>>t;r=v<<1;o=(v^(v<<1))>>t&1;break;           // SHAL
    case 0x22:c=v&1;r=v>>1;break;                              // SHLR
    case 0x23:c=v&1;r=v>>1|(v&(1u<<t));break;                  // SHAR
    case 0x24:c=v>>t;r=v<<1|cy;break;                          // ROTXL
    case 0x25:c=v>>t;r=v<<1|c;break;                           // ROTL
    case 0x26:c=v&1;r=v>>1|cy<<t;break;                        // ROTXR
    default:c=v&1;r=v>>1|c<<t;}                                // ROTR
    f_nz(h,n,r);h->ccr=(h->ccr&~C_)|(c&1)|(o?V_:0);return r&m;}
static int cond(H8*h,u32 k){
    u8 f=h->ccr;int c=f&1,v=f>>1&1,z=f>>2&1,n=f>>3&1,r;
    switch(k>>1){case 0:r=1;break;case 1:r=!(c|z);break;case 2:r=!c;break;case 3:r=!z;break;case 4:r=!v;break;case 5:r=!n;break;case 6:r=!(n^v);break;default:r=!(z|(n^v));}
    return k&1?!r:r;}
static u32 bits(H8*h,u32 op,u32 alt,u32 b,u32 v,int*grava){  // op 0-3 altera/testa, 4-7 com o carry
    u32 x=v>>b&1,c=h->ccr&1;*grava=0;
    switch(op){case 0:*grava=1;return v|1u<<b;case 1:*grava=1;return v^1u<<b;case 2:*grava=1;return v&~(1u<<b);
    case 3:h->ccr=(h->ccr&~Z_)|(x?0:Z_);return v;case 4:c|=x^alt;break;case 5:c^=x^alt;break;case 6:c&=x^alt;break;
    case 7:c=x^alt;break;default:*grava=1;return (v&~(1u<<b))|(c^alt)<<b;}
    h->ccr=(h->ccr&~1)|(u8)c;return v;}
static void ilegal(H8*h,u32 w){if(!h->ilegal){h->ilegal=w|0x80000000u;h->ilegal_pc=h->pc;}h->parado=1;}
static void empurra(H8*h,u32 v){ER(7)-=4;s32_(h,ER(7),v);}
#define BUSCA() (h->pc+=2,l16(h,h->pc-2))
int h8_passo(H8*h){
    
    u32 w=BUSCA(),o=w>>8,l=w&255,x=l>>4,y=l&15,v,a;int g,n;
    switch(o){
    case 0x00:return 1;
    case 0x01:
        if(l==0x80){h->parado=1;h->pc-=0;return 1;}
        if(l==0xc0||l==0xd0){u32 q=BUSCA(),p=q>>8,s=q>>4&15,d=q&15;h->ciclos+=p==0x50||p==0x51?12:20;
            if(p==0x50){s32 r=(s8)lr(h,1,s)*(s8)lr(h,2,d);sr(h,2,d,(u32)r);h->ccr=(h->ccr&~(N_|Z_))|((r&0xffff)>>15?N_:0)|((r&0xffff)?0:Z_);return 1;}
            if(p==0x52){s32 r=(s16)lr(h,2,s)*(s16)ER(d);ER(d)=(u32)r;h->ccr=(h->ccr&~(N_|Z_))|(r<0?N_:0)|(r?0:Z_);return 1;}
            if(p==0x51){s32 e=(s8)lr(h,1,s),r=(s16)lr(h,2,d);h->ccr&=~(N_|Z_);if(!e){h->ccr|=Z_;return 1;}s32 k=r/e;if(k<0)h->ccr|=N_;sr(h,2,d,(u32)(k&0xff)|(u32)(r%e&0xff)<<8);return 1;}
            if(p==0x53){s32 e=(s16)lr(h,2,s),r=(s32)ER(d);h->ccr&=~(N_|Z_);if(!e){h->ccr|=Z_;return 1;}long long k=(long long)r/e;if(k<0)h->ccr|=N_;ER(d)=(u32)(k&0xffff)|(u32)((long long)r%e&0xffff)<<16;return 1;}
            ilegal(h,w<<16|q);return 0;}
        if(l==0xf0){u32 q=BUSCA(),p=q>>8;if(p<0x64||p>0x66){ilegal(h,w<<16|q);return 0;}v=oper(h,p-0x60,4,ER(q),ER(q>>4),&g);ER(q)=v;return 1;}
        if(l==0x00||l==0x40){u32 q=BUSCA();o=q>>8;l=q&255;x=l>>4;y=l&15;n=4;
            if(l==0x40||0){}
            if((w&255)==0x40){n=2;}          // LDC/STC .W: o CCR no byte alto
            int ccr=(w&255)==0x40;u32 st;
            switch(o){
            case 0x69:a=ER(x);st=l>>7;break;
            case 0x6d:st=l>>7;if(st){ER(x)-=n;a=ER(x);}else{a=ER(x);ER(x)+=n;}h->ciclos+=2;break;
            case 0x6f:st=l>>7;a=ER(x)+(u32)(s32)(s16)BUSCA();break;
            case 0x6b:st=l>>7;if(x&2){a=(u32)BUSCA()<<16;a|=BUSCA();}else a=(u32)(s32)(s16)BUSCA();break;
            case 0x78:{u32 q2=BUSCA();a=(u32)BUSCA()<<16;a|=BUSCA();a+=ER(x);st=q2>>7&1;y=q2&15;break;}
            default:ilegal(h,w<<16|q);return 0;}
            if(ccr){if(st)s16_(h,a,h->ccr<<8|h->ccr);else h->ccr=l16(h,a)>>8;return 1;}
            if(st){v=ER(y);f_nz(h,4,v);s32_(h,a,v);}else{v=l32(h,a);f_nz(h,4,v);ER(y)=v;}return 1;}
        ilegal(h,w);return 0;
    case 0x02:sr(h,1,y,h->ccr);return 1;case 0x03:h->ccr=(u8)lr(h,1,y);return 1;
    case 0x04:h->ccr|=l;return 1;case 0x05:h->ccr^=l;return 1;case 0x06:h->ccr&=l;return 1;case 0x07:h->ccr=(u8)l;return 1;
    case 0x08:case 0x18:case 0x1c:v=o==8?f_soma(h,1,lr(h,1,y),lr(h,1,x),0,0):f_sub(h,1,lr(h,1,y),lr(h,1,x),0,0);if(o!=0x1c)sr(h,1,y,v);return 1;
    case 0x09:case 0x19:case 0x1d:v=o==9?f_soma(h,2,lr(h,2,y),lr(h,2,x),0,0):f_sub(h,2,lr(h,2,y),lr(h,2,x),0,0);if(o!=0x1d)sr(h,2,y,v);return 1;
    case 0x0c:v=lr(h,1,x);f_nz(h,1,v);sr(h,1,y,v);return 1;case 0x0d:v=lr(h,2,x);f_nz(h,2,v);sr(h,2,y,v);return 1;
    case 0x0e:sr(h,1,y,f_soma(h,1,lr(h,1,y),lr(h,1,x),h->ccr&1,1));return 1;case 0x1e:sr(h,1,y,f_sub(h,1,lr(h,1,y),lr(h,1,x),h->ccr&1,1));return 1;
    case 0x0a:if(l&0x80)ER(y)=f_soma(h,4,ER(y),ER(x),0,0);else if(x==0)sr(h,1,y,f_inc(h,1,lr(h,1,y),1));else break;return 1;
    case 0x1a:if(l&0x80)ER(y)=f_sub(h,4,ER(y),ER(x),0,0);else if(x==0)sr(h,1,y,f_inc(h,1,lr(h,1,y),~0u));else break;return 1;
    case 0x0f:if(l&0x80){v=ER(x);f_nz(h,4,v);ER(y)=v;return 1;}
        if(x==0){u32 d=lr(h,1,y),k=0,c=h->ccr&1;if((h->ccr&H_)||(d&15)>9)k=6;if(c||d>0x99){k|=0x60;c=1;}v=d+k;f_nz(h,1,v);h->ccr=(h->ccr&~1)|(u8)c;sr(h,1,y,v);return 1;}break;
    case 0x1f:if(l&0x80){f_sub(h,4,ER(y),ER(x),0,0);return 1;}
        if(x==0){u32 d=lr(h,1,y),k=0;if(h->ccr&H_)k=0xfa;if(h->ccr&C_)k+=0xa0;v=d+k;f_nz(h,1,v);sr(h,1,y,v);return 1;}break;
    case 0x0b:case 0x1b:{u32 s=o==0x1b;switch(x){
        case 0:ER(y)+=s?-1:1;return 1;case 8:ER(y)+=s?-2:2;return 1;case 9:ER(y)+=s?-4:4;return 1;
        case 5:case 13:v=x==5?1:2;sr(h,2,y,f_inc(h,2,lr(h,2,y),s?0-v:v));return 1;
        case 7:case 15:v=x==7?1:2;ER(y)=f_inc(h,4,ER(y),s?0-v:v);return 1;}break;}
    case 0x10:case 0x11:case 0x12:case 0x13:{static const u8 t[8]={1,2,0,4,0,0,0,0};n=t[x&7];if(!n)break;sr(h,n,y,desloca(h,o,x>>3,n,lr(h,n,y)));return 1;}
    case 0x17:switch(x){
        case 0:case 1:case 3:n=x==3?4:x+1;v=~lr(h,n,y);f_nz(h,n,v);sr(h,n,y,v);return 1;
        case 8:case 9:case 11:n=x==11?4:x-7;sr(h,n,y,f_sub(h,n,0,lr(h,n,y),0,0));return 1;
        case 5:v=lr(h,2,y)&0xff;f_nz(h,2,v);sr(h,2,y,v);return 1;case 7:v=ER(y)&0xffff;f_nz(h,4,v);ER(y)=v;return 1;
        case 13:v=(u32)(s32)(s8)lr(h,2,y);f_nz(h,2,v);sr(h,2,y,v);return 1;case 15:v=(u32)(s32)(s16)ER(y);f_nz(h,4,v);ER(y)=v;return 1;}break;
    case 0x14:case 0x15:case 0x16:v=oper(h,o-0x10,1,lr(h,1,y),lr(h,1,x),&g);sr(h,1,y,v);return 1;
    case 0x64:case 0x65:case 0x66:v=oper(h,o-0x60,2,lr(h,2,y),lr(h,2,x),&g);sr(h,2,y,v);return 1;
    case 0x50:h->ciclos+=12;sr(h,2,y,lr(h,1,x)*(lr(h,2,y)&0xff));return 1;
    case 0x52:h->ciclos+=20;ER(y)=lr(h,2,x)*(ER(y)&0xffff);return 1;
    case 0x51:{h->ciclos+=12;u32 e=lr(h,1,x),r=lr(h,2,y);h->ccr=(h->ccr&~(N_|Z_))|(e>>7?N_:0)|(e?0:Z_);if(e)sr(h,2,y,(r/e&0xff)|(r%e)<<8);return 1;}
    case 0x53:{h->ciclos+=20;u32 e=lr(h,2,x),r=ER(y);h->ccr=(h->ccr&~(N_|Z_))|(e>>15?N_:0)|(e?0:Z_);if(e)ER(y)=(r/e&0xffff)|(r%e)<<16;return 1;}
    case 0x54:if(l!=0x70)break;h->pc=l32(h,ER(7))&0xffffff;ER(7)+=4;h->ciclos+=4;return 1;
    case 0x56:if(l!=0x70)break;v=l32(h,ER(7));ER(7)+=4;h->pc=v&0xffffff;h->ccr=v>>24;h->ciclos+=4;return 1;
    case 0x55:a=h->pc+(u32)(s32)(s8)l;h->ciclos+=2;empurra(h,h->pc);h->pc=a&0xffffff;return 1;
    case 0x5c:a=BUSCA();a=h->pc+(u32)(s32)(s16)a;h->ciclos+=4;empurra(h,h->pc);h->pc=a&0xffffff;return 1;
    case 0x57:empurra(h,(u32)h->ccr<<24|h->pc);h->ccr|=I_|UI_;h->pc=l32(h,0x20+(x&3)*4)&0xffffff;h->ciclos+=4;return 1;
    case 0x58:a=BUSCA();h->ciclos+=2;if(cond(h,x))h->pc=(h->pc+(u32)(s32)(s16)a)&0xffffff;return 1;
    case 0x59:h->pc=ER(x)&0xffffff;h->ciclos+=2;return 1;
    case 0x5a:a=l<<16;a|=BUSCA();h->pc=a;h->ciclos+=2;return 1;
    case 0x5b:h->pc=l32(h,l)&0xffffff;h->ciclos+=4;return 1;
    case 0x5d:a=ER(x)&0xffffff;h->ciclos+=2;empurra(h,h->pc);h->pc=a;return 1;
    case 0x5e:a=l<<16;a|=BUSCA();h->ciclos+=2;empurra(h,h->pc);h->pc=a;return 1;
    case 0x5f:a=l32(h,l)&0xffffff;h->ciclos+=2;empurra(h,h->pc);h->pc=a;return 1;
    case 0x60:case 0x61:case 0x62:case 0x63:v=bits(h,o&3,0,lr(h,1,x)&7,lr(h,1,y),&g);if(g)sr(h,1,y,v);return 1;
    case 0x67:v=bits(h,8,x>>3,x&7,lr(h,1,y),&g);sr(h,1,y,v);return 1;
    case 0x70:case 0x71:case 0x72:case 0x73:case 0x74:case 0x75:case 0x76:case 0x77:v=bits(h,o&7,x>>3,x&7,lr(h,1,y),&g);if(g)sr(h,1,y,v);return 1;
    case 0x7c:case 0x7d:case 0x7e:case 0x7f:{
        a=o<0x7e?ER(x):0xffff00|l;u32 q=BUSCA(),p=q>>8,b=p<0x70&&p!=0x67?lr(h,1,q>>4)&7:q>>4&7;v=l8(h,a);
        if(p==0x67)v=bits(h,8,q>>7&1,b,v,&g);else if((p>=0x60&&p<=0x63)||(p>=0x70&&p<=0x77))v=bits(h,p<0x70?p&3:p&7,q>>7&1,b,v,&g);else break;
        if(g)s8_(h,a,(u8)v);return 1;}
    case 0x68:case 0x69:case 0x6c:case 0x6d:case 0x6e:case 0x6f:{
        n=(o&1)+1;u32 st=l>>7;
        if(o<0x6a)a=ER(x);else if(o<0x6e){h->ciclos+=2;if(st){ER(x)-=n;a=ER(x);}else{a=ER(x);ER(x)+=n;}}else a=ER(x)+(u32)(s32)(s16)BUSCA();
        if(st){v=lr(h,n,y);f_nz(h,n,v);sm(h,a,n,v);}else{v=lm(h,a,n);f_nz(h,n,v);sr(h,n,y,v);}return 1;}
    case 0x6a:case 0x6b:{n=(o&1)+1;if(x&5)break;if(x&2){a=(u32)BUSCA()<<16;a|=BUSCA();}else a=(u32)(s32)(s16)BUSCA();
        if(x&8){v=lr(h,n,y);f_nz(h,n,v);sm(h,a,n,v);}else{v=lm(h,a,n);f_nz(h,n,v);sr(h,n,y,v);}return 1;}
    case 0x78:{u32 q=BUSCA();n=(q>>8&1)+1;a=(u32)BUSCA()<<16;a|=BUSCA();a+=ER(x);y=q&15;if((q>>8)!=0x6a&&(q>>8)!=0x6b)break;
        if(q&0x80){v=lr(h,n,y);f_nz(h,n,v);sm(h,a,n,v);}else{v=lm(h,a,n);f_nz(h,n,v);sr(h,n,y,v);}return 1;}
    case 0x79:case 0x7a:{n=o==0x79?2:4;v=BUSCA();if(n==4){v<<=16;v|=BUSCA();}if(x>6)break;v=oper(h,(int)x,n,lr(h,n,n==4?y&7:y),v,&g);if(g)sr(h,n,y,v);return 1;}
    case 0x7b:{u32 q=BUSCA();if(q!=0x598f)break;n=l==0xd4?2:1;u32 k=n==2?ER(4)&0xffff:ER(4)&0xff;while(k){s8_(h,ER(6),l8(h,ER(5)));ER(5)++;ER(6)++;k--;}if(n==2)ER(4)&=0xffff0000u;else ER(4)&=0xffffff00u;return 1;}
    default:
        if(o>=0x20&&o<0x30){v=l8(h,0xffff00|l);f_nz(h,1,v);sr(h,1,o&15,v);return 1;}
        if(o>=0x30&&o<0x40){v=lr(h,1,o&15);f_nz(h,1,v);s8_(h,0xffff00|l,(u8)v);return 1;}
        if(o>=0x40&&o<0x50){h->ciclos+=2;if(cond(h,o&15))h->pc=(h->pc+(u32)(s32)(s8)l)&0xffffff;return 1;}
        if(o>=0x80){u32 r=o&15,d=lr(h,1,r);switch(o>>4){
            case 8:v=f_soma(h,1,d,l,0,0);break;case 9:v=f_soma(h,1,d,l,h->ccr&1,1);break;case 10:f_sub(h,1,d,l,0,0);return 1;case 11:v=f_sub(h,1,d,l,h->ccr&1,1);break;
            case 12:v=oper(h,4,1,d,l,&g);break;case 13:v=oper(h,5,1,d,l,&g);break;case 14:v=oper(h,6,1,d,l,&g);break;default:v=l;f_nz(h,1,v);}
            sr(h,1,r,v);return 1;}}
    ilegal(h,w);return 0;}
// ---------------------------------------------------------------- interrupcoes e tempo
static int pendente(H8*h){
    if(h->ccr&I_)return 0;
    if(h->irq1&&(h->es[0xf5]&2)){h->irq1=0;return 13;}
    for(int k=0;k<2;k++)if(h->tsr[k]&4&&h->es[base_t[k]+2]&4)return 26+4*k;   // estouro dos canais 0 e 1
    return 0;}
void h8_vblank(H8*h,int estado){if(estado&&!h->vb)h->irq1=1;h->vb=estado;}
void h8_zerar(H8*h){
    u8*rom=h->rom,*ram=h->ram;memset(h,0,sizeof*h);h->rom=rom;h->ram=ram;h->ccr=I_;for(int k=0;k<4;k++)h->es[base_t[k]+2]=0xf8;
    h->es[0xd6]=0x50;h->pc=l32(h,0)&0xffffff;h->ciclos=0;}
#ifdef H8_TRADUZIDO
static void abre(H8*h){u8 f=h->ccr;h->fc=f&1;h->fv=f>>1&1;h->fz=f&Z_?0:1;h->fn=f&N_?0x80000000u:0;}
static void junta(H8*h){h->ccr=(h->ccr&(I_|UI_|H_|16))|(h->fc?C_:0)|(h->fv?V_:0)|(h->fz?0:Z_)|(h->fn>>31?N_:0);}
static void soma_ciclos(H8*h,int k){int g=h->gasto+k;h->ciclos+=g;h->limite-=g;h->gasto=-k;}
void h8_um(H8*h){h->ciclos+=h->gasto;h->gasto=0;h->limite=0;junta(h);h8_passo(h);abre(h);}
uint32_t h8_lento_l(H8*h,uint32_t a,int n,int k){if(a>=0xffff20||a<0xfffd00)soma_ciclos(h,k);return h8_ler(h,a,n);}
void h8_lento_s(H8*h,uint32_t a,int n,uint32_t v,int k){
    if(a>=0xffff20||a<0xfffd00)soma_ciclos(h,k);h8_gravar(h,a,n,v);if(a>=0xffff20)h->limite=-0x40000000;}     // perifericos: recalcula prazos e interrupcoes
#endif
void h8_rodar(H8*h,uint64_t ate){
    while(h->ciclos<ate&&!h->ilegal){
        // proximo estouro dos dois canais que interrompem
        u64 lim=ate;
        for(int k=0;k<2;k++){acerta_t(h,k);if(h->es[0x60]>>k&1){u64 e=h->conta[k]+((u64)(0x10000-h->base[k])<<div_t(h,k));if(e<lim)lim=e;}}
        do{
            int v=pendente(h);
            if(v){empurra(h,(u32)h->ccr<<24|h->pc);h->ccr|=I_|UI_;h->pc=l32(h,(u32)v*4)&0xffffff;h->ciclos+=8;h->parado=0;}
            if(h->parado){h->ciclos=lim;break;}
            // espera do laco principal, que le uma marca na RAM ate ela mudar: so uma interrupcao a encerra; pula voltas inteiras de 12 ciclos
            if(h->pc==0x158a&&h->ram[0x4051]&&lim>h->ciclos+24){h8_passo(h);h8_passo(h);h->ciclos+=(lim-h->ciclos-1)/12*12;continue;}
#ifdef H8_TRADUZIDO
            if(h8_tem(h->pc)){h->gasto=0;h->limite=(int)(lim-h->ciclos);abre(h);h8_traduzido(h);junta(h);h->ciclos+=h->gasto;h->gasto=0;break;}
#endif
            u8 antes=h->es[0x60];u16 b0=h->base[0],b1=h->base[1];
            h8_passo(h);
            if(antes!=h->es[0x60]||b0!=h->base[0]||b1!=h->base[1])break;     // temporizador mexido: recalcula o limite
        }while(h->ciclos<lim&&!h->ilegal);}}
