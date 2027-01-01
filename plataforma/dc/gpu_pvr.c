// GPU CXD8654Q no PowerVR2. A VRAM de 2 MB fica espelhada na RAM; as texturas usadas sao decodificadas para ARGB1555 num cache na VRAM do Dreamcast.
// O PS1 nao tem profundidade: cada primitiva recebe um Z maior que a anterior, e a ordem de pintura vira teste de profundidade.
//   opaca sem texel vazio -> lista OP; com texel vazio -> PT; semitransparente e reforco de brilho -> TR, na ordem de envio.
#include <kos.h>
#include "../nucleo.h"
#include "gpu_pvr.h"
u16 vram[1024*1024] __attribute__((aligned(32)));
Gpu gpu={.estado=0x14802000};int gpu_pula;PvrConta pvr_conta;
#define PIX(x,y) vram[((y)&1023)*1024+((x)&1023)]
#define S11(v) ((s32)((u32)(v)<<21)>>21)
static u32 fila[16],nf,falta;static struct{u32 x,y,w,h,i,n;int le,grava;}tr;static u32 poli,pcor,pxy,pprox,pop;      // polilinha: 1 cor unica, 2 espera a cor, 3 espera o ponto
// ---- versoes da VRAM em blocos de 32x16: dizem quando uma textura decodificada envelheceu
static u32 ver[64][32],relogio=1;
static void tocou(u32 x,u32 y,u32 w,u32 h){relogio++;if(!w||!h)return;for(u32 j=y>>4;j<=(y+h-1)>>4;j++)for(u32 i=x>>5;i<=(x+w-1)>>5;i++)ver[j&63][i&31]=relogio;}
static u32 idade(u32 x,u32 y,u32 w,u32 h){u32 m=0;for(u32 j=y>>4;j<=(y+h-1)>>4;j++)for(u32 i=x>>5;i<=(x+w-1)>>5;i++){u32 v=ver[j&63][i&31];if(v>m)m=v;}return m;}
// ---- cache de texturas
typedef struct Tex{struct Tex*prox;u32 ch,jan,ver,somap;pvr_ptr_t mem;u32 usado,visto;u8 u0,v0,lw,lh,vazio,semi,opaco,viva;u32 m2,m3;float iu,iv;}Tex;
#define NTEX 1024
static Tex tex[NTEX];static Tex*balde[256];static u32 quadro=1;static u16 bloco[256*256] __attribute__((aligned(32)));
static inline u16 cor16(u16 p){return p?(u16)(0x8000|(p&31)<<10|(p&0x3e0)|(p>>10&31)):0;}
static void soltar(Tex*t){Tex**p=&balde[(t->ch^t->ch>>10^t->jan)&255];while(*p&&*p!=t)p=&(*p)->prox;if(*p)*p=t->prox;if(t->mem)pvr_mem_free(t->mem);t->mem=0;t->viva=0;}
static Tex*velha(void){Tex*m=0;for(int i=0;i<NTEX;i++)if(tex[i].viva&&tex[i].usado+2<quadro&&(!m||tex[i].usado<m->usado))m=&tex[i];return m;}
static pvr_ptr_t reservar(u32 n){for(;;){pvr_ptr_t p=pvr_mem_malloc(n);if(p)return p;Tex*v=velha();if(!v)return 0;pvr_conta.expulsas++;soltar(v);}}
static u32 px(Tex*t){return (t->ch&15)<<6;}static u32 py(Tex*t){return (t->ch>>4&3)<<8;}
static u32 paleta(Tex*t,u16*pal){u32 n=(t->ch>>6&3)==0?16:256,cl=t->ch>>8;const u16*p=&PIX((cl&63)<<4,cl>>6&1023);u32 s=2166136261u;for(u32 i=0;i<n;i++){pal[i]=p[i];s=(s^p[i])*16777619u;}return s;}
// Dois pontos de 15 bits por vez: 0 e transparente, o resto troca vermelho e azul
static inline u32 cor32(u32 w){u32 c=0x80008000u|(w&0x001f001fu)<<10|(w&0x03e003e0u)|(w>>10&0x001f001fu);if(!(w&0xffff))c&=0xffff0000u;if(!(w>>16))c&=0xffff;return c;}
static void decodificar(Tex*t){
    static u8 des[256];if(!des[255])for(int i=0;i<256;i++)des[i]=(u8)((i&1)|(i>>1&2)|(i>>2&4)|(i>>3&8));     // junta os bits pares
    static u16 pal[256],conv[256];u32 tp=t->ch>>6&3,w=1u<<t->lw,h=1u<<t->lh,vz=0,sm=0,op=0;u16*d=bloco;
    if(tp<2){t->somap=paleta(t,pal);u32 n=tp?256:16;for(u32 i=0;i<n;i++)conv[i]=cor16(pal[i]);}
    u32 menor=w<h?w:h;const u16*base=&vram[(py(t)+t->v0)*1024+px(t)];u32 tot=w*h/16,lado=menor*menor/16;
    for(u32 k=0;k<tot;k++){                     // blocos de 4x4 na ordem entrelacada do PVR (Y no bit 0)
        u32 q=k/lado,r=k%lado,by=des[r&255]|des[r>>8&255]<<4,bx=des[r>>1&255]|des[r>>9&255]<<4;
        bx=bx*4+(w>h?q*menor:0);by=by*4+(h>w?q*menor:0);
        u16 l[4][4];u32 u=t->u0+bx;const u16*s=base+by*1024;
        if(tp==2&&!((u32)(s+u)&3)){u32*D=(u32*)d;const u32*A=(const u32*)(s+u),*B=(const u32*)(s+u+1024),*C=(const u32*)(s+u+2048),*E=(const u32*)(s+u+3072);d+=16;
#define PAR(o,P,Q) {u32 a=P,b=Q;if(!(a&0xffff)||!(a>>16)||!(b&0xffff)||!(b>>16)){vz=1;u32 e=(a&0xffff?a:a|0x8000)&(b&0xffff?b:b|0x8000),g=(a>>16?a:a|0x80000000u)&(b>>16?b:b|0x80000000u);op|=~e&0x8000;op|=~g&0x80000000u;}else op|=~(a&b)&0x80008000u;sm|=(a|b)&0x80008000u;a=cor32(a);b=cor32(b);D[o]=(a&0xffff)|b<<16;D[o+1]=a>>16|(b&0xffff0000u);}
            PAR(0,A[0],B[0])PAR(2,C[0],E[0])PAR(4,A[1],B[1])PAR(6,C[1],E[1])continue;}
        for(int y=0;y<4;y++,s+=1024){
            if(tp==0){u32 z=s[u>>2];for(int x=0;x<4;x++,z>>=4){u16 p=pal[z&15];if(!p)vz=1;else if(p&0x8000)sm=1;else op=1;l[y][x]=conv[z&15];}}
            else if(tp==1){u32 z=s[u>>1]|s[(u>>1)+1]<<16;for(int x=0;x<4;x++,z>>=8){u16 p=pal[z&255];if(!p)vz=1;else if(p&0x8000)sm=1;else op=1;l[y][x]=conv[z&255];}}
            else for(int x=0;x<4;x++){u16 p=s[u+x];if(!p)vz=1;else if(p&0x8000)sm=1;else op=1;l[y][x]=cor16(p);}}
        static const u8 ox[16]={0,0,1,1,0,0,1,1,2,2,3,3,2,2,3,3},oy[16]={0,1,0,1,2,3,2,3,0,1,0,1,2,3,2,3};
        for(int i=0;i<16;i++)*d++=l[oy[i]][ox[i]];}
    pvr_txr_load(bloco,t->mem,(w*h*2+31)&~31u);t->vazio=vz;t->semi=sm!=0;t->opaco=op!=0;t->ver=relogio;pvr_conta.decod++;pvr_conta.kb+=w*h>>9;}
