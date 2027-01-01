// Kataken3 no Dreamcast: memoria, disco, controles e ritmo do quadro.
#include <kos.h>
#include <malloc.h>
#include "../nucleo.h"
#include "gpu_pvr.h"
#include "som_aica.h"
#include "cartao.h"
KOS_INIT_FLAGS(INIT_DEFAULT|INIT_NO_DCLOAD);
#define TIQUE_US() timer_us_gettime64()
// Bloco de estado lido de fora por um depurador de emulador
struct{u32 marca,estado,quadros,avisos,falha_a,falha_v,faltas,lidos_kb,us_quadro,us_pior,us_disco,laco,faltas_o;char msg[80],aviso[80];u32 pontos[8];PvrConta pvr;SomConta som;CartaoConta cartao;u32 releituras;}situacao __attribute__((aligned(32)))={0x544b3344};
static void publicar(void){situacao.pvr=pvr_conta;situacao.som=som_conta;situacao.cartao=cartao_conta;dcache_flush_range((uintptr_t)&situacao,sizeof situacao);}
// ---- disco: blocos de 16 KB, substituindo o usado ha mais tempo
#define BLOCO 16384u
// Le n bytes exatos. Erro ou leitura curta: insiste; depois reinicia o leitor e reabre o arquivo. Sao ~9 s de esperas, mais o tempo do leitor;
// se nao houver jeito, para com mensagem em vez de seguir com dado errado.
// Na troca de disco o KOS invalida todos os abertos: cada um e reaberto, sem espera, quando chega a vez dele. Aqui nao se chama iso_reset(),
// que invalidaria os outros a cada reabertura; e so se reabre com o leitor pronto, porque o KOS trava se o disco sai enquanto ele le o diretorio.
// Os testes simulam falhas: FALHA_DISCO=N estraga uma leitura a cada N; FALHA_SEMPRE=N estraga todas a partir da N-esima;
// FALHA_RAJADA=N invalida os arquivos abertos a cada 7 pedidos e estraga N leituras seguidas; FALHA_UMA=N faz isso uma vez so, no pedido N, com 6 falhas.
static void ler_disco(file_t*f,u32 o,void*d,u32 n,const char*q){
#ifdef FALHA_UMA
#define FALHA_RAJADA 6
#define HORA(p) ((p)==FALHA_UMA)
#else
#define HORA(p) ((p)%7==0)
#endif
#ifdef FALHA_RAJADA
    static u32 pedidos;int estraga=0;if(HORA(++pedidos)){iso_reset();estraga=FALHA_RAJADA;}
#endif
    for(int i=0;i<40;i++){
        int pronto=1;if(i){situacao.releituras++;thd_sleep(i<4?20:250);if(i>=4){if(*f>=0)fs_close(*f);*f=-1;pronto=cdrom_reinit()==0;}}
        if(pronto&&(*f<0||fs_seek(*f,o,SEEK_SET)!=(off_t)o)){if(*f>=0)fs_close(*f);*f=fs_open(q,O_RDONLY);}
        int k=*f>=0&&fs_seek(*f,o,SEEK_SET)==(off_t)o?fs_read(*f,d,n):-1;
#ifdef FALHA_RAJADA
        if(estraga){estraga--;k=-1;}
#endif
#if defined(FALHA_DISCO)||defined(FALHA_SEMPRE)
        static u32 vez;vez++;
#ifdef FALHA_DISCO
        if(vez%FALHA_DISCO==0){memset(d,0xff,n);k=vez%(2*FALHA_DISCO)?-1:(int)n/2;}
#else
        if(vez>=FALHA_SEMPRE)k=-1;
#endif
#endif
        if(k==(int)n)return;}
    snprintf(situacao.aviso,80,"disco: %s",q);falha_(0,"erro de leitura do disco",o,n);}
