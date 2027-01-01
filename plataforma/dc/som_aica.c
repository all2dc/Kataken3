// Contem trechos adaptados do MAME (src/devices/sound/c352.cpp e c352.h), Copyright (c) R. Belmont, superctr.
// SPDX-License-Identifier: MIT AND BSD-3-Clause (terceiros/c352/BSD-3-Clause.txt)
// C352 no AICA. Voz simples ou em laco: a amostra vai para a memoria de som e o AICA toca sozinho. Modos que ele nao tem (encadeada,
// reversa, vaivem, laco antes do inicio, ruido): buffer circular alimentado a cada quadro com a mesma regra de busca do C352.
// O SH-4 escreve direto nos registradores; o ARM7 fica parado.
#include <kos.h>
#include "../c352.h"
#include "../nucleo.h"
#include "gpu_pvr.h"
#include "som_aica.h"
Voz vozes[32];SomConta som_conta;
#define AICA 0xa0700000u
#define MEM  0xa0800000u
#define TOTAL 0x200000u
#define ANEL 4096u                    // amostras de 16 bits por buffer circular
#ifndef NANEL
#define NANEL 12
#endif
#define INICIO_CACHE (NANEL*ANEL*2+0x1000)
#define CH(c,r) (AICA+0x80*(c)+(r))
// ---- fila de escritas: cada uma leva o instante do H8 e sai um quadro depois, na hora certa, pela interrupcao do TMU1 (a cada 1 ms).
// Sem isso todas as notas de um quadro sairiam juntas, com tremor de ate 16 ms.
#define NFILA 2048
static struct{u32 t,a,v;}fila_a[NFILA];static volatile u32 fe,fs;static volatile u32 ref_v;static volatile u64 ref_t;
static u32 agora(void){return (u32)(h8_clocks()/384)*2;}                    // amostras de 88.200 Hz
static void esvaziar(u32 ate){while(fs!=fe&&(s32)(ate-fila_a[fs%NFILA].t)>=0){g2_write_32(fila_a[fs%NFILA].a,fila_a[fs%NFILA].v);fs++;}}
static void escreve(u32 a,u32 v){while(fe-fs>=NFILA){int i=irq_disable();esvaziar(fila_a[fs%NFILA].t);irq_restore(i);}fila_a[fe%NFILA].t=agora()+1470;fila_a[fe%NFILA].a=a;fila_a[fe%NFILA].v=v;fe++;}
static u32 tocando_em(void){u64 d=timer_us_gettime64()-ref_t;if(d>50000)d=50000;return ref_v+(u32)(d*88200/1000000);}
static void relogio_som(irq_t s,irq_context_t*x,void*d){(void)s;(void)x;(void)d;timer_clear(TMU1);if(fs!=fe)esvaziar(tocando_em());}
typedef struct{int modo,canal,anel;u32 comeca,passo_at;u32 t0,fr,gastas,total,laco,escrito,fim_em,folga,resto;s16 sobra;struct Am*am;}Tocando;     // modo: 0 parada, 1 direta, 2 fluxo, 3 fluxo terminando
static Tocando tk[32];static u8 anel_uso[NANEL];static u16 controle,sorteio=0x1234;static s16 mu[256];static u8 logv[256],panv[256];
// ---- amostras na memoria do AICA: fila circular; as que tocam sao puladas
typedef struct Am{struct Am*prox;u32 ch,fim,laco,end,tam,uso;u8 mulaw,viva,tocando;}Am;
#define NAM 512
static Am am[NAM];static Am*bal[128];static u32 ponta=INICIO_CACHE;
static u32 hash(u32 ch,u32 fim){return (ch^ch>>7^ch>>14^fim)&127;}
static void soltar(Am*a){Am**p=&bal[hash(a->ch,a->fim)];while(*p&&*p!=a)p=&(*p)->prox;if(*p)*p=a->prox;a->viva=0;}
static u32 vaga(u32 n){
    for(int volta=0;volta<40;volta++){
        if(ponta+n>TOTAL)ponta=INICIO_CACHE;
        u32 a=ponta,b=a+n,pula=0;for(int i=0;i<NAM;i++)if(am[i].viva&&am[i].tocando&&am[i].end<b&&am[i].end+am[i].tam>a){u32 f=am[i].end+am[i].tam;if(f>pula)pula=f;}
        if(pula){ponta=pula;continue;}
        for(int i=0;i<NAM;i++)if(am[i].viva&&am[i].end<b&&am[i].end+am[i].tam>a)soltar(&am[i]);
        ponta=b;return a;}
    return 0;}