static void conferir(Tex*t){                    // uma vez por quadro: a regiao ou a paleta mudaram?
    t->visto=quadro;u32 tp=t->ch>>6&3,esc=2-tp,x=px(t)+(t->u0>>esc),w=(1u<<t->lw)>>esc;if(!w)w=1;
    if(idade(x,py(t)+t->v0,w,1u<<t->lh)>t->ver){decodificar(t);return;}
    if(tp<2){u32 cl=t->ch>>8,cx=(cl&63)<<4;if(idade(cx,cl>>6&1023,tp?256:16,1)>t->ver){static u16 p[256];if(paleta(t,p)!=t->somap)decodificar(t);else t->ver=relogio;}}}
static Tex*textura_(u32 u0,u32 v0,u32 u1,u32 v1,u32 ch,u32 jan,u32 rep);
static inline Tex*textura(u32 u0,u32 v0,u32 u1,u32 v1,u32 clut){
    u32 tp=gpu.tp>2?2:gpu.tp,ch=gpu.tx>>6|(gpu.ty>>8)<<4|tp<<6|(tp<2?(clut&0xffff)<<8:0),jan=0,rep=0;
    if(gpu.jmx|gpu.jmy){                         // janela de textura: decodifica so o ladrilho e repete
        jan=1u<<31|gpu.jmx|gpu.jmy<<5|gpu.jox<<10|gpu.joy<<15;rep=1;
        u32 lw=(~(gpu.jmx*8)&255)+1,lh=(~(gpu.jmy*8)&255)+1;u0=(gpu.jox&gpu.jmx)*8;v0=(gpu.joy&gpu.jmy)*8;u1=u0+lw-1;v1=v0+lh-1;}
    {static Tex*u;if(u&&u->viva&&u->ch==ch&&u->jan==jan&&u->visto==quadro&&u0>=u->u0&&v0>=u->v0&&u1<u->u0+(1u<<u->lw)&&v1<u->v0+(1u<<u->lh))return u;
    Tex*r=textura_(u0,v0,u1,v1,ch,jan,rep);return u=r;}}
