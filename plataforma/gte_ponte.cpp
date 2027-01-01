// Liga o GTE inteiro do MAME (terceiros/gte) a interface do codigo traduzido.
#include "emu.h"
#include "gte.h"
#include "mips.h"
#define G (*(gte*)c->gc)
extern "C"{
static_assert(sizeof(gte)<=256+sizeof(((CPU*)0)->gte_resto),"estado do GTE nao cabe");
u32 mfc2_(CPU*c,u32 n){return G.getcp2dr(0,n);}
u32 cfc2_(CPU*c,u32 n){return G.getcp2cr(0,n);}
void mtc2_(CPU*c,u32 n,u32 v){G.setcp2dr(0,n,v);}
void ctc2_(CPU*c,u32 n,u32 v){G.setcp2cr(0,n,v);}
void gte_(CPU*c,u32 op){G.docop2(0,(int)(op|0x4a000000u));}
}
