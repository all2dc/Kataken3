// Hitachi H8/3002 da placa System 12: nucleo H8/300H em modo avancado e so os perifericos que a ROM de som usa.
#ifndef H8_H
#define H8_H
#include <stdint.h>
typedef struct{
    uint32_t er[8],pc;uint8_t ccr;        // CCR: I UI H U N Z V C
    uint64_t ciclos;                      // tempo desde a partida, em clocks de 16,9344 MHz
    uint8_t *rom,*ram;                    // ROM de 512 KB em ordem original do arquivo; RAM compartilhada na ordem da CPU principal (troca bytes)
    uint8_t interna[0x220] __attribute__((aligned(4))),es[0x100];     // FFFD00-FFFF1F, com os bytes de cada par trocados como na RAM, e FFFF00-FFFFFF
    uint64_t conta[4];uint16_t base[4];uint8_t tsr[4];   // temporizadores
    uint8_t irq1,vb,rtc[8];uint32_t rtc_i;uint32_t ilegal,ilegal_pc;int parado;
    uint32_t fz,fn,fc,fv;int32_t gasto,limite;   // so durante o codigo traduzido: indicadores abertos e ciclos ainda nao somados
}H8;
void h8_zerar(H8*h);
void h8_rodar(H8*h,uint64_t ate);         // executa ate o contador de ciclos alcancar o valor
int  h8_passo(H8*h);                      // uma instrucao, sem interrupcoes (para os testes)
int  h8_tem(uint32_t pc);void h8_traduzido(H8*h);      // gerados (h8c.py), com -DH8_TRADUZIDO
void h8_vblank(H8*h,int estado);
uint32_t h8_ler(H8*h,uint32_t a,int n);
void h8_gravar(H8*h,uint32_t a,int n,uint32_t v);
// fornecidos pela plataforma: C352 e entradas (300000 e 300002)
uint16_t c352_ler(uint32_t a);void c352_gravar(uint32_t a,uint16_t v);
uint16_t h8_entrada(uint32_t a);void h8_data(uint8_t*sete_bcd);
#endif