static Am*amostra(u32 ch,u32 fim,int mulaw,u32 n){
    Am*a;for(a=bal[hash(ch,fim)];a;a=a->prox)if(a->ch==ch&&a->fim==fim&&a->mulaw==mulaw)return a;
    u32 tam=((mulaw?2*n:n)+8+31)&~31u,e=vaga(tam);if(!e){som_conta.semmem++;return 0;}
    for(a=0;!a;){static int g;for(int i=0;i<NAM;i++){g=(g+1)%NAM;if(!am[g].viva){a=&am[g];break;}}if(!a){for(int i=0;i<NAM;i++)if(!am[i].tocando){soltar(&am[i]);break;}}}
    // so vao palavras inteiras: antes de uma fronteira de bloco onda_ler pode dar de 1 a 3 amostras, e os bytes que sobram (c) esperam a leitura seguinte
    static u8 t[4096+64] __attribute__((aligned(32)));u32 o=ch,r=n,d=e,c=0;
    while(r){u32 k=r>2048?2048:r;const u8*s=onda_ler(o,&k);if(mulaw){s16*q=(s16*)(t+c);for(u32 i=0;i<k;i++)q[i]=mu[s[i]];c+=2*k;}else{memcpy(t+c,s,k);c+=k;}
        o+=k;r-=k;if(!r){memset(t+c,0,32);c=(c+8+3)&~3u;}
        u32 b=c&~3u;if(!b)continue;spu_memload(d,t,b);d+=b;c-=b;memcpy(t,t+b,c);}
    a->ch=ch;a->fim=fim;a->mulaw=mulaw;a->end=e;a->tam=tam;a->viva=1;a->tocando=0;a->prox=bal[hash(ch,fim)];bal[hash(ch,fim)]=a;som_conta.cargas++;som_conta.kb+=tam>>10;return a;}
// ---- registradores
static u32 passo_(u32 f){                        // 88200*f/65536 Hz em oitava e fracao: 44100*2^oit*(1+fns/1024), ou seja f/32768
    int o=0;u32 v=(f?f:1)<<5;while(v<(1u<<20)&&o>-8){v<<=1;o--;}while(v>=(1u<<21)){v>>=1;o++;}
    return (u32)(o&15)<<11|((v>>10)&1023);}
static void volume(int j){
    u32 v=vozes[j].r[V_VOL],e=v>>8,d=v&255,m=e>d?e:d,n=e>d?d:e;if(!tk[j].modo||tk[j].canal<0)return;
    u32 q=!m?0:panv[n*255/m];                    // bit 4: esquerda mais forte. Nivel 0xD: 12 dB acima do C352, cujo pico medido e 17% da escala
    escreve(CH(tk[j].canal,36),0xd00|(e>d?0x10|q:q));
    escreve(CH(tk[j].canal,40),(u32)logv[m]<<8|0x24);}
static int busca(Voz*z);static void fluxo(int j,u32 n);
// Posicao pelo relogio do H8, contada como no C352: a primeira amostra e buscada no primeiro passo (acumulador comeca em FFFF)
static void avanca(int j){
    Tocando*t=&tk[j];if(t->modo!=1&&t->modo!=2)return;u32 n=agora(),d=n-t->t0;if(!d)return;t->t0=n;u64 f=(u64)d*vozes[j].r[V_FREQ]+t->fr;t->fr=(u32)f&0xffff;u32 k=(u32)(f>>16);
    if(!k)return;if(t->modo==2){fluxo(j,k);return;}
    t->gastas+=k;u16*s=vozes[j].r+V_SINAIS;
    if(t->gastas>=t->total){if(*s&LACO){*s|=LACOU;u32 v=t->total-t->laco;t->gastas=t->laco+(v?(t->gastas-t->total)%v:0);}
        else{*s=(*s|DESLIGA)&~OCUPADA;t->modo=0;if(t->am)t->am->tocando--;t->am=0;}}}
static void parar(int j){
    Tocando*t=&tk[j];if(t->canal>=0)escreve(CH(t->canal,0),0x8000);if(t->am)t->am->tocando--;t->am=0;if(t->anel>=0)anel_uso[t->anel]=0;t->anel=-1;t->modo=0;}