#ifdef PERFIL
#define NBL 64
#else
#define NBL 88
#endif
static u8 blocos[NBL][BLOCO] __attribute__((aligned(32)));static struct{u32 id,uso;}bl[NBL];static u32 uso=1;static file_t arq[2];static u32 tam[2];
static u8*bloco(u32 qual,u32 n){
    u32 id=qual<<16|(n+1);int m=0;static int ult;if(bl[ult].id==id){bl[ult].uso=++uso;return blocos[ult];}
    for(int i=0;i<NBL;i++){if(bl[i].id==id){bl[i].uso=++uso;ult=i;return blocos[i];}if(bl[i].uso<bl[m].uso)m=i;}
    // leitura em sequencia: cada comando ao leitor custa ~10 ms fixos, entao traz 4 blocos de uma vez, em casas vizinhas
    static u32 prox_id;u32 q=1;if(id==prox_id&&(n+4)*BLOCO<=tam[qual]){u32 ja=0;for(int i=0;i<NBL;i++)if(bl[i].id>id&&bl[i].id<=id+3)ja=1;if(!ja)q=4;}
    if(q==4){u32 menor=~0u;for(int g=0;g+4<=NBL;g+=4){u32 x=0;for(int i=0;i<4;i++)if(bl[g+i].uso>x)x=bl[g+i].uso;if(x<menor){menor=x;m=g;}}}
    prox_id=id+q;for(u32 i=0;i<q;i++)bl[m+i].id=0;
    u64 a=TIQUE_US();u32 k=tam[qual]-n*BLOCO;if(k>q*BLOCO)k=q*BLOCO;ler_disco(&arq[qual],n*BLOCO,blocos[m],k,qual?"/cd/ROM.BIN":"/cd/BANCOS.BIN");if(k<q*BLOCO)memset(blocos[m]+k,0xff,q*BLOCO-k);
    situacao.faltas++;situacao.lidos_kb+=q*BLOCO>>10;situacao.us_disco+=(u32)(TIQUE_US()-a);for(u32 i=0;i<q;i++){bl[m+i].id=id+i;bl[m+i].uso=++uso;}ult=m;return blocos[m];}
static void copiar(u32 qual,u8*d,u32 o,u32 n){while(n){u32 r=o%BLOCO,k=BLOCO-r;if(k>n)k=n;if(o>=tam[qual])memset(d,0xff,k);else memcpy(d,bloco(qual,o/BLOCO)+r,k);d+=k;o+=k;n-=k;}}
// ---- ROM de ondas (8 MB): blocos proprios, na sobra acima da RAM do jogo. As mais usadas sao lidas na partida (ONDAS.LST)
#define NBO 176
static u8*ob;static u16 onde_o[512];static struct{u16 id;u32 uso;}bo[NBO];static file_t arq_o;
const u8*onda_ler(u32 o,u32*n){
    if(o>=512*BLOCO){static const u8 mudo[2048];if(*n>sizeof mudo)*n=sizeof mudo;return mudo;}      // acima dos 8 MB nao ha ROM: silencio
    u32 k=o/BLOCO,r=o%BLOCO,m=onde_o[k];
    if(!m){for(u32 i=1;i<NBO;i++)if(bo[i].uso<bo[m].uso)m=i;if(bo[m].uso)onde_o[bo[m].id]=0;
        u64 a=TIQUE_US();ler_disco(&arq_o,k*BLOCO,ob+m*BLOCO,BLOCO,"/cd/ONDAS.BIN");situacao.faltas_o++;situacao.us_disco+=(u32)(TIQUE_US()-a);bo[m].id=k;onde_o[k]=++m;}
    bo[m-1].uso=++uso;if(*n>BLOCO-r)*n=(BLOCO-r)&~3u?(BLOCO-r)&~3u:BLOCO-r;return ob+(m-1)*BLOCO+r;}
void ler_banco(u8*d,u32 o,u32 n){copiar(0,d,o,n);}
void ler_rom(u8*d,u32 o,u32 n){copiar(1,d,o&0x3fffff,n);}
// ---- diagnostico
static void escrever(const char*q,u32 a,u32 v){for(int i=0;i<8;i++)situacao.pontos[i]=ult_ponto[i];(void)q;(void)a;(void)v;publicar();}
void aviso_(const char*q,u32 a,u32 v){situacao.avisos++;snprintf(situacao.aviso,80,"q%lu %s %08lx %08lx",(unsigned long)quadros,q,(unsigned long)a,(unsigned long)v);}
void falha_(CPU*c,const char*q,u32 a,u32 v){(void)c;snprintf(situacao.msg,80,"q%lu %s",(unsigned long)quadros,q);situacao.falha_a=a;situacao.falha_v=v;situacao.estado=9;escrever(q,a,v);
    vid_set_mode(DM_640x480,PM_RGB565);vid_clear(64,0,0);char b[120];bfont_draw_str(vram_s+640*100+40,640,1,situacao.msg);snprintf(b,120,"%08lx %08lx",(unsigned long)a,(unsigned long)v);bfont_draw_str(vram_s+640*140+40,640,1,b);for(;;)thd_sleep(1000);}
