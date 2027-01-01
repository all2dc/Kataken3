#include "nucleo.h"
#include "mdec.h"
#include "h8.h"
#include "c352.h"
#include "jogo.h"
extern const Entrada entradas_jogo[];extern const int n_entradas_jogo;
Dados dados;u16 entradas[2],sistema;u32 fichas[2],quadros;u8 h8ram[0x10000];
u32 ult_ponto[8],ult_es[8];           // ultimos pontos e acessos fora de interrupcao, para diagnostico
#define TIQUES 377u                    // contagens do temporizador 1 por quadro, como no MAME
#ifndef QUADRO_UN
#define QUADRO_UN 1600000u             // relogio virtual: unidades por quadro. Folgado: o jogo tem de fechar um quadro por vblank, como na placa
#endif
static u32 rel,i_stat,i_mask,dicr,critico,gancho,rc1_alvo,rc1_armado,rc1_base,em_rc1,banco,off_dma;
static u32 madr[7],bcr[7],chcr[7],dpcr,rcm[3];static int em_irq;static jmp_buf fim_irq;
static void fw_a0(CPU*c){firmware_(c,0xa0);}
static void fw_b0(CPU*c){firmware_(c,0xb0);}
static void fw_c0(CPU*c){firmware_(c,0xc0);}
void(*procurar_(u32 pc))(CPU*){if(pc==0xa0)return fw_a0;if(pc==0xb0)return fw_b0;if(pc==0xc0)return fw_c0;int a=0,b=n_entradas_jogo-1;while(a<=b){int m=(a+b)/2;if(entradas_jogo[m].pc==pc)return entradas_jogo[m].ponteiro?entradas_jogo[m].f:0;if(entradas_jogo[m].pc<pc)a=m+1;else b=m-1;}aviso_("ponteiro sem funcao",pc,0);return 0;}
void parar_(CPU*c,u32 m,u32 o){falha_(c,"parada da traducao",m,o);}
void fora_(CPU*c,u32 a,const char*f){aviso_(f,a,0);falha_(c,"acesso rapido a E/S",a,0);}
static u32 tiques(void){return (u32)((u64)rel*TIQUES/QUADRO_UN);}
static u32 rc1(void){return quadros*TIQUES+tiques()-rc1_base;}
static void arma(CPU*c);
static void interromper(CPU*c,u32 pc){
    static CPU s;s=*c;em_irq=1;arma(c);em_rc1=!(i_stat&i_mask&1)&&(i_stat&i_mask&0x20);
    // contexto do setjmp do SDK (A0:13), que o firmware restaura antes de entregar
    R(31)=L32(c,gancho);R(29)=L32(c,gancho+4);R(30)=L32(c,gancho+8);for(int i=0;i<8;i++)R(16+i)=L32(c,gancho+12+4*i);R(28)=L32(c,gancho+44);R(2)=1;
    c->cp0[14]=pc;
    if(!setjmp(fim_irq)){f_801f1674(c);falha_(c,"despachante voltou sem B0:17",0,0);}
    memcpy(c->r,s.r,sizeof s.r);c->hi=s.hi;c->lo=s.lo;c->volta=s.volta;c->atraso=s.atraso;c->cp0[14]=s.cp0[14];em_irq=em_rc1=0;arma(c);}
// Relogio: fora de interrupcao vale rel = prazo - fatia; puxa() abre a conta e arma() recalcula o proximo evento
static u32 prazo;
static void puxa(CPU*c){if(!em_irq)rel=prazo-(u32)c->fatia;}
static void arma(CPU*c){
    if(em_irq){c->fatia=0x7fffffff;return;}
    u32 n=QUADRO_UN;if(rc1_armado){s32 t=(s32)(rc1_alvo+rc1_base-quadros*TIQUES);u32 k=t<=0?0:(u32)(((u64)t*QUADRO_UN+TIQUES-1)/TIQUES);if(k<n)n=k;}
    if((i_stat&i_mask)&&!critico&&gancho)n=0;
    prazo=n-1;c->fatia=(s32)(prazo-rel);}
static void h8_quadro(void);
static void vblank(CPU*c){h8_quadro();rel=0;quadros++;i_stat|=1;(liberar&&*(u16*)(c->ram+0x2f4b8c)<120?(void)(*(u16*)(c->ram+0x2f4b8c)=120):(void)0,quadro_(c));}
static void andar(CPU*c,u32 n){
    rel+=n;
    if(rc1_armado&&rc1()>=rc1_alvo){rc1_armado=0;rc1_base+=rc1_alvo;i_stat|=0x20;}
    if(rel>=QUADRO_UN)vblank(c);}