static __attribute__((noinline)) Tex*textura_(u32 u0,u32 v0,u32 u1,u32 v1,u32 ch,u32 jan,u32 rep){
    u32 b=(ch^ch>>10^jan)&255;Tex*t,*igual=0;
    for(t=balde[b];t;t=t->prox)if(t->ch==ch&&t->jan==jan){if(u0>=t->u0&&v0>=t->v0&&u1<t->u0+(1u<<t->lw)&&v1<t->v0+(1u<<t->lh)){t->usado=quadro;if(t->visto!=quadro)conferir(t);return t;}if(!igual)igual=t;}
    if(igual&&!rep){if(igual->u0<u0)u0=igual->u0;if(igual->v0<v0)v0=igual->v0;u32 a=igual->u0+(1u<<igual->lw)-1,c=igual->v0+(1u<<igual->lh)-1;if(a>u1)u1=a;if(c>v1)v1=c;}
    u32 lw=3,lh=3;
    if(!rep){u0&=~7u;v0&=~7u;}
    while((1u<<lw)<u1-u0+1)lw++;while((1u<<lh)<v1-v0+1)lh++;
    if(!rep){if(u0+(1u<<lw)>256)u0=256-(1u<<lw);if(v0+(1u<<lh)>256)v0=256-(1u<<lh);}
    for(t=0;!t;){static u32 g;for(int i=0;i<NTEX;i++){g=(g+1)%NTEX;if(!tex[g].viva){t=&tex[g];break;}}if(!t){Tex*v=velha();if(!v)return 0;soltar(v);}}
    pvr_ptr_t m=reservar(2u<<(lw+lh));if(!m){pvr_conta.semmem++;return 0;}
    t->ch=ch;t->jan=jan;t->u0=u0;t->v0=v0;t->lw=lw;t->lh=lh;t->mem=m;t->viva=1;t->usado=t->visto=quadro;t->prox=balde[b];balde[b]=t;
    t->iu=1.0f/(1<<lw);t->iv=1.0f/(1<<lh);
    pvr_poly_hdr_t h;memset(&h,0,sizeof h);h.m2.u_size=lw-3;h.m2.v_size=lh-3;h.m2.u_clamp=h.m2.v_clamp=!rep;h.m2.fog_type=PVR_FOG_DISABLE;h.m2.shading=PVR_TXRENV_MODULATEALPHA;h.m2.alpha=1;
    h.m3.txr_base=to_pvr_txr_ptr(m);h.m3.pixel_mode=PVR_PIXEL_MODE_ARGB1555;t->m2=h.mode2;t->m3=h.mode3;
    decodificar(t);return t;}
