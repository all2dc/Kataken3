// Plataforma do jogo livre: firmware, interrupcoes, DMA, temporizador e processador auxiliar.
#pragma once
#include "mips.h"
// Dados: programa descomprimido, ROM principal e bancos. ler_banco copia n bytes do banco para o destino.
typedef struct{const u8*jogo;u32 tam_jogo;const u8*rom;const u8*h8;u8 eeprom[0x2000];}Dados;extern u32 eeprom_em,liberar;
extern Dados dados;
extern u16 entradas[2],sistema;extern u32 fichas[2];u64 h8_clocks(void);      // entradas: 8000 start, 2000 cima, 1000 baixo, 0800 esq, 0400 dir, 0200.. botoes
extern void(*ver_dma)(CPU*,u32,u32,u32,u32);u32 em_irq_(void);
extern u32 quadros,ult_ponto[8],ult_es[8];extern u8 h8ram[0x10000];
// Fornecidos por cada plataforma
void ler_banco(u8*d,u32 origem,u32 n);
void ler_rom(u8*d,u32 origem,u32 n);                      // ROM principal de 4 MB
void quadro_(CPU*c);                                      // chamado a cada vblank, antes da interrupcao
void data_(int*t);                                        // segundo, minuto, hora, dia da semana, dia, mes, ano (dois digitos)
void falha_(CPU*c,const char*q,u32 a,u32 v);
void aviso_(const char*q,u32 a,u32 v);
// GPU
void gpu_gp0(const u32*w,u32 n);void gpu_gp1(u32 v);u32 gpu_estado(void);u32 gpu_ler(void);
void gpu_lista(CPU*c,u32 a);void gpu_tela(u32*x,u32*y,u32*l,u32*h);
typedef struct{u32 estado,tx,ty,abr,tp,mascara,op,info,dx,dy,hx1,hx2,vy1,vy2;s32 jmx,jmy,jox,joy,x1,y1,x2,y2,ox,oy;u32 prims,pixels,envios,copias,preenche,ciclos;}Gpu;
extern Gpu gpu;extern int gpu_pula;extern u16 vram[1024*1024];
void iniciar(CPU*c);                                      // nao volta: entra em 80010000