extern volatile u32 forcado[];
void data_(int*t){if(forcado[3]){static const int f[7]={0,0,12,3,1,1,97};memcpy(t,f,sizeof f);return;}time_t s=time(0);struct tm*m=gmtime(&s);t[0]=m->tm_sec;t[1]=m->tm_min;t[2]=m->tm_hour;t[3]=m->tm_wday;t[4]=m->tm_mday;t[5]=m->tm_mon+1;t[6]=m->tm_year%100;}
// ---- controles: X Y = socos, A B = chutes (L e R repetem combinacoes); Start = ficha e inicio
volatile u32 forcado[8+3*64+8];                          // o teste automatico escreve aqui: 0-1 entradas, 2 fichas, 3 data fixa, 4 quadro em que para (5 solta), 8+ roteiro {de, ate, bits | 10000 = ficha}, 200 lutador+1
// No console nao ha fenda de moedas: Start poe a ficha se faltar credito. Fora da partida, o Start do jogo e repetido por ate 2 s,
// porque ele ignora o botao enquanto troca de tela, e para quando o jogador entra (0x21fd18). Depois disso o botao vale direto.
static u32 inicio(CPU*c,int j,int preso){
    static struct{u32 desde,ficha;u8 preso,solto,repete;}p[2];int borda=preso&&!p[j].preso,ativo=*(u16*)(c->ram+0x21fd18+2*j)!=0;p[j].preso=(u8)preso;if(!preso)p[j].solto=1;
    if(borda){p[j].desde=quadros;p[j].ficha=*(u16*)(c->ram+0x21f804+2*j)==0;p[j].repete=!ativo;if(p[j].ficha)fichas[j]++;}
    u32 d=quadros-p[j].desde;
    if(p[j].repete){if(ativo||d>120){p[j].repete=p[j].solto=p[j].ficha=0;return 0;}return d>=12&&d%16<6?0x8000:0;}
    if(p[j].ficha){if(d>=20){p[j].ficha=p[j].solto=0;}return d>=12?0x8000:0;}            // continuar: espera a ficha contar
    return preso&&p[j].solto?0x8000:0;}
static void controles(CPU*c){
    for(int j=0;j<2;j++){maple_device_t*d=maple_enum_type(j,MAPLE_FUNC_CONTROLLER);entradas[j]=0;if(!d)continue;cont_state_t*s=(cont_state_t*)maple_dev_status(d);if(!s)continue;
        u32 b=s->buttons,e=0;if(b&CONT_DPAD_UP||s->joyy<-64)e|=0x2000;if(b&CONT_DPAD_DOWN||s->joyy>64)e|=0x1000;if(b&CONT_DPAD_LEFT||s->joyx<-64)e|=0x800;if(b&CONT_DPAD_RIGHT||s->joyx>64)e|=0x400;
        if(b&CONT_X)e|=0x200;if(b&CONT_Y)e|=0x100;if(b&CONT_A)e|=0x80;if(b&CONT_B)e|=0x40;if(s->ltrig>100)e|=0x300;if(s->rtrig>100)e|=0xc0;
        e|=inicio(c,j,(b&CONT_START)!=0);entradas[j]=(u16)e;}
    entradas[0]|=(u16)forcado[0];entradas[1]|=(u16)forcado[1];while(forcado[2]){fichas[0]++;forcado[2]--;}
    for(int i=0;i<64&&forcado[8+3*i];i++){u32 a=forcado[8+3*i],b=forcado[9+3*i],k=forcado[10+3*i];if(k==0x10000){if(quadros==a)fichas[0]++;}else if(quadros>=a&&quadros<b)entradas[0]|=(u16)k;}}
