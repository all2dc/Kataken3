// EEPROM do jogo (recordes, ajustes, contadores) no VMU: arquivo KATAKEN3.EEP, lido na partida e regravado quando o jogo para de escrever.
// A gravacao leva segundos, entao roda em outra linha de execucao. Sem cartao, o jogo segue com a EEPROM do disco.
#include <kos.h>
#include <dc/vmufs.h>
#include <dc/vmu_pkg.h>
#include "../nucleo.h"
#include "cartao.h"
#define NOME "KATAKEN3.EEP"
#define TAM 0x800
CartaoConta cartao_conta;
static u8 copia[TAM],icone[512];static semaphore_t acorda=SEM_INITIALIZER(0);static volatile int ocupada;static u32 gravada;
static u32 soma(const u8*p){u32 h=2166136261u;for(int i=0;i<TAM;i++)h=(h^p[i])*16777619u;return h;}
static void tirar(u8*d){for(int i=0;i<TAM;i++)d[i]=dados.eeprom[2*i];}
static maple_device_t*cartao(int i){return maple_enum_type(i,MAPLE_FUNC_MEMCARD);}
// procura em todos os cartoes; so aceita arquivo integro (o CRC e do proprio formato do VMU)
static int ler_de(maple_device_t*d,u8*o){void*b=0;int n=0,ok=0;vmu_pkg_t p;
    if(vmufs_read(d,NOME,&b,&n)<0||!b)return 0;if(vmu_pkg_parse(b,n,&p)==0&&p.data_len==TAM){memcpy(o,p.data,TAM);ok=1;}else cartao_conta.erros++;free(b);return ok;}
static int gravar_em(maple_device_t*d){
    vmu_pkg_t p;memset(&p,0,sizeof p);strcpy(p.desc_short,"KATAKEN3");strcpy(p.desc_long,"Recordes e ajustes");strcpy(p.app_id,"KATAKEN3");p.icon_cnt=1;p.icon_data=icone;p.data=copia;p.data_len=TAM;
    p.icon_pal[0]=0xf008;p.icon_pal[1]=0xffc0;u8*b=0;int n=0;if(vmu_pkg_build(&p,&b,&n)<0||!b)return 0;int r=vmufs_write(d,NOME,b,n,VMUFS_OVERWRITE);free(b);return r==0;}
static void*linha(void*x){(void)x;for(;;){sem_wait(&acorda);int ok=0;u64 a=timer_us_gettime64();u8*v=malloc(TAM);
    // primeiro o cartao que ja tem o arquivo, depois qualquer um com espaco
    for(int q=0;q<2&&!ok;q++){maple_device_t*d;for(int i=0;!ok&&(d=cartao(i));i++){if(!q&&!(v&&ler_de(d,v)))continue;ok=gravar_em(d);}}
    free(v);cartao_conta.us=(u32)(timer_us_gettime64()-a);if(ok){cartao_conta.gravou++;gravada=soma(copia);cartao_conta.soma=gravada;}else cartao_conta.erros++;ocupada=0;}return 0;}
void cartao_iniciar(int usar){
    for(int y=0;y<32;y++)for(int x=0;x<32;x++){int t=y/4,l=x/4,p=(t==1||t==6)?l>=2&&l<=5:(t==3||t==4)?l>=3&&l<=5:(t==2||t==5)?l==5||l==4:0;if(p)icone[y*16+x/2]|=x&1?1:16;}
    static u8 v[TAM];maple_device_t*d;if(usar)for(int i=0;(d=cartao(i));i++)if(ler_de(d,v)){for(int k=0;k<TAM;k++)dados.eeprom[2*k]=v[k];cartao_conta.leu=1;break;}
    tirar(v);gravada=cartao_conta.soma=soma(v);if(usar){kthread_attr_t a={.create_detached=1,.stack_size=16384,.prio=PRIO_DEFAULT+1,.label="vmu"};if(!thd_create_ex(&a,linha,0))usar=0;}
    if(!usar)ocupada=1;}
// chamada a cada quadro: um segundo sem escrita e conteudo novo, grava
void cartao_quadro(void){static u32 tentou;if(!eeprom_em||ocupada||quadros-eeprom_em<60||tentou==eeprom_em)return;tentou=eeprom_em;tirar(copia);if(soma(copia)==gravada)return;ocupada=1;sem_signal(&acorda);}