void ponto_(CPU*c,u32 pc){
    if(em_irq)return;
    puxa(c);rel-=40;
    {static u32 k;ult_ponto[k++&7]=pc;}
    andar(c,pc>=0x801bbc28&&pc<0x801bbc78?(rc1_armado?QUADRO_UN/64:QUADRO_UN):40);   // na espera do laco principal, pula ate o proximo evento
    arma(c);if((i_stat&i_mask)&&!critico&&gancho)interromper(c,pc);}
static u32 fatia(u32 v,u32 a,u32 n){v>>=8*(a&3);return n==4?v:v&((1u<<8*n)-1);}
static u32 junta(u32 velho,u32 a,u32 n,u32 v){u32 k=8*(a&3),m=n==4?~0u:((1u<<8*n)-1)<<k;return (velho&~m)|((v<<k)&m);}
// Processador auxiliar: o programa original do H8 roda sobre a mesma RAM compartilhada, sincronizado a cada acesso do jogo
#define H8_QUADRO 282240u              // 16.934.400 clocks por segundo / 60
static H8 h8;static u8 fichas_n[2];static u64 h8_base;
static u32 bcd(u32 v){return v/10<<4|v%10;}
void h8_data(u8*d){int t[7];data_(t);for(int i=0;i<7;i++)d[i]=(u8)bcd(t[i]);
    u64 v=0;static const u8 n[7]={8,8,8,4,8,8,8};int p=0;for(int i=0;i<7;i++){v|=(u64)d[i]<<p;p+=n[i];}for(int i=0;i<7;i++)d[i]=(u8)(v>>8*i);}
static u32 lado(u32 e){return (e&0x8000?0x80:0)|(e&0x100?0x20:0)|(e&0x200?0x10:0)|(e>>10&15);}      // start, B2, B1, cima baixo esquerda direita
u16 h8_entrada(u32 a){                 // placa JAMMA, ativa em nivel baixo
    u32 p=entradas[0],q=entradas[1],v;
    if(a==0)v=lado(q)<<8|lado(p);
    else v=(p&0x80?2:0)|(p&0x40?4:0)|(q&0x80?0x20:0)|(q&0x40?0x40:0)|(p&0x4000?0x8000:0)|(sistema&0x8000?0x4000:0)|(fichas_n[0]>4?0x2000:0)|(fichas_n[1]>4?0x1000:0);
    return (u16)~v;}
static void h8_ate(u32 parte){if(h8.vb&&parte>=QUADRO_UN/12){h8_rodar(&h8,h8_base+(u64)quadros*H8_QUADRO+24000);h8_vblank(&h8,0);}h8_rodar(&h8,h8_base+(u64)quadros*H8_QUADRO+(u64)parte*H8_QUADRO/QUADRO_UN);}
static u32 h8_le(u32 a){h8_ate(rel<QUADRO_UN?rel:QUADRO_UN);return h8ram[a]|h8ram[a+1]<<8;}
static void h8_quadro(void){           // chamado no vblank, antes de zerar o relogio do quadro
    u64 q=h8_base+(u64)quadros*H8_QUADRO;h8_rodar(&h8,q+24000);h8_vblank(&h8,0);h8_rodar(&h8,q+H8_QUADRO);h8_vblank(&h8,1);
    if(h8.ilegal)aviso_("H8: instrucao desconhecida",h8.ilegal,h8.ilegal_pc);
    for(int i=0;i<2;i++){if(fichas_n[i])fichas_n[i]--;else if(fichas[i]){fichas[i]--;fichas_n[i]=8;}}}     // cada ficha: 4 quadros ligada, 4 desligada
u32 es_le(CPU*c,u32 a,u32 n){
    if(!em_irq){static u32 k;ult_es[k++&7]=a;puxa(c);andar(c,60);arma(c);}
    a&=0x1fffffff;u32 v=0,b=a&~3u;
    if(b>=0x1fc00000)ler_rom((u8*)&v,b-0x1fc00000,4);
    else if(b>=0x1fa00000)ler_banco((u8*)&v,banco*0x200000+(b-0x1fa00000),4);
    else if((b&0xffff0000)==0x1f080000){b&=0xfffc;v=h8_le(b)|h8_le(b+2)<<16;}
    else if(b>=0x1f140000&&b<0x1f142000)v=*(u32*)(dados.eeprom+(b-0x1f140000));
    else if(b>=0x1f801080&&b<0x1f8010f0){u32 k=(b-0x1f801080)>>4;v=(b&15)==0?madr[k]:(b&15)==4?bcr[k]:chcr[k];}
    else switch(b){
        case 0x1f801070:v=i_stat;break;case 0x1f801074:v=i_mask;break;
        case 0x1f8010f0:v=dpcr;break;case 0x1f8010f4:v=dicr|((dicr>>23&1)&&(dicr>>24&0x7f&(dicr>>16))?0x80000000u:0);break;
        case 0x1f801110:v=rc1()&0xffff;break;case 0x1f801114:v=rcm[1];break;case 0x1f801118:v=rc1_alvo;break;
        case 0x1f801100:case 0x1f801120:v=rel&0xffff;break;
        case 0x1f801820:v=0;break;case 0x1f801824:v=mdec_estado();break;
        case 0x1f801810:v=gpu_ler();break;case 0x1f801814:v=gpu_estado()|(quadros&1)<<31;break;
        default:aviso_("leitura de E/S desconhecida",a,n);}
    return fatia(v,a,n);}
