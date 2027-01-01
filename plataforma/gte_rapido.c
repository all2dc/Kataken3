// Contem trechos adaptados do MAME (src/devices/cpu/psx/gte.cpp), Copyright (c) 2003-2013 smf.
// SPDX-License-Identifier: MIT AND BSD-3-Clause (terceiros/gte/BSD-3-Clause.txt)
// Ver gte_rapido.h. As matrizes (gc[0..4], gc[8..12], gc[16..20]) e os vetores (gd[0..5]) ja sao tres s16 seguidos por linha.
#include "mips.h"
#define LIM(v,a,b) ((v)<(a)?(a):(v)>(b)?(b):(v))
#define IRL(v) LIM(v,-0x8000,0x7fff)
#define IRP(v) LIM(v,0,0x7fff)
#define POE16(p,v) (*(s16*)&(p)=(s16)(v))
typedef struct{s32 a;u32 b;}Par;
#ifdef __sh__
// Soma de tres produtos em 64 bits
static inline Par linha(const s16*m,const s16*v){Par p;
    __asm__("clrmac\n\tmac.w @%2+,@%3+\n\tmac.w @%2+,@%3+\n\tmac.w @%2+,@%3+\n\tsts mach,%0\n\tsts macl,%1":"=r"(p.a),"=r"(p.b),"+r"(m),"+r"(v)::"mach","macl","memory");return p;}
#else
static inline Par linha(const s16*m,const s16*v){s64 s=(s64)m[0]*v[0]+(s64)m[1]*v[1]+(s64)m[2]*v[2];Par p={(s32)(s>>32),(u32)s};return p;}
#endif
static inline s32 d12(Par p){return (s32)((u32)p.a<<20|p.b>>12);}
static const u8 inv[257]={
0xff,0xfd,0xfb,0xf9,0xf7,0xf5,0xf3,0xf1,0xef,0xee,0xec,0xea,0xe8,0xe6,0xe4,0xe3,0xe1,0xdf,0xdd,0xdc,0xda,0xd8,0xd6,0xd5,0xd3,0xd1,0xd0,0xce,0xcd,0xcb,0xc9,0xc8,
0xc6,0xc5,0xc3,0xc1,0xc0,0xbe,0xbd,0xbb,0xba,0xb8,0xb7,0xb5,0xb4,0xb2,0xb1,0xb0,0xae,0xad,0xab,0xaa,0xa9,0xa7,0xa6,0xa4,0xa3,0xa2,0xa0,0x9f,0x9e,0x9c,0x9b,0x9a,
0x99,0x97,0x96,0x95,0x94,0x92,0x91,0x90,0x8f,0x8d,0x8c,0x8b,0x8a,0x89,0x87,0x86,0x85,0x84,0x83,0x82,0x81,0x7f,0x7e,0x7d,0x7c,0x7b,0x7a,0x79,0x78,0x77,0x75,0x74,
0x73,0x72,0x71,0x70,0x6f,0x6e,0x6d,0x6c,0x6b,0x6a,0x69,0x68,0x67,0x66,0x65,0x64,0x63,0x62,0x61,0x60,0x5f,0x5e,0x5d,0x5d,0x5c,0x5b,0x5a,0x59,0x58,0x57,0x56,0x55,
0x54,0x53,0x53,0x52,0x51,0x50,0x4f,0x4e,0x4d,0x4d,0x4c,0x4b,0x4a,0x49,0x48,0x48,0x47,0x46,0x45,0x44,0x43,0x43,0x42,0x41,0x40,0x3f,0x3f,0x3e,0x3d,0x3c,0x3c,0x3b,
0x3a,0x39,0x39,0x38,0x37,0x36,0x36,0x35,0x34,0x33,0x33,0x32,0x31,0x31,0x30,0x2f,0x2e,0x2e,0x2d,0x2c,0x2c,0x2b,0x2a,0x2a,0x29,0x28,0x28,0x27,0x26,0x26,0x25,0x24,
0x24,0x23,0x22,0x22,0x21,0x20,0x20,0x1f,0x1e,0x1e,0x1d,0x1d,0x1c,0x1b,0x1b,0x1a,0x19,0x19,0x18,0x18,0x17,0x16,0x16,0x15,0x15,0x14,0x14,0x13,0x12,0x12,0x11,0x11,
0x10,0x0f,0x0f,0x0e,0x0e,0x0d,0x0d,0x0c,0x0c,0x0b,0x0a,0x0a,0x09,0x09,0x08,0x08,0x07,0x07,0x06,0x06,0x05,0x05,0x04,0x04,0x03,0x03,0x02,0x02,0x01,0x01,0x00,0x00,0x00};
// H/SZ3 com a mesma aproximacao do GTE. d != 0 e h < 2d.
static inline s32 dividir(u32 h,u32 d){
    if(d<0x100){d<<=8;h<<=8;}if(d<0x1000){d<<=4;h<<=4;}if(d<0x4000){d<<=2;h<<=2;}if(d<0x8000){d<<=1;h<<=1;}
    s32 r2=inv[(d-0x8000+0x40)>>7]+0x101,r3=((0x80-r2*(s32)d)>>8)&0x1ffff;
    u32 rec=(u32)(r2*r3+0x80)>>8;s32 q;
#ifdef __sh__
    u32 hi;__asm__("dmulu.l %2,%3\n\tsts macl,%0\n\tsts mach,%1\n\tclrt\n\taddc %4,%0\n\taddc %5,%1\n\txtrct %1,%0":"=&r"(q),"=&r"(hi):"r"(rec),"r"(h),"r"(0x8000),"r"(0):"mach","macl","t");
#else
    q=(s32)(((u64)rec*h+0x8000)>>16);
#endif
    return q>0x1ffff?0x1ffff:q;}