#ifdef PERFIL
// Amostra o PC interrompido a cada 0,2 ms, em faixas de 16 bytes; comeca no quadro PERFIL
u16 perfil[0x20000];
static void amostra(irq_t s,irq_context_t*x,void*d){(void)s;(void)d;timer_clear(TMU1);u32 i=((x->pc&0x1fffffff)-0x0c010000)>>4;if(i<0x20000)perfil[i]++;}
#endif
#ifdef HASHES
u32 hashes[512];                                  // resumo da RAM a cada HASHES quadros
static void resumir(CPU*c){if(quadros%HASHES||quadros/HASHES>=512)return;u32 h=0;const u32*w=(u32*)c->ram;for(u32 i=0;i<0x100000;i++)h=(h<<5|h>>27)^w[i];hashes[quadros/HASHES]=h;dcache_flush_range((uintptr_t)hashes,sizeof hashes);}
#endif
static void lutador(CPU*c){static u32 lut;u32 e=forcado[200],l=c->ram[0x21fd20];if(!e)return;if(l!=5&&l!=4)lut=0;if(l==5||(l==4&&++lut<40))c->ram[0x374f20]=(u8)(e-1);}
static void aleatorio(CPU*c){                      // forcado[6]: semente dos botoes aleatorios; bit 31: vencer sempre, bit 30: dois jogadores
    static u32 sem,x[2];u32 f=forcado[6];if(!f)return;if(!sem)sem=f&0x3fffffff;u32 dois=f>>30&1;
    for(int j=0;j<2;j++){if(quadros%(6+5*j)==0){sem=sem*1664525u+1013904223u;x[j]=(sem>>16)&0x3fc0;if((x[j]&0x3000)==0x3000)x[j]&=~0x1000;if((x[j]&0xc00)==0xc00)x[j]&=~0x400;if(sem>>12&1)x[j]&=0x3c00;}entradas[j]|=x[j];}
    if(quadros%600==500){fichas[0]++;fichas[1]+=dois;}if(quadros%600>=520&&quadros%600<526){entradas[0]|=0x8000;if(dois)entradas[1]|=0x8000;}
    if(f>>31){u16*a=(u16*)(c->ram+0x31e154+0x33e),*b=(u16*)(c->ram+0x31fc38+0x33e);if(*b>1&&*b<400&&*a>0&&*a<400){*b=1;*a=100;}}}
void quadro_(CPU*c){
    static u64 t0,prox;static int seguidos;controles(c);lutador(c);aleatorio(c);
#ifdef HASHES
    resumir(c);
#endif
#ifdef TESTE_LINHAS
    // linhas simples, sombreada, semitransparente e polilinhas, seguidas de um retangulo: se o leitor se perder na polilinha, o retangulo some
    {static const u32 l[]={0x400000ff,20<<16|20,60<<16|300,0x5000ff00,80<<16|20,0x0000ff,80<<16|300,0x42ffffff,100<<16|20,200<<16|40,
        0x4800ffff,120<<16|60,120<<16|120,160<<16|120,160<<16|60,120<<16|60,0x55555555,0x580000ff,120<<16|160,0x00ff00,120<<16|220,0xff0000,160<<16|220,0x50005000,0x60ff00ff,120<<16|250,40<<16|40};
        s32 x=gpu.ox,y=gpu.oy;gpu.ox=gpu.x1;gpu.oy=gpu.y1;gpu_gp0(l,5);gpu_gp0(l+5,sizeof l/4-5);gpu.ox=x;gpu.oy=y;}
#endif
    som_quadro();cartao_quadro();pvr_mostrar();
    u64 t=TIQUE_US();u32 d=(u32)(t-t0);if(t0){situacao.us_quadro=d;pvr_conta.ocupado+=d;pvr_conta.nocup++;if(d>pvr_conta.maxocup)pvr_conta.maxocup=d;if(d>situacao.us_pior)situacao.us_pior=d;}
    // ritmo: 60 quadros de jogo por segundo. Atrasou mais de 3 ms, o proximo quadro roda sem desenhar, no maximo dois seguidos
    if(prox+200000<t)prox=t;                     // carga do disco: nao tenta recuperar
    if(t>prox+3000&&seguidos<2){gpu_pula=1;seguidos++;}else gpu_pula=seguidos=0;
    while(TIQUE_US()<prox)thd_pass();prox+=16683;t0=TIQUE_US();
#ifdef PERFIL
    if(quadros==PERFIL){irq_set_handler(EXC_TMU1_TUNI1,amostra,0);timer_prime(TMU1,5000,1);timer_clear(TMU1);timer_start(TMU1);}
#endif
    if(forcado[4]&&quadros==forcado[4]){situacao.estado=3;situacao.quadros=quadros;publicar();dcache_flush_range(RAM_DC,0x400000);dcache_flush_range(RASC_DC,1024);while(!forcado[5]){thd_sleep(5);dcache_inval_range((uintptr_t)forcado,sizeof forcado);}forcado[4]=forcado[5]=0;situacao.estado=2;}
    situacao.quadros=quadros;situacao.laco=*(u16*)(c->ram+0x21fd20);publicar();}
