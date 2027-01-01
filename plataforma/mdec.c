// MDEC: o decodificador de imagens do PlayStation, usado no video de abertura. Formato conforme a documentacao publica (nocash psx-spx).
// O jogo entrega os dados e pede a saida em seguida, entao cada macrobloco e decodificado so quando a saida o pede, direto da RAM.
#include "mdec.h"
#include <string.h>
#if defined(DC)&&defined(__GNUC__)
#pragma GCC optimize("O3")
#endif
static u32 cmd;static const u16*ent,*ent_fim;static u8 qy[64],qc[64];static s16 S[64];static u16 mb[256];static int resta;
static const u8 zz[64]={0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};
MdecConta mdec_conta;
void mdec_controle(u32 v){if(v>>31){cmd=0;ent=ent_fim=0;resta=0;}}
void mdec_comando(u32 v){cmd=v;resta=0;}
u32 mdec_estado(void){return (ent<ent_fim||resta?0:0x80000000u)|0x18000000u|(cmd>>25&3)<<23|(cmd>>27&3)<<25;}
void mdec_entrada(const void*p,u32 n){
    switch(cmd>>29){
    case 2:memcpy(qy,p,n*4<64?n*4:64);if(cmd&1&&n>=32)memcpy(qc,(const u8*)p+64,64);break;
    case 3:for(int i=0;i<64&&i<(int)n*2;i++)S[i]=(s16)(((const s16*)p)[i]/8);break;
    case 1:ent=p;ent_fim=ent+2*n;resta=0;break;}}
#define S10(v) ((s32)((u32)(v)<<22)>>22)
// Um bloco 8x8: codigos de repeticao, dequantizacao e IDCT em duas passadas; devolve 0 no fim dos dados.
// A tabela e simetrica (linhas pares iguais ao espelho, impares com sinal trocado), entao metade das contas basta. So inteiros.
static int bloco(s16*o,const u8*q){
    static s16 b[64];static s32 m[64];u8 us[64];int nu=0;const u16*e=ent,*fim=ent_fim;while(e<fim&&*e==0xfe00)e++;if(e>=fim){ent=e;return 0;}
    u32 n=*e++,qe=n>>10&63,k=0,cols=0,ac=0;s32 v=S10(n)*(qe?q[0]:2);
    for(;;){if(v<-1024)v=-1024;if(v>1023)v=1023;u32 p=qe?zz[k]:k;if(v){b[p]=(s16)v;us[nu++]=(u8)p;cols|=1u<<(p&7);ac|=p;}
        if(e>=fim)break;n=*e++;k+=(n>>10&63)+1;if(k>63)break;v=qe?(S10(n)*(s32)(q[k]*qe)+4)>>3:S10(n)*2;}
    ent=e;
    if(!ac){s32 x=(b[0]*S[0]+0xfff)>>13;x=(x*S[0]+0xfff)>>13;b[0]=0;for(int i=0;i<64;i++)o[i]=(s16)x;return 1;}
    // colunas: m[linha+8*coluna_de_saida], guardado transposto para a segunda passada
    {static s32 pa[8][4],im[8][4];for(int y=0;y<8;y++)if(cols>>y&1)for(int x=0;x<4;x++)pa[y][x]=im[y][x]=0;
    for(int i=0;i<nu;i++){u32 p=us[i],y=p&7,z=p&~7u;s32 c=b[p];b[p]=0;const s16*t=S+z;s32*d=z&8?im[y]:pa[y];d[0]+=c*t[0];d[1]+=c*t[1];d[2]+=c*t[2];d[3]+=c*t[3];}
    for(int y=0;y<8;y++)if(cols>>y&1)for(int x=0;x<4;x++){s32 g=pa[y][x]+0xfff,h=im[y][x];m[y+8*x]=(g+h)>>13;m[y+8*(7-x)]=(g-h)>>13;}}
    u8 zs[8];int nz=0;for(int z=0;z<8;z++)if(cols>>z&1)zs[nz++]=(u8)z;
    for(int x=0;x<8;x++,o+=8){const s32*r=m+8*x;
        if(cols==1){s16 w=(s16)((r[0]*S[0]+0xfff)>>13);for(int i=0;i<8;i++)o[i]=w;continue;}
        s32 a0=0xfff,a1=0xfff,a2=0xfff,a3=0xfff,h0=0,h1=0,h2=0,h3=0;
        for(int i=0;i<nz;i++){u32 z=zs[i];s32 c=r[z];const s16*t=S+8*z;if(z&1){h0+=c*t[0];h1+=c*t[1];h2+=c*t[2];h3+=c*t[3];}else{a0+=c*t[0];a1+=c*t[1];a2+=c*t[2];a3+=c*t[3];}}
        o[0]=(s16)((a0+h0)>>13);o[7]=(s16)((a0-h0)>>13);o[1]=(s16)((a1+h1)>>13);o[6]=(s16)((a1-h1)>>13);o[2]=(s16)((a2+h2)>>13);o[5]=(s16)((a2-h2)>>13);o[3]=(s16)((a3+h3)>>13);o[4]=(s16)((a3-h3)>>13);}
    return 1;}
// cor: brilho + desvio de croma -> 5 bits, por tabela; o croma vale para 2x2 pontos
#define TB 4096
static u8 tab[2*TB];static int tab_inv=-1;
static int lm(int v,int l){return v<-l?-l:v>l?l:v;}
static int macro(void){
    static s16 cr[64],cb[64],y[64];if(!bloco(cr,qc)||!bloco(cb,qc))return 0;int x15=cmd>>25&1?0x8000:0,inv=cmd>>26&1?0:0x80;
    if(inv!=tab_inv){for(int i=0;i<2*TB;i++)tab[i]=(u8)(((i-TB<-128?-128:i-TB>127?127:i-TB)^inv)&0xff)>>3;tab_inv=inv;}
    for(int q=0;q<4;q++){if(!bloco(y,qy))return 0;int cx=q&1?4:0,cy=q&2?4:0;const s16*Y=y;u16*D=mb+(q&2?128:0)+(q&1?8:0);
        for(int j=0;j<4;j++,Y+=16,D+=32)for(int i=0;i<4;i++){int c=(cy+j)*8+cx+i;s32 R=lm(cr[c],1000),B=lm(cb[c],1000);
            const u8*r=tab+TB+((359*R+128)>>8),*g=tab+TB-((88*B+183*R+128)>>8),*b=tab+TB+((454*B+128)>>8);
#define PONTO_(k) {s32 v=lm(Y[2*i+(k&1)+(k&2?8:0)],2000);D[2*i+(k&1)+(k&2?16:0)]=(u16)(r[v]|g[v]<<5|b[v]<<10|x15);}
            PONTO_(0)PONTO_(1)PONTO_(2)PONTO_(3)}}
    mdec_conta.macros++;return 1;}
int mdec_saida(void*d,u32 n){                      // so cor de 15 bits; 0 se o jogo pedir outro formato
    if((cmd>>27&3)!=3)return 0;u16*o=d;n*=2;
    while(n){if(!resta){if(!macro()){memset(o,0,2*n);return 1;}resta=256;}u32 k=n<(u32)resta?n:(u32)resta;memcpy(o,mb+256-resta,2*k);o+=k;n-=k;resta-=k;}return 1;}