// (of + ir*q) >> 16, limitado a 11 bits
static inline s32 tela(s32 ofh,u32 ofl,s32 ir,s32 q){
#ifdef __sh__
    s32 y;u32 b;__asm__("dmuls.l %2,%3\n\tsts macl,%1\n\tsts mach,%0\n\txtrct %0,%1":"=&r"(y),"=&r"(b):"r"(ir),"r"(q):"mach","macl");
    y=(s32)b+ofh;if(__builtin_expect(ofl!=0,0))y+=(s32)((((u32)ir*(u32)q&0xffff)+ofl)>>16);
#else
    s64 x=(s64)ir*q;s32 y=(s32)(x>>16)+ofh+(s32)((((u32)x&0xffff)+ofl)>>16);
#endif
    return LIM(y,-0x400,0x3ff);}
static inline void projetar(CPU*c,const s16*v,int k){
    const s16*m=(const s16*)c->gc;u32*d=c->gd,*g=c->gc;s32 q=0,x=0,y=0,z=0,ix=0,iy=0,h=(u16)g[26],oxh=(s32)g[24]>>16,oyh=(s32)g[25]>>16;u32 oxl=g[24]&0xffff,oyl=g[25]&0xffff;
    u32*sz=d+16,*sxy=d+12;
    if(k==3)*(u16*)&sz[0]=(u16)sz[3];
    else{*(u16*)&sz[0]=(u16)sz[1];*(u16*)&sz[1]=(u16)sz[2];*(u16*)&sz[2]=(u16)sz[3];sxy[0]=sxy[1];sxy[1]=sxy[2];sxy+=2;sz+=2;}
    do{
        x=(s32)g[5]+d12(linha(m,v));y=(s32)g[6]+d12(linha(m+3,v));z=(s32)g[7]+d12(linha(m+6,v));v+=4;
        s32 s=LIM(z,0,0xffff);ix=IRL(x);iy=IRL(y);*(u16*)++sz=(u16)s;
        q=h<2*s?dividir((u32)h,(u32)s):0x1ffff;
        s32 a=tela(oxh,oxl,ix,q),b=tela(oyh,oyl,iy,q);*sxy++=(u16)a|(u32)b<<16;
    }while(--k);
    d[25]=x;d[26]=y;d[27]=z;POE16(d[9],ix);POE16(d[10],iy);POE16(d[11],IRL(z));
    s64 a=(s64)(s32)g[28]+(s64)(s16)g[27]*q;s32 e=(s32)(a>>12);d[24]=(u32)a;POE16(d[8],LIM(e,0,0x1000));}