// Logo depois da partida o leitor pode ainda estar girando: insiste por alguns segundos
static file_t abrir(const char*n){for(int i=0;i<40;i++){file_t f=fs_open(n,O_RDONLY);if(f>=0)return f;cdrom_reinit();iso_reset();thd_sleep(250);}return -1;}
static void*tudo(const char*n,void*d,u32 max,u32*t){file_t f=abrir(n);if(f<0)falha_(0,n,0,0);u32 k=fs_total(f);if(!k||k>max)falha_(0,n,k,max);ler_disco(&f,0,d,k,n);fs_close(f);if(t)*t=k;return d;}
static u8 rom_h8[0x80000] __attribute__((aligned(32)));
int main(void){
    static CPU C __attribute__((aligned(32)));CPU*c=&C;extern void*sbrk(int);
    {u32 h=(u32)sbrk(0);if(h>RAM_DC)falha_(c,"programa grande demais",h,0);sbrk((int)(RAM_DC+0x400000-h));}
    situacao.estado=1;publicar();pvr_ligar();c->rasc=(u8*)RASC_DC;c->ram=(u8*)RAM_DC;
    // o programa e lido no fim da RAM do jogo e descido para o lugar por iniciar()
    tudo("/cd/H8.BIN",rom_h8,sizeof rom_h8,0);dados.h8=rom_h8;
    // da tempo ao condutor de testes de escrever o roteiro
    if(forcado[7]==0){situacao.estado=4;publicar();for(int i=0;i<30&&!forcado[7];i++){thd_sleep(10);dcache_inval_range((uintptr_t)forcado,sizeof forcado);}}
    arq[0]=abrir("/cd/BANCOS.BIN");arq[1]=abrir("/cd/ROM.BIN");if(arq[0]<0||arq[1]<0)falha_(c,"falta BANCOS.BIN ou ROM.BIN",0,0);tam[0]=fs_total(arq[0]);tam[1]=fs_total(arq[1]);
    u32 t;static u8 ee[0x1000];tudo("/cd/EEPROM.BIN",ee,sizeof ee,&t);for(u32 i=0;i<t;i++)dados.eeprom[2*i]=ee[i];
    cartao_iniciar(!forcado[3]||forcado[3]&2);          // testes automaticos partem sempre da mesma EEPROM
    dados.jogo=(u8*)RAM_DC+0x10000;tudo("/cd/JOGO.BIN",(void*)dados.jogo,0x3f0000,&dados.tam_jogo);
    arq_o=abrir("/cd/ONDAS.BIN");ob=memalign(32,NBO*BLOCO);if(arq_o<0||!ob||fs_total(arq_o)!=512*BLOCO)falha_(c,"ONDAS.BIN ou memoria",(u32)ob,0);
    {static u16 l[512];tudo("/cd/ONDAS.LST",l,sizeof l,&t);t/=2;if(t>NBO)t=NBO;for(u32 k=0;k<512;k++)for(u32 i=0;i<t;i++)if(l[i]==k){u32 n=1;onda_ler(k*BLOCO,&n);}situacao.faltas_o=0;}
    situacao.estado=2;publicar();iniciar(c);return 0;}
