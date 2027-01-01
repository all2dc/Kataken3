// Contem trechos adaptados do MAME (src/devices/cpu/psx/gte.cpp), Copyright (c) 2003-2013 smf.
// SPDX-License-Identifier: MIT AND BSD-3-Clause (terceiros/gte/BSD-3-Clause.txt)
// GTE especializado para as instrucoes que o jogo usa. Mesmos resultados do MAME, exceto FLAG (gc[31]), que so
// uma funcao do jogo le; nela o tradutor emite gte_.
static inline u32 mfc2(CPU*c,u32 n){
    if(n==1||n==3||n==5||(n>=8&&n<=11))return (u32)(s32)(s16)c->gd[n];
    if(n==7||(n>=16&&n<=19))return (u16)c->gd[n];
    if(n==15)return c->gd[14];
    if(n==28||n==29)return mfc2_(c,n);
    return c->gd[n];}
static inline void mtc2(CPU*c,u32 n,u32 v){
    if(n==15||n==28||n>=30){mtc2_(c,n,v);return;}
    c->gd[n]=v;}
static inline void ctc2(CPU*c,u32 n,u32 v){
    if(n==31){ctc2_(c,n,v);return;}
    c->gc[n]=n==4||n==12||n==20||n==26||n==27||n==29||n==30?(u32)(s32)(s16)v:v;}
// NCLIP: identidade do determinante, modulo 2^32
static inline void gte_1400006(CPU*c){const s16*s=(const s16*)(c->gd+12);
    c->gd[24]=(u32)(s[2]-s[0])*(u32)(s[5]-s[1])-(u32)(s[4]-s[0])*(u32)(s[3]-s[1]);}
void gte_0280030(CPU*c);void gte_0180001(CPU*c);void gte_198003d(CPU*c);void gte_190003d(CPU*c);void gte_118043f(CPU*c);void gte_108041b(CPU*c);
void gte_0486012(CPU*c);void gte_041e012(CPU*c);void gte_049e012(CPU*c);void gte_0a00428(CPU*c);void gte_0a80428(CPU*c);void gte_178000c(CPU*c);void gte_170000c(CPU*c);