// ---- listas do quadro
#define NPAL(n) ((n)/4)
typedef struct{u32*p,n,max,m1,m2,m3,cmd;}Lista;
static u32 buf_op[NPAL(384*1024)] __attribute__((aligned(32))),buf_pt[NPAL(384*1024)] __attribute__((aligned(32))),buf_tr[NPAL(320*1024)] __attribute__((aligned(32)));
static Lista op_={buf_op,0,NPAL(384*1024)},pt_={buf_pt,0,NPAL(384*1024)},tr_={buf_tr,0,NPAL(320*1024)};
static u32 ordem;static s32 base_y=-1;static u32 fundo;
static void limpar(void){op_.n=pt_.n=tr_.n=0;op_.cmd=pt_.cmd=tr_.cmd=0;ordem=0;}
#define CMD(lista,tex) (PVR_HDR_POLY<<29|1u<<23|(u32)(lista)<<24|PVR_STRIP_LEN_2<<18|(tex?1u<<3:0)|1u<<1)
static inline __attribute__((always_inline)) void linha_nova(u32*d){__asm__ volatile("movca.l r0,@%0"::"r"(d):"memory");}      // a linha inteira sera escrita: nao precisa le-la da RAM
static inline __attribute__((always_inline)) u32*cabeca(Lista*l,u32 lista,int tem_tex,u32 m1,u32 m2,u32 m3,u32 nv){
    if(__builtin_expect(l->n+8+8*nv>l->max,0)){pvr_conta.estouro++;return 0;}
    u32*d=l->p+l->n,cmd=CMD(lista,tem_tex);if(l->m3!=m3||l->m2!=m2||l->m1!=m1||l->cmd!=cmd){l->cmd=cmd;l->m1=m1;l->m2=m2;l->m3=m3;linha_nova(d);d[0]=cmd;d[1]=m1;d[2]=m2;d[3]=m3;d[4]=d[5]=d[6]=d[7]=0;d+=8;l->n+=8;}
    l->n+=8*nv;return d;}
#define ZGE (6u<<29)
#define COMTEX (1u<<25)
#define SEMZ (1u<<26)
#define MIST(s,d) ((u32)(s)<<29|(u32)(d)<<26)
typedef struct{s32 x,y;u32 u,v,c;}Vt;            // c: 0xBBGGRR como no comando
static inline u32 troca(u32 c){return __builtin_bswap32(c)>>8;}             // 0xBBGGRR -> 0xRRGGBB
static inline u32 cheio(u32 c){u32 h=c&0x808080;return (h<<1)-(h>>7);}       // FF em cada byte >= 80
static inline u32 dobro(u32 c){return troca(((c&0x7f7f7f)<<1)|cheio(c));}    // min(255,2c)
static inline u32 resto(u32 c){return troca(((c&0x7f7f7f)<<1|0x010101)&cheio(c));}     // max(0,2c-255)
static inline u32 forte_(u32 c){return ((c&0x7f7f7f)+0x777777)&c&0x808080;}  // algum byte > 136
static inline u32 direto(u32 c){return troca(c&0xffffff);}
static float fy_[2048];
static inline __attribute__((always_inline)) void por(u32*d,const Vt*v,int n,float z,Tex*t,u32 alfa,int modo){
    float iu=0,iv=0;s32 u0=0,v0=0;if(t){iu=t->iu;iv=t->iv;if(!t->jan){u0=t->u0;v0=t->v0;}}
    for(int i=0;i<n;i++,d+=8,v++){float*f=(float*)d;linha_nova(d);d[0]=i==n-1?0xf0000000u:0xe0000000u;f[1]=v->x*1.25f;f[2]=fy_[(v->y-base_y+1024)&2047];f[3]=z;
        if(t){f[4]=((s32)v->u-u0)*iu;f[5]=((s32)v->v-v0)*iv;}else d[4]=d[5]=0;
        d[6]=alfa|(modo==0?dobro(v->c):modo==1?resto(v->c):modo==2?0xffffff:direto(v->c));d[7]=0;}}