// ---- fluxo
static int busca(Voz*z){                         // proxima amostra; 0 quando acaba. Mesmas regras do C352
    u16*s=z->r+V_SINAIS;if(*s&RUIDO){sorteio=(sorteio>>1)^((-(sorteio&1))&0xfff6);z->am=(s16)sorteio;return 1;}
    u32 e=z->pos&0xffffff,k=1;u8 b=*onda_ler(e,&k);z->am=*s&MULAW?mu[b]:(s16)(b<<8);u16 p=(u16)z->pos;
    if((*s&LACO)&&(*s&REVERSA)){if((*s&VOLTANDO)&&p==z->r[V_LACO])*s&=~VOLTANDO;else if(!(*s&VOLTANDO)&&p==z->r[V_FIM])*s|=VOLTANDO;z->pos+=*s&VOLTANDO?-1:1;}
    else if(p==z->r[V_FIM]){if(*s&LACO){z->pos=(*s&LIGADA?(u32)z->r[V_INICIO]<<16:z->pos&0xff0000)|z->r[V_LACO];*s|=LACOU;}else return 0;}
    else z->pos+=*s&REVERSA?-1:1;return 1;}
// O jogo manda no conteudo (n amostras por vez, no relogio do H8); o AICA toca com ~1,5 quadro de folga e a afinacao corrige a deriva
static void gravar(Tocando*t,s16*b,u32 n){if(t->anel<0){t->escrito+=n;return;}u32 p=t->escrito%ANEL,k=ANEL-p;if(k>n)k=n;u32 base=0x1000+t->anel*ANEL*2;
    for(u32 i=0;i<k;i+=2)g2_write_32(MEM+base+2*(p+i),(u16)b[i]|(u32)(u16)b[i+1]<<16);for(u32 i=k;i<n;i+=2)g2_write_32(MEM+base+2*(i-k),(u16)b[i]|(u32)(u16)b[i+1]<<16);t->escrito+=n;}
static void fluxo(int j,u32 n){
    Tocando*t=&tk[j];static s16 b[1026];
    while(n){u32 k=n>1024?1024:n,g=0,fim=0;n-=k;if(t->resto){b[g++]=t->sobra;t->resto=0;}
        for(u32 i=0;i<k;i++){if(!busca(&vozes[j])){fim=1;break;}b[g++]=vozes[j].am;}
        if(fim){if(g&1)b[g++]=0;gravar(t,b,g);u16*s=vozes[j].r+V_SINAIS;*s=(*s|DESLIGA)&~OCUPADA;t->fim_em=t->escrito;t->modo=3;memset(b,0,sizeof b);gravar(t,b,1024);return;}
        if(g&1){t->sobra=b[--g];t->resto=1;}if(g)gravar(t,b,g);}}
void som_quadro(void){
    for(int j=0;j<32;j++){Tocando*t=&tk[j];avanca(j);if(t->modo==3&&t->anel<0)parar(j);if(t->modo<2||t->anel<0||(s32)(tocando_em()-t->comeca)<0)continue;
        g2_write_32(AICA+0x280c,(u32)t->canal<<8);for(int i=0;i<3;i++)(void)g2_read_32(AICA+0x2814);
        u32 p=g2_read_32(AICA+0x2814)%ANEL;t->gastas+=(p-t->gastas)%ANEL;s32 tem=(s32)(t->escrito-t->gastas);
        if(t->modo==3){if((s32)(t->gastas-t->fim_em)>=0){t->modo=2;parar(j);}continue;}
        if(tem<64){static s16 z[2048];u32 n=(64-tem+t->folga+1)&~1u;if(n>2048)n=2048;gravar(t,z,n);som_conta.secos++;}      // secou (carga do disco): silencio e folga nova
        u32 f=vozes[j].r[V_FREQ],q=f;if(tem>(s32)(t->folga*3/2))q+=f/128+1;else if(tem<(s32)(t->folga/2))q-=f/128;
        if(q!=t->passo_at){t->passo_at=q;escreve(CH(t->canal,24),passo_(q));}}
    int i=irq_disable();ref_v=agora();ref_t=timer_us_gettime64();irq_restore(i);}
