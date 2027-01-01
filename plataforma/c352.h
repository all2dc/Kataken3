// Contem trechos adaptados do MAME (src/devices/sound/c352.cpp e c352.h), Copyright (c) R. Belmont, superctr.
// SPDX-License-Identifier: MIT AND BSD-3-Clause (terceiros/c352/BSD-3-Clause.txt)
// Namco C352: 32 vozes de 8 bits (linear ou mu-law), 88.200 amostras por segundo. Regras conforme o nucleo do MAME (BSD-3, R. Belmont e superctr).
#ifndef C352_H
#define C352_H
#include <stdint.h>
typedef struct{uint32_t pos;int16_t am;uint16_t r[8];}Voz;   // r: volume frente, volume tras, frequencia, sinais, banco, inicio, fim, laco
enum{V_VOL,V_TRAS,V_FREQ,V_SINAIS,V_BANCO,V_INICIO,V_FIM,V_LACO};
enum{OCUPADA=0x8000,LIGA=0x4000,DESLIGA=0x2000,LACOU=0x800,FASE_E=0x100,FASE_D=0x80,VOLTANDO=0x40,LIGADA=0x20,RUIDO=0x10,MULAW=8,SEM_FILTRO=4,LACO=2,REVERSA=1};
extern Voz vozes[32];
void c352_zerar(void);
#endif