static void desenhar(const Vt*v,int n,u32 op,u32 clut);
// A tela mostra as 228 linhas uteis (10 a 237). Quando o jogo reduz a area por baixo (abertura e selecao), o recorte e feito aqui.
static void recortar(const Vt*v,int n,u32 op,u32 clut,s32 lim){
    for(int t=0;t<n-2;t++){const Vt*e[3]={v+t,v+t+1,v+t+2};Vt s[4];int k=0;
        for(int i=0;i<3;i++){const Vt*a=e[i],*b=e[(i+1)%3];int da=a->y<=lim,db=b->y<=lim;if(da)s[k++]=*a;
            if(da!=db){s32 m=lim-a->y,d=b->y-a->y;Vt*q=&s[k++];q->y=lim;q->x=a->x+(b->x-a->x)*m/d;q->u=(s32)a->u+((s32)b->u-(s32)a->u)*m/d;q->v=(s32)a->v+((s32)b->v-(s32)a->v)*m/d;q->c=0;
                for(int j=0;j<24;j+=8){s32 x=a->c>>j&255,y=b->c>>j&255;q->c|=(u32)(x+(y-x)*m/d)<<j;}}}
        if(k<3)continue;if(k==4){Vt x=s[2];s[2]=s[3];s[3]=x;}desenhar(s,k,op,clut);}}
static __attribute__((noinline)) void desenhar(const Vt*v,int n,u32 op,u32 clut){
    if(gpu.x2>=1023&&gpu.y2>=1023)return;        // antes de o jogo definir a area
    s32 b=gpu.y1<240?0:240;if(b!=base_y){limpar();base_y=b;}
    if(gpu.y2-b<230){int fora=0;for(int i=0;i<n;i++)fora+=v[i].y>gpu.y2+1;if(fora==n)return;if(fora){recortar(v,n,op,clut,gpu.y2+1);return;}}
    gpu.prims++;ordem++;float z=1.0f+ordem*0.001f;Tex*t=0;
    if(op&4){u32 u0=255,v0=255,u1=0,v1=0;for(int i=0;i<n;i++){u32 u=v[i].u>255?255:v[i].u,w=v[i].v>255?255:v[i].v;if(u<u0)u0=u;if(u>u1)u1=u;if(w<v0)v0=w;if(w>v1)v1=w;}
        t=textura(u0,v0,u1,v1,clut);if(!t)return;}
    int semi=(op&2)&&(!t||t->semi),cru=t&&(op&1);u32 ct=t?COMTEX:0,m2=t?t->m2:(u32)PVR_FOG_DISABLE<<22|1u<<20,m3=t?t->m3:0,*d;
    int cor=!t?3:cru?2:0;u32 forte=0;if(t&&!cru)for(int i=0;i<n;i++)forte|=forte_(v[i].c);
    if(!semi){
        // caminho comum, com as constantes conhecidas pelo compilador
        if(t&&!cru){if(t->vazio){if((d=cabeca(&pt_,PVR_LIST_PT_POLY,1,ZGE|COMTEX,m2|MIST(PVR_BLEND_SRCALPHA,PVR_BLEND_INVSRCALPHA),m3,n)))por(d,v,n,z,t,0xff000000,0);}
            else if((d=cabeca(&op_,PVR_LIST_OP_POLY,1,ZGE|COMTEX,m2|MIST(PVR_BLEND_ONE,PVR_BLEND_ZERO),m3,n)))por(d,v,n,z,t,0xff000000,0);}
        else if(t&&t->vazio){if((d=cabeca(&pt_,PVR_LIST_PT_POLY,1,ZGE|ct,m2|MIST(PVR_BLEND_SRCALPHA,PVR_BLEND_INVSRCALPHA),m3,n)))por(d,v,n,z,t,0xff000000,cor);}
        else if((d=cabeca(&op_,PVR_LIST_OP_POLY,!!t,ZGE|ct,m2|MIST(PVR_BLEND_ONE,PVR_BLEND_ZERO),m3,n)))por(d,v,n,z,t,0xff000000,cor);
        if(forte&&(d=cabeca(&tr_,PVR_LIST_TR_POLY,1,ZGE|SEMZ|ct,m2|MIST(PVR_BLEND_ONE,PVR_BLEND_ONE),m3,n))){por(d,v,n,z,t,0xff000000,1);pvr_conta.fortes++;}
        return;}
    pvr_conta.semi++;static const u32 mist[4]={MIST(PVR_BLEND_SRCALPHA,PVR_BLEND_INVSRCALPHA),MIST(PVR_BLEND_SRCALPHA,PVR_BLEND_ONE),MIST(PVR_BLEND_ZERO,PVR_BLEND_INVDESTCOLOR),MIST(PVR_BLEND_SRCALPHA,PVR_BLEND_ONE)};
    static const u32 alfa[4]={0x80000000,0xff000000,0xff000000,0x40000000};
    if((d=cabeca(&tr_,PVR_LIST_TR_POLY,!!t,ZGE|SEMZ|ct,m2|mist[gpu.abr],m3,n)))por(d,v,n,z,t,alfa[gpu.abr],cor);
    if(forte&&gpu.abr!=2&&(d=cabeca(&tr_,PVR_LIST_TR_POLY,1,ZGE|SEMZ|ct,m2|MIST(PVR_BLEND_SRCALPHA,PVR_BLEND_ONE),m3,n)))por(d,v,n,z,t,alfa[gpu.abr],1);}
