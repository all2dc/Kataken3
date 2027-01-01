// Estado da CPU original e operacoes usadas pelo codigo traduzido (ferramentas/tradutor.py).
#pragma once
#include <stdint.h>
#include <string.h>
#include <setjmp.h>
#define memcpy __builtin_memcpy        // o KallistiOS compila com -fno-builtin
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef uint64_t u64;
typedef int8_t s8;typedef int16_t s16;typedef int32_t s32;typedef int64_t s64;
#ifdef __cplusplus
extern "C" {
#endif
typedef struct CPU CPU;
typedef struct{u32 pc;void(*f)(CPU*);int ponteiro;}Entrada;   // ponteiro: pode ser alvo de jalr
typedef struct{u32 end,velho;}Escrita;
struct CPU{
    u32 r[32],hi,lo,atraso,volta,cp0[32];
    s32 fatia;                     // pontos de interrupcao ate chamar ponto_
    u8 *ram,*rasc;                 // 4 MB de RAM e 1 KB de scratchpad
    u32 gc[32],gd[32];u64 gte_resto[6];   // GTE: controle e dados, na ordem da classe gte do MAME
    // Usados pelos testes
    jmp_buf fuga;u32 motivo,onde;
    Escrita *diario;u32 n_diario,n_es,semente;u64 soma_es;
};
enum{SAIU=1,ESTOURO,PERDIDO,INDIRETO,VOLTA_ERRADA,TEMPO,TRAP,DIARIO};
#define RAM_MASC 0x3fffffu
#define DIARIO_MAX 200000u
#define R(n) (c->r[n])
u32 es_le(CPU*c,u32 a,u32 n);void es_grava(CPU*c,u32 a,u32 n,u32 v);
void ponto_(CPU*c,u32 pc);void parar_(CPU*c,u32 motivo,u32 onde);
void syscall_(CPU*c,u32 pc);void break_(CPU*c,u32 pc,u32 cod);
void firmware_(CPU*c,u32 grupo);                 // T1 tem o numero da funcao
void(*procurar_(u32 pc))(CPU*);
u32 mfc2_(CPU*c,u32 n);u32 cfc2_(CPU*c,u32 n);void mtc2_(CPU*c,u32 n,u32 v);void ctc2_(CPU*c,u32 n,u32 v);void gte_(CPU*c,u32 op);
void mtc0_(CPU*c,u32 n,u32 v);void rfe_(CPU*c);
static inline void perdido_(CPU*c,u32 pc,u32 k){(void)k;parar_(c,PERDIDO,pc);}
// kuseg, kseg0 e kseg1 enxergam a mesma RAM. O resto (scratchpad e E/S) sai do caminho rapido.
static inline u8*onde_(CPU*c,u32 a){
    u32 f=a&0x1fffffffu;
    if(f<0x400000u)return c->ram+f;
    if((f&~0x3ffu)==0x1f800000u)return c->rasc+(f&0x3ffu);
    return 0;
}
#ifdef TESTE
static inline void anotar_(CPU*c,u32 a,u8*p){(void)p;
    u32 f=a&0x1ffffffcu;u8*q=onde_(c,f);
    if(c->n_diario>=DIARIO_MAX)parar_(c,DIARIO,a);
    c->diario[c->n_diario].end=f;memcpy(&c->diario[c->n_diario++].velho,q,4);
}
#else
#define anotar_(c,a,p) ((void)0)
#endif
#define LEITOR(N,T) static inline u32 L##N(CPU*c,u32 a){u8*p=onde_(c,a);if(!p||(a&(N/8-1)))return es_le(c,a,N/8);return *(volatile T*)p;}
#define ESCRITOR(N,T) static inline void S##N(CPU*c,u32 a,u32 x){u8*p=onde_(c,a);if(!p||(a&(N/8-1))){es_grava(c,a,N/8,(T)x);return;}anotar_(c,a,p);*(volatile T*)p=(T)x;}
LEITOR(8,u8) LEITOR(16,u16) LEITOR(32,u32) ESCRITOR(8,u8) ESCRITOR(16,u16) ESCRITOR(32,u32)
// l/g: acesso (le/grava) de funcoes que so tocam RAM e scratchpad (tradutor.py, lento()).
#if defined DC && !defined CONFERE
// RAM em 8C80E000 e scratchpad em 8C00E000: a mesma soma leva os dois segmentos ao lugar.
// 80xxxxxx cai em P1; 00xxxxxx e 1F8000xx caem em P0, que enxerga a mesma memoria fisica e o mesmo cache.
#define RAM_DC 0x8c80e000u
#define RASC_DC 0x8c00e000u
#define DESLOC (RAM_DC-0x80000000u)
#define RAPIDO(N,T) static inline u32 l##N(CPU*c,u32 a){(void)c;return *(volatile T*)(a+DESLOC);} static inline void g##N(CPU*c,u32 a,u32 x){(void)c;*(volatile T*)(a+DESLOC)=(T)x;}
RAPIDO(8,u8) RAPIDO(16,u16) RAPIDO(32,u32)
#elif defined TESTE
#define l8 L8
#define l16 L16
#define l32 L32
#define g8(c,a,x) S8(c,a,x)
#define g16(c,a,x) S16(c,a,x)
#define g32(c,a,x) S32(c,a,x)
#else
// Fora do Dreamcast (ou com CONFERE), um acesso rapido fora da RAM e do scratchpad para o programa: a funcao precisa entrar em lento().
void fora_(CPU*c,u32 a,const char*f);
#define CONF(N,T) static inline u32 l##N##_(CPU*c,u32 a,const char*f){if(!onde_(c,a)||(a&(N/8-1)))fora_(c,a,f);return L##N(c,a);} static inline void g##N##_(CPU*c,u32 a,u32 x,const char*f){if(!onde_(c,a)||(a&(N/8-1)))fora_(c,a,f);S##N(c,a,x);}
CONF(8,u8) CONF(16,u16) CONF(32,u32)
#define l8(c,a) l8_(c,a,__func__)
#define l16(c,a) l16_(c,a,__func__)
#define l32(c,a) l32_(c,a,__func__)
#define g8(c,a,x) g8_(c,a,x,__func__)
#define g16(c,a,x) g16_(c,a,x,__func__)
#define g32(c,a,x) g32_(c,a,x,__func__)
#endif
#ifdef TESTE
static inline u32 soma_(CPU*c,u32 pc,u32 x,u32 y){u32 z=x+y;if(((x^z)&(y^z))>>31)parar_(c,ESTOURO,pc);return z;}
static inline u32 sub_(CPU*c,u32 pc,u32 x,u32 y){u32 z=x-y;if(((x^y)&(x^z))>>31)parar_(c,ESTOURO,pc);return z;}
#else
#define soma_(c,pc,x,y) ((x)+(y))      // ADD so difere de ADDU quando estoura, e ai o jogo original pararia
#define sub_(c,pc,x,y) ((x)-(y))
#endif
static inline u32 lwl_(CPU*c,u32 a,u32 x){u32 k=(a&3)*8,y=L32(c,a&~3u);return k==24?y:(x&(0xffffffu>>k))|(y<<(24-k));}
static inline u32 lwr_(CPU*c,u32 a,u32 x){u32 k=(a&3)*8,y=L32(c,a&~3u);return k?(x&~(0xffffffffu>>k))|(y>>k):y;}
static inline void swl_(CPU*c,u32 a,u32 x){u32 k=(a&3)*8,b=a&~3u;S32(c,b,k==24?x:(L32(c,b)&(0xffffff00u<<k))|(x>>(24-k)));}
static inline void swr_(CPU*c,u32 a,u32 x){u32 k=(a&3)*8,b=a&~3u;S32(c,b,k?(L32(c,b)&((1u<<k)-1))|(x<<k):x);}
#define mult_(hi_,lo_,x,y) do{u64 p_=(u64)((s64)(s32)(x)*(s32)(y));lo_=(u32)p_;hi_=(u32)(p_>>32);}while(0)
#define multu_(hi_,lo_,x,y) do{u64 p_=(u64)(x)*(y);lo_=(u32)p_;hi_=(u32)(p_>>32);}while(0)
#define div_(hi_,lo_,a_,b_) do{u32 x_=a_,y_=b_;\
    if(!y_){lo_=(s32)x_<0?1u:~0u;hi_=x_;}else if(x_==0x80000000u&&y_==~0u){lo_=x_;hi_=0;}\
    else{lo_=(u32)((s32)x_/(s32)y_);hi_=x_-lo_*y_;}}while(0)