void gte_0180001(CPU*c){projetar(c,(s16*)c->gd,1);}
void gte_0280030(CPU*c){projetar(c,(s16*)c->gd,3);}
static inline void cor(CPU*c,s32 a,s32 b,s32 e){u32*d=c->gd;a>>=4;b>>=4;e>>=4;
    d[20]=d[21];d[21]=d[22];d[22]=(u32)LIM(a,0,255)|(u32)LIM(b,0,255)<<8|(u32)LIM(e,0,255)<<16|(d[6]&0xff000000u);}
#define FIM3(x,y,z,I) do{s32 x_=x,y_=y,z_=z;c->gd[25]=x_;c->gd[26]=y_;c->gd[27]=z_;POE16(c->gd[9],I(x_));POE16(c->gd[10],I(y_));POE16(c->gd[11],I(z_));}while(0)
#define IR(n) ((s32)(s16)c->gd[8+(n)])
static inline void gpf(CPU*c,int sf){s32 k=IR(0),x=k*IR(1)>>sf,y=k*IR(2)>>sf,z=k*IR(3)>>sf;FIM3(x,y,z,IRL);cor(c,x,y,z);}
void gte_198003d(CPU*c){gpf(c,12);}
void gte_190003d(CPU*c){gpf(c,0);}
static inline void sqr(CPU*c,int sf){s32 x=IR(1),y=IR(2),z=IR(3);FIM3(x*x>>sf,y*y>>sf,z*z>>sf,IRP);}
void gte_0a00428(CPU*c){sqr(c,0);}
void gte_0a80428(CPU*c){sqr(c,12);}
static inline void op_(CPU*c,int sf){s32 a=(s16)c->gc[0],b=(s16)c->gc[2],e=(s16)c->gc[4],x=IR(1),y=IR(2),z=IR(3);FIM3((b*z-e*y)>>sf,(e*x-a*z)>>sf,(a*y-b*x)>>sf,IRL);}
void gte_178000c(CPU*c){op_(c,12);}
void gte_170000c(CPU*c){op_(c,0);}
// MVMVA com a matriz de rotacao e sem translacao; v3 e o vetor IR
static inline void mvmva(CPU*c,const s16*v,int sf){const s16*m=(const s16*)c->gc;Par x=linha(m,v),y=linha(m+3,v),z=linha(m+6,v);
    if(sf)FIM3(d12(x),d12(y),d12(z),IRL);else FIM3((s32)x.b,(s32)y.b,(s32)z.b,IRL);}
void gte_0486012(CPU*c){mvmva(c,(s16*)c->gd,1);}
void gte_049e012(CPU*c){s16 v[3]={IR(1),IR(2),IR(3)};mvmva(c,v,1);}
void gte_041e012(CPU*c){s16 v[3]={IR(1),IR(2),IR(3)};mvmva(c,v,0);}
// NCCS/NCCT: luz, cor da luz e cor do poligono (sf=1, lm=1)
static inline void nccs(CPU*c,const s16*v,int k){const s16*l=(const s16*)(c->gc+8),*m=(const s16*)(c->gc+16);u32 r=c->gd[6];s32 x,y,z,R_=(r&255)<<4,G_=(r>>4)&0xff0,B_=(r>>12)&0xff0;s16 i[4];
    do{x=d12(linha(l,v));y=d12(linha(l+3,v));z=d12(linha(l+6,v));v+=4;i[0]=(s16)IRP(x);i[1]=(s16)IRP(y);i[2]=(s16)IRP(z);
        x=(s32)c->gc[13]+d12(linha(m,i));y=(s32)c->gc[14]+d12(linha(m+3,i));z=(s32)c->gc[15]+d12(linha(m+6,i));
        x=R_*IRP(x)>>12;y=G_*IRP(y)>>12;z=B_*IRP(z)>>12;cor(c,x,y,z);}while(--k);
    FIM3(x,y,z,IRP);}
void gte_108041b(CPU*c){nccs(c,(s16*)c->gd,1);}
void gte_118043f(CPU*c){nccs(c,(s16*)c->gd,3);}