static void mandar(Lista*l,u32 qual){pvr_list_begin(qual);if(l->n)pvr_prim(l->p,l->n*4);pvr_list_finish();}
static int preencheu;
void pvr_mostrar(void){                          // no vblank do jogo: entrega o quadro montado
    if(gpu_pula){pvr_conta.puladas++;limpar();return;}
    if(!op_.n&&!pt_.n&&!tr_.n&&!preencheu)return;
    if(gpu.estado&0x800000)op_.n=pt_.n=tr_.n=0;
    u64 a=timer_us_gettime64();pvr_wait_ready();pvr_conta.espera+=(u32)(timer_us_gettime64()-a);
    pvr_set_bg_color((fundo&255)/255.0f,(fundo>>8&255)/255.0f,(fundo>>16&255)/255.0f);
    u32 b=(op_.n+pt_.n+tr_.n)/8;if(b>pvr_conta.pior)pvr_conta.pior=b;
    pvr_scene_begin();mandar(&op_,PVR_LIST_OP_POLY);mandar(&tr_,PVR_LIST_TR_POLY);mandar(&pt_,PVR_LIST_PT_POLY);pvr_scene_finish();
    pvr_conta.cenas++;quadro++;preencheu=0;limpar();}
void pvr_ligar(void){
    pvr_init_params_t p={{PVR_BINSIZE_16,PVR_BINSIZE_0,PVR_BINSIZE_16,PVR_BINSIZE_0,PVR_BINSIZE_16},512*1024,0,0,1,3};
    dbglog_set_level(DBG_DEAD);            // sem VRAM o KOS avisa pela serial a cada tentativa, e isso custa caro
   
    for(int i=0;i<2048;i++)fy_[i]=(i-1024-10)*(480.0f/228);
    pvr_init(&p);PVR_SET(0x11c,0x80);limpar();}      // limiar do punch-through: alfa >= 0x80
// ---- comandos
static void pagina(u32 v){gpu.tx=(v&15)<<6;gpu.ty=(v&0x10)<<4|(v&0x800)>>2;gpu.abr=v>>5&3;gpu.tp=v>>7&3;gpu.estado=(gpu.estado&~0x9ffu)|(v&0x1ff)|(v&0x800);}
// Linha: quadrilatero com um ponto de espessura no eixo menor, com as duas pontas incluidas
static void linha(u32 c0,u32 p0,u32 c1,u32 p1,u32 op){
    if(gpu_pula)return;Vt a={S11(p0)+gpu.ox,S11(p0>>16)+gpu.oy,0,0,c0},b={S11(p1)+gpu.ox,S11(p1>>16)+gpu.oy,0,0,c1};s32 dx=b.x-a.x,dy=b.y-a.y,n=dx<0?-dx:dx,m=dy<0?-dy:dy;if(n>=1024||m>=1024)return;
    int deitada=n>=m;if(deitada?dx<0:dy<0){Vt t=a;a=b;b=t;}if(deitada)b.x++;else b.y++;
    Vt v[4]={a,b,a,b};if(deitada){v[2].y++;v[3].y++;}else{v[2].x++;v[3].x++;}desenhar(v,4,op&2,0);}