#define divu_(hi_,lo_,a_,b_) do{u32 x_=a_,y_=b_;if(!y_){lo_=~0u;hi_=x_;}else{lo_=x_/y_;hi_=x_-lo_*y_;}}while(0)
#include "gte_rapido.h"
#ifdef TESTE
#define PONTO(c,pc) do{if(--(c)->fatia<0)ponto_(c,pc);}while(0)
#define VOLTA(c,k) do{(c)->volta=(k);return;}while(0)
#define ANTES_(c,ret) PONTO(c,ret)     // limita a recursao com entradas aleatorias
#define CONF_VOLTA(c,ret) if((c)->volta!=(ret))parar_(c,VOLTA_ERRADA,ret)
#define FIRMWARE(c,k) do{firmware_(c,k);(c)->volta=R(31);return;}while(0)
#else
#ifdef LIVRE
// Jogo livre: fatia = unidades de tempo virtual ate o proximo evento. Na espera do laco principal (801BBC28) sempre chama, para saltar ate ele.
#define ESPERA_(pc) ((pc)>=0x801bbc28u&&(pc)<0x801bbc78u)
#define PONTO(c,pc) do{if(__builtin_expect(((c)->fatia-=40)<0,0)||ESPERA_(pc))ponto_(c,pc);}while(0)
#else
#define PONTO(c,pc) do{if(__builtin_expect((c)->fatia<0,0))ponto_(c,pc);}while(0)   // fatia<0: ha interrupcao a entregar
#endif
#define VOLTA(c,k) return
#define ANTES_(c,ret) ((void)0)
#define CONF_VOLTA(c,ret) ((void)0)
#define FIRMWARE(c,k) do{firmware_(c,k);return;}while(0)
#endif
#define CAUDA(c,f) do{f(c);return;}while(0)
// O ponto vem depois da chamada: o laco de espera em 801BBC28 e interrompido entre os dois geradores.
#define CHAMA(c,f,ret) do{ANTES_(c,ret);f(c);CONF_VOLTA(c,ret);PONTO(c,ret);}while(0)
#define INDIRETA(c,k,ret,pc) do{void(*q_)(CPU*)=procurar_(k);if(!q_)parar_(c,INDIRETO,pc);CHAMA(c,q_,ret);}while(0)
#ifdef __cplusplus
}
#endif