void(*ver_dma)(CPU*,u32,u32,u32,u32);      // diagnostico
u32 em_irq_(void){return em_irq;}
static void dma(CPU*c,u32 k){
    u32 v=chcr[k],a=madr[k]&0x3ffffc,w=bcr[k]&0xffff,modo=v>>9&3;if(modo==1)w*=bcr[k]>>16;
    if(ver_dma)ver_dma(c,k,madr[k],w,modo);
    if(k==6){for(u32 i=0;i<w;i++){*(u32*)(c->ram+a)=i==w-1?0xffffffu:(a-4)&0xffffff;a=(a-4)&0x3ffffc;}}
    else if(k==5){
        if(a+4*w>0x400000)falha_(c,"DMA de banco fora da RAM",a,w);
        if(off_dma>>31)ler_rom(c->ram+a,off_dma&0x3fffff,4*w);
        else ler_banco(c->ram+a,off_dma&0x7fffffff,4*w);}
    else if(k==2){
        if(modo==2)gpu_lista(c,madr[k]);
        else if(a+4*w>0x400000)falha_(c,"DMA da GPU fora da RAM",a,w);
        else if(v&1)gpu_gp0((u32*)(c->ram+a),w);
        else for(u32 i=0;i<w;i++)*(u32*)(c->ram+a+4*i)=gpu_ler();}
    else if(k==0&&a+4*w<=0x400000)mdec_entrada(c->ram+a,w);
    else if(k==1&&a+4*w<=0x400000&&mdec_saida(c->ram+a,w));
    else aviso_("DMA desconhecido",k,v);
    chcr[k]&=~0x11000000u;
    if(dicr>>(16+k)&1){dicr|=1u<<(24+k);if(dicr>>23&1)i_stat|=8;}}
static void es_grava_(CPU*c,u32 a,u32 n,u32 v);
// O jogo libera os lutadores escondidos por dias de maquina ligada (tabela em 801FF648, contador em 802F4B8C, soma um a cada 24 h na 6a hora).
// Em casa isso nunca aconteceria: o port parte do calendario completo. liberar=0 volta ao original.
u32 liberar=1;
u32 eeprom_em;                                    // ultimo quadro em que o jogo mudou a EEPROM
void es_grava(CPU*c,u32 a,u32 n,u32 v){if(!em_irq){puxa(c);andar(c,20);}es_grava_(c,a,n,v);arma(c);}
static void es_grava_(CPU*c,u32 a,u32 n,u32 v){
    a&=0x1fffffff;u32 b=a&~3u;
    if((b&0xffff0000)==0x1f080000){a&=0xffff;h8_ate(rel<QUADRO_UN?rel:QUADRO_UN);memcpy(h8ram+a,&v,n);return;}
    if(b>=0x1f700000&&b<0x1f710000){off_dma=(a&0xfffe)|v<<16;return;}
    if(b>=0x1f140000&&b<0x1f142000){if(memcmp(dados.eeprom+(a-0x1f140000),&v,n))eeprom_em=quadros;memcpy(dados.eeprom+(a-0x1f140000),&v,n);return;}
    if(b==0x1f000000){banco=v&0xffff;return;}
    if(b==0x1f008000||b==0x1f018000||(b>=0x1f801000&&b<0x1f801064))return;     // fim de DMA, cao de guarda, tempos de barramento
    if(b>=0x1f801080&&b<0x1f8010f0){u32 k=(b-0x1f801080)>>4,*r=(b&15)==0?&madr[k]:(b&15)==4?&bcr[k]:&chcr[k];*r=junta(*r,a,n,v);
        if((b&15)==8&&chcr[k]&0x01000000)dma(c,k);return;}
    switch(b){
    case 0x1f801070:i_stat&=junta(~0u,a,n,v);return;case 0x1f801074:i_mask=junta(i_mask,a,n,v);return;
    case 0x1f8010f0:dpcr=junta(dpcr,a,n,v);return;
    case 0x1f8010f4:v=junta(0,a,n,v);dicr=(v&0xffffff)|(dicr&0x7f000000&~v);return;
    case 0x1f801110:rc1_base=quadros*TIQUES+tiques()-v;return;case 0x1f801114:rcm[1]=v;rc1_base=quadros*TIQUES+tiques();return;
    // O jogo rearma o temporizador no vblank (contagem + 23) e, na interrupcao dele, grava um alvo que o MAME nunca dispara
    case 0x1f801118:rc1_alvo=v&0xffff;rc1_armado=!em_rc1&&rc1_alvo>rc1();return;
    case 0x1f801100:case 0x1f801104:case 0x1f801108:case 0x1f801120:case 0x1f801124:case 0x1f801128:return;
    case 0x1f801820:mdec_comando(v);return;case 0x1f801824:mdec_controle(v);return;
    case 0x1f801810:gpu_gp0(&v,1);return;case 0x1f801814:gpu_gp1(v);return;}
    aviso_("escrita de E/S desconhecida",a,v);}