static void executar(const u32*f){
    u32 w=f[0],op=w>>24;
    if(gpu_pula&&op>=0x20&&op<0x80&&(op<0x40||op>=0x60)){if(op<0x40&&(op&4))pagina(f[op&16?5:4]>>16);return;}      // quadro sem desenho: so o estado (linhas seguem: a polilinha precisa ser consumida)
    if(op>=0x20&&op<0x40){Vt v[4];u32 n=op&8?4:3,p=1,clut=0;for(u32 i=0;i<n;i++){v[i].c=op&16&&i?f[p++]:w;u32 a=f[p++];v[i].x=S11(a)+gpu.ox;v[i].y=S11(a>>16)+gpu.oy;v[i].u=v[i].v=0;
            if(op&4){u32 t=f[p++];v[i].u=t&255;v[i].v=t>>8&255;if(!i)clut=t>>16;else if(i==1)pagina(t>>16);}}
        desenhar(v,n,op,clut);}
    else if(op>=0x60&&op<0x80){Vt v[4];s32 x=S11(f[1])+gpu.ox,y=S11(f[1]>>16)+gpu.oy;u32 p=2,u=0,t=0,clut=0,l,h;if(op&4){u=f[2]&255;t=f[2]>>8&255;clut=f[2]>>16;p=3;}
        switch(op>>3&3){case 0:l=f[p]&1023;h=f[p]>>16&1023;break;case 1:l=h=1;break;case 2:l=h=8;break;default:l=h=16;}if(!l||!h)return;
        for(int i=0;i<4;i++){v[i].x=x+(i&1?l:0);v[i].y=y+(i&2?h:0);v[i].u=u+(i&1?l:0);v[i].v=t+(i&2?h:0);v[i].c=w;}desenhar(v,4,op,clut);}
    else if(op>=0x40&&op<0x60){int g=op&16?1:0;linha(w,f[1],g?f[2]:w,f[2+g],op);if(op&8){poli=g?2:1;pcor=g?f[2]:w;pxy=f[2+g];pop=op;}}
    else if(op==2){u32 x=f[1]&0x3f0,y=f[1]>>16&1023,l=((f[2]&0x3ff)+15)&~15u,h=f[2]>>16&1023;u16 k=(u16)((w>>3&31)|(w>>11&31)<<5|(w>>19&31)<<10);gpu.preenche++;
        if(x<512&&y<480){if(h>200){fundo=w&0xffffff;preencheu=1;}}else{for(u32 j=0;j<h;j++)for(u32 i=0;i<l;i++)PIX(x+i,y+j)=k;tocou(x,y,l,h);}}
    else if(op>=0x80&&op<0xa0){u32 sx=f[1]&1023,sy=f[1]>>16&1023,dx=f[2]&1023,dy=f[2]>>16&1023,l=((f[3]&0xffff)-1&1023)+1,h=((f[3]>>16)-1&1023)+1;gpu.copias++;for(u32 j=0;j<h;j++)for(u32 i=0;i<l;i++)PIX(dx+i,dy+j)=PIX(sx+i,sy+j);tocou(dx,dy,l,h);}
    else if(op>=0xa0&&op<0xe0){tr.x=f[1]&1023;tr.y=f[1]>>16&1023;tr.w=((f[2]&0xffff)-1&1023)+1;tr.h=((f[2]>>16)-1&1023)+1;tr.i=0;tr.n=tr.w*tr.h;if(op<0xc0){tr.grava=1;gpu.envios++;}else{tr.le=1;gpu.estado|=0x08000000;}}
    else switch(op){
        case 0xe1:pagina(w);gpu.estado=(gpu.estado&~0x600u)|(w&0x600);break;
        case 0xe2:gpu.jmx=w&31;gpu.jmy=w>>5&31;gpu.jox=w>>10&31;gpu.joy=w>>15&31;break;
        case 0xe3:gpu.x1=w&1023;gpu.y1=w>>10&1023;break;case 0xe4:gpu.x2=w&1023;gpu.y2=w>>10&1023;break;
        case 0xe5:gpu.ox=S11(w);gpu.oy=S11(w>>11);break;case 0xe6:gpu.mascara=w&3;gpu.estado=(gpu.estado&~0x1800u)|(w&3)<<11;break;
        default:if(op>=0x20)aviso_("GP0 desconhecido",w,0);}}
static u32 tamanho(u32 op){
    if(op>=0x20&&op<0x40){u32 n=op&8?4:3;return 1+n+(op&4?n:0)+(op&16?n-1:0);}
    if(op>=0x40&&op<0x60)return op&16?4:3;if(op>=0x60&&op<0x80)return 2+(op&4?1:0)+((op&0x18)?0:1);
    if(op>=0x80&&op<0xa0)return 4;if(op>=0xa0&&op<0xe0)return 3;return op==2?3:1;}
