// Apoio ao programa do H8 traduzido por ferramentas/h8c.py. k = ciclos do bloco ja gastos quando o acesso acontece.
#include "h8.h"
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef int8_t s8;typedef int16_t s16;typedef int32_t s32;
#define E(i) h->er[i]
#define M16(a) (*(u16*)(h->ram+(a)))
void h8_um(H8*h);                                                    // interpreta a instrucao em h->pc e forca a volta ao laco principal
u32 h8_lento_l(H8*h,u32 a,int n,int k);void h8_lento_s(H8*h,u32 a,int n,u32 v,int k);
#define INT_(x,n) ((x)-0xfffd00<0x221-(n))
#define I16(x) (*(u16*)(h->interna+((x)-0xfffd00)))
static inline __attribute__((always_inline)) u32 L8(H8*h,u32 a,int k){u32 x=a&0xffffff;if(x-0x80000<0x10000)return h->ram[(x&0xffff)^1];if(x<0x80000)return h->rom[x^1];if(INT_(x,1))return h->interna[(x-0xfffd00)^1];return h8_lento_l(h,x,1,k);}
static inline __attribute__((always_inline)) u32 L16(H8*h,u32 a,int k){u32 x=a&0xfffffe;if(x-0x80000<0x10000)return M16(x&0xffff);if(x<0x80000)return *(const u16*)(h->rom+x);if(INT_(x,2))return I16(x);return h8_lento_l(h,x,2,k);}
static inline u32 L32(H8*h,u32 a,int k){u32 x=a&0xfffffe;if(x-0x80000<0xfffe){u16*p=&M16(x&0xffff);return (u32)p[0]<<16|p[1];}if(x<0x7fffe){const u16*p=(const u16*)(h->rom+x);return (u32)p[0]<<16|p[1];}if(INT_(x,4))return (u32)I16(x)<<16|I16(x+2);return h8_lento_l(h,x,4,k);}
static inline __attribute__((always_inline)) void S8(H8*h,u32 a,u32 v,int k){u32 x=a&0xffffff;if(x-0x80000<0x10000)h->ram[(x&0xffff)^1]=(u8)v;else if(INT_(x,1))h->interna[(x-0xfffd00)^1]=(u8)v;else h8_lento_s(h,x,1,v,k);}
static inline __attribute__((always_inline)) void S16(H8*h,u32 a,u32 v,int k){u32 x=a&0xfffffe;if(x-0x80000<0x10000)M16(x&0xffff)=(u16)v;else if(INT_(x,2))I16(x)=(u16)v;else h8_lento_s(h,x,2,v,k);}
static inline void S32(H8*h,u32 a,u32 v,int k){u32 x=a&0xfffffe;if(x-0x80000<0xfffe){u16*p=&M16(x&0xffff);p[0]=(u16)(v>>16);p[1]=(u16)v;}else if(INT_(x,4)){I16(x)=(u16)(v>>16);I16(x+2)=(u16)v;}else h8_lento_s(h,x,4,v,k);}