static void ligar(int j){
    Voz*z=&vozes[j];Tocando*t=&tk[j];u16*s=z->r+V_SINAIS;parar(j);
    *s=(*s|OCUPADA)&~(LIGA|LACOU);z->pos=(u32)z->r[V_BANCO]<<16|z->r[V_INICIO];
    u32 ini=z->r[V_INICIO],fim=z->r[V_FIM],la=z->r[V_LACO],n=((fim-ini)&0xffff)+1,lp=(la-ini)&0xffff;t->canal=j+(t->canal==j?32:0);t->t0=agora();t->fr=0xffff;t->gastas=0;t->fim_em=t->resto=0;t->comeca=t->t0+1470+200;
    // onda que cruza a fronteira de 64 KB: a repeticao volta para o banco ja avancado; se o ponto de volta tambem vem depois da fronteira, e continua
    int fluxo=(*s&(RUIDO|REVERSA))||((*s&LACO)&&((*s&LIGADA)||lp>=n||(ini+n>65536&&la>=ini)));u32 end,modo,lsa=0,lea;
    if(!fluxo){u32 m=n>65528?65528:n;Am*a=amostra(z->pos&0xffffff,fim,(*s&MULAW)!=0,m);t->modo=1;t->total=n;t->laco=lp;if(!a){t->canal=-1;return;}      // sem memoria: muda, mas termina na hora certa
        a->tocando++;t->am=a;end=a->end;modo=*s&MULAW?0:1;lsa=*s&LACO?lp:0;lea=m;som_conta.diretas++;}
    else{int q=0;while(q<NANEL&&anel_uso[q])q++;if(q==NANEL){som_conta.semanel++;t->modo=2;t->canal=-1;t->escrito=0;return;}      // sem anel: muda, mas o H8 ve o mesmo andamento
        anel_uso[q]=1;t->anel=q;t->modo=2;t->escrito=0;t->passo_at=z->r[V_FREQ];{static s16 zz[2048];u32 g=(2200u*z->r[V_FREQ]>>16)+128;if(g>2048)g=2048;t->folga=g&=~1u;gravar(t,zz,g);}end=0x1000+q*ANEL*2;modo=0;lea=ANEL;som_conta.fluxos++;}
    u32 c=t->canal;escreve(CH(c,0),0x8000);escreve(CH(c,4),end&0xffff);escreve(CH(c,8),lsa);escreve(CH(c,12),lea);escreve(CH(c,16),0x1f);escreve(CH(c,20),0x1f);
    escreve(CH(c,24),passo_(z->r[V_FREQ]));escreve(CH(c,28),0);escreve(CH(c,32),0);volume(j);
    escreve(CH(c,0),0xc000|(fluxo||(*s&LACO)?0x200:0)|modo<<7|end>>16);}
// ---- interface vista pelo H8
u16 c352_ler(u32 a){a>>=1;if(a>=0x100)return a==0x200?controle:0;avanca(a>>3);return vozes[a>>3].r[a&7];}
void c352_gravar(u32 a,u16 v){
    a>>=1;if(a<0x100){int j=a>>3;avanca(j);Tocando*t=&tk[j];u16*r=&vozes[j].r[a&7];if(*r==v)return;*r=v;
        if((a&7)==V_SINAIS&&!(v&OCUPADA)&&(t->modo==1||t->modo==2)){parar(j);return;}       // o C352 so mistura voz OCUPADA: sem o sinal, cala ja
        if((a&7)==V_FREQ){if(t->modo&&t->canal>=0){t->passo_at=v;escreve(CH(t->canal,24),passo_(v));}}else if((a&7)==V_VOL)volume(j);return;}
    if(a==0x200){controle=v;return;}if(a!=0x202)return;
    for(int i=0;i<32;i++){u16*s=vozes[i].r+V_SINAIS;avanca(i);if(!(*s&(LIGA|DESLIGA)))continue;       // avanca antes: a voz pode ter acabado agora
        if(*s&LIGA)ligar(i);if(*s&DESLIGA){*s&=~(OCUPADA|DESLIGA);if(tk[i].modo!=3)parar(i);}}}     // modo 3 ja acabou para o H8; o resto do anel ainda soa
void c352_zerar(void){
    memset(vozes,0,sizeof vozes);for(int i=0;i<32;i++){tk[i].modo=0;tk[i].canal=tk[i].anel=-1;tk[i].am=0;}
    for(int i=0,j=0;i<128;i++){mu[i]=(s16)(j<<5);j+=i<16?1:i<24?2:i<48?4:i<100?8:16;}for(int i=0;i<128;i++)mu[i+128]=(s16)(~mu[i]&0xffe0);
    for(int i=0;i<256;i++){float x=i?-20.0f*log10f(i/255.0f):96;int a=(int)(x/0.375f+.5f),b=(int)(x/3+.5f);logv[i]=i?(a>254?254:a):255;panv[i]=b>15?15:b;}
    spu_disable();for(int c=0;c<64;c++){g2_write_32(CH(c,0),0x8000);for(int r=4;r<0x48;r+=4)g2_write_32(CH(c,r),0);g2_write_32(CH(c,20),0x1f);}
    spu_memset(0,0,INICIO_CACHE);g2_write_32(AICA+0x2800,0x000f);
    ref_t=timer_us_gettime64();irq_set_handler(EXC_TMU1_TUNI1,relogio_som,0);timer_prime(TMU1,1000,1);timer_clear(TMU1);timer_start(TMU1);}