void gpu_gp0(const u32*w,u32 n){
    while(n){
        if(tr.grava){                            // envio de imagem: copia linha a linha
            const u16*s=(const u16*)w;u32 m=2*n,k=tr.n-tr.i;if(k>m)k=m;u32 q=k;
            while(q){u32 x=tr.i%tr.w,r=tr.w-x;if(r>q)r=q;u32 cx=tr.x+x,y=tr.y+tr.i/tr.w;if(cx+r<=1024)memcpy(&PIX(cx,y),s,2*r);else for(u32 i=0;i<r;i++)PIX(cx+i,y)=s[i];s+=r;tr.i+=r;q-=r;}
            u32 g=(k+1)/2;w+=g;n-=g;if(tr.i>=tr.n){tr.grava=0;tocou(tr.x,tr.y,tr.w,tr.h);}continue;}
        if(poli){u32 v=*w++;n--;if((v&0xf000f000)==0x50005000)poli=0;else if(poli==2){pprox=v;poli=3;}else{u32 c=poli==3?pprox:pcor;linha(pcor,pxy,c,v,pop);pcor=c;pxy=v;if(poli==3)poli=2;}continue;}
        if(!nf){u32 t=tamanho(*w>>24);if(t<=n){executar(w);w+=t;n-=t;continue;}falta=t;}
        fila[nf++]=*w++;n--;if(nf==falta){nf=0;executar(fila);}}}
void gpu_gp1(u32 v){
    switch(v>>24){
    case 0:nf=0;poli=0;tr.grava=tr.le=0;gpu.estado=0x14802000;gpu.mascara=0;pagina(0);gpu.x1=gpu.y1=0;gpu.x2=gpu.y2=1023;gpu.ox=gpu.oy=0;gpu.jmx=gpu.jmy=gpu.jox=gpu.joy=0;break;
    case 1:nf=0;poli=0;tr.grava=0;break;case 2:break;
    case 3:gpu.estado=(gpu.estado&~0x800000u)|(v&1)<<23;break;case 4:gpu.estado=(gpu.estado&~0x60000000u)|(v&3)<<29;break;
    case 5:gpu.dx=v&1023;gpu.dy=v>>10&1023;break;case 6:gpu.hx1=v&0xfff;gpu.hx2=v>>12&0xfff;break;case 7:gpu.vy1=v&0x3ff;gpu.vy2=v>>10&0x3ff;break;
    case 8:gpu.estado=(gpu.estado&~0x7f0000u)|(v&0x3f)<<17|(v&0x40)<<10;break;
    case 0x10:gpu.info=(v&15)==7?2:0;break;case 9:case 0x20:break;
    default:aviso_("GP1 desconhecido",v,0);}}
u32 gpu_estado(void){return gpu.estado|0x02000000;}
u32 gpu_ler(void){
    if(!tr.le)return gpu.info;u32 v=0;for(int k=0;k<2&&tr.i<tr.n;k++,tr.i++)v|=(u32)PIX(tr.x+tr.i%tr.w,tr.y+tr.i/tr.w)<<16*k;
    if(tr.i>=tr.n){tr.le=0;gpu.estado&=~0x08000000u;}return v;}
// O jogo original as vezes fecha a lista em ciclo no ultimo quadro do replay. Ao reencontrar um elo, a lista segue da entrada seguinte da tabela. A marca de visita ocupa 8 bits por palavra da RAM.
static u8 visto[0x100000];static u8 vez;
void gpu_lista(CPU*c,u32 a){
    u32 vazio=0;if(!++vez){memset(visto,0,sizeof visto);vez=1;}
    while(!(a&0x800000)){
        a&=0x3ffffc;
        if(visto[a>>2]==vez){gpu.ciclos++;if(!vazio)return;a=vazio-4;vazio=0;if(visto[a>>2]==vez)return;continue;}
        visto[a>>2]=vez;u32 h=*(u32*)(c->ram+a),n=h>>24;
        if(a+4+4*n>0x400000)falha_(c,"lista de desenho invalida",a,h);
        if(n)gpu_gp0((u32*)(c->ram+a+4),n);else vazio=a;
        a=h;}}