void syscall_(CPU*c,u32 pc){(void)pc;puxa(c);if(R(4)==1){R(2)=!critico;critico=1;}else if(R(4)==2)critico=0;arma(c);}
void break_(CPU*c,u32 pc,u32 k){falha_(c,"break",pc,k);}
void mtc0_(CPU*c,u32 n,u32 v){c->cp0[n]=v;}
void rfe_(CPU*c){(void)c;}
void firmware_(CPU*c,u32 g){
    u32 f=R(9)&0xff,d=R(4);
    if(g==0xb0)switch(f){
        case 0x17:if(!em_irq)falha_(c,"B0:17 fora de interrupcao",0,0);longjmp(fim_irq,1);
        case 0x18:puxa(c);gancho=0;arma(c);return;case 0x19:puxa(c);gancho=d;arma(c);return;
        case 0x56:S32(c,0x80000818,0x80000a00);R(2)=0x80000800;return;    // o SDK remenda o tratador de excecao por esta tabela
        case 0x3f:return;case 0x38:falha_(c,"o jogo pediu para sair",d,0);}
    if(g==0xa0)switch(f){
        case 0x13:S32(c,d,R(31));S32(c,d+4,R(29));S32(c,d+8,R(30));for(int i=0;i<8;i++)S32(c,d+12+4*i,R(16+i));S32(c,d+44,R(28));R(2)=0;return;
        case 0x15:{u32 i=0,k=0;while(L8(c,d+i))i++;do S8(c,d+i+k,L8(c,R(5)+k));while(L8(c,R(5)+k++));R(2)=d;return;}
        case 0x19:{u32 k=0;do S8(c,d+k,L8(c,R(5)+k));while(L8(c,R(5)+k++));R(2)=d;return;}
        case 0x1b:{u32 i=0;while(L8(c,d+i))i++;R(2)=i;return;}
        case 0x25:R(2)=d>='a'&&d<='z'?d-32:d;return;
        case 0x2a:R(2)=d;if(!d)return;for(u32 i=0;(s32)i<(s32)R(6);i++)S8(c,d+i,L8(c,R(5)+i));return;
        case 0x2b:R(2)=d;for(u32 i=0;(s32)i<(s32)R(6);i++)S8(c,d+i,R(5));return;
        case 0x2f:{u32 s=L32(c,0x9460)*0x41c64e6du+0x3039;S32(c,0x9460,s);R(2)=s>>16&0x7fff;return;}
        case 0x30:S32(c,0x9460,d);return;
        case 0x39:case 0x3f:case 0x44:case 0x72:return;
        case 0x49:gpu_gp0(&d,1);return;}
    if(g==0xc0&&f==0x0a){R(2)=0;return;}
    falha_(c,"firmware sem implementacao",g,f);}
u64 h8_clocks(void){return h8.ciclos;}
void iniciar(CPU*c){
    // na placa o H8 ja esta pronto quando o jogo comeca: a BIOS da CPU principal demora mais que a partida dele
    h8.rom=(u8*)dados.h8;h8.ram=h8ram;h8_zerar(&h8);c352_zerar();
    for(int i=0;i<60;i++){h8_rodar(&h8,h8_base+24000);h8_vblank(&h8,0);h8_base+=H8_QUADRO;h8_rodar(&h8,h8_base);h8_vblank(&h8,1);}
    memset(c->rasc,0,1024);
    if(dados.jogo==c->ram+0x10000){memset(c->ram,0,0x10000);memset(c->ram+0x10000+dados.tam_jogo,0,0x3f0000-dados.tam_jogo);}      // Dreamcast: lido do disco direto no lugar
    else{memset(c->ram,0,0x400000);memcpy(c->ram+0x10000,dados.jogo,dados.tam_jogo);}
    memset(c->r,0,sizeof c->r);R(29)=0x801ffff0;R(31)=0;dpcr=0x07654321;rel=0;arma(c);
    f_80010000(c);falha_(c,"o jogo retornou",0,0);}
