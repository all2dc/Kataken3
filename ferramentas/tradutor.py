"""Traduz o programa principal (MIPS I) para C, uma funcao C por funcao original.

Uso: python ferramentas/tradutor.py [--saida build/jogo] [--partes 24]
Entradas: dados/jogo.bin, dados/switches.tsv (switches.py), enderecos/funcoes.txt.
Saidas: jogo_NN.c, tabela.c (endereco -> funcao) e jogo.h, sobre plataforma/mips.h.
Atrasos de desvio e de carga sao resolvidos aqui. Casos que a traducao nao representa param a geracao.
"""
import argparse,struct,collections
from pathlib import Path
B,LO,HI=0x80010000,0x801899f4,0x801fc6f8
g=Path('dados/jogo.bin').read_bytes()
REMENDO={0x801f0500,0x801f0504}   # loop_principal troca ADD por ADDU em RAM
def W(a):
    w=struct.unpack_from('<I',g,a-B)[0]
    return w|1 if a in REMENDO else w
s16=lambda w:((w&0xffff)^0x8000)-0x8000
dentro=lambda a:LO<=a<HI or 0x80010000<=a<0x80010008
SW={}
for l in Path('dados/switches.tsv').read_text().splitlines()[1:]:
    a,t,n,d=l.split('\t');SW[int(a,16)]=(int(t,16),int(n),[int(x,16) for x in d.split()])
def campos(w):return w>>26,w>>21&31,w>>16&31,w>>11&31,w>>6&31,w&63
def desvio(a):
    """None, ou (tipo, alvo): cond, j, jal, jr, jalr."""
    w=W(a);op,rs,rt,rd,sh,f=campos(w)
    if op in(1,4,5,6,7):
        t=a+4+4*s16(w)
        if op==1:
            if rt&16:raise SystemExit(f'bltzal {a:08x}')
            return ('j' if rt==1 and rs==0 else 'cond'),t
        return ('j' if (op==4 and rs==rt) or (op==6 and rs==0) else 'cond'),t
    if op in(2,3):return ('j','jal')[op-2],(a+4&0xf0000000)|(w&0x3ffffff)<<2
    if op==0 and f==8:return 'jr',rs
    if op==0 and f==9:return 'jalr',rs
def le(w):
    op,rs,rt,rd,sh,f=campos(w)
    if w==0:return set()
    if op==0:
        if f in(0,2,3):return{rt}
        if f in(8,9,17,19):return{rs}
        if f in(16,18,12,13):return set()
        return{rs,rt}
    if op==1 or op in(6,7) or 8<=op<=14 or 32<=op<=37 and op not in(34,38):return{rs}
    if op in(34,38,4,5,40,41,42,43,46):return{rs,rt}
    if op in(16,18):return{rt} if rs in(4,6) else set()
    if op in(50,58):return{rs}
    return set()
def carga(w):
    op,rs,rt,*_=campos(w)
    if op in(32,33,34,35,36,37,38):return rt
    if op in(16,18) and rs in(0,2):return rt
def grava(w):
    op,rs,rt,rd,sh,f=campos(w)
    if op==0:return rd if f not in(8,12,13,17,19,24,25,26,27) else 0
    if 8<=op<=15 or carga(w) is not None:return rt
    return 0
GTE_RAPIDO={0x1400006,0x0280030,0x198003d,0x0486012,0x118043f,0x041e012,0x0a00428,0x049e012,0x178000c,0x0180001,0x108041b,0x190003d,0x170000c,0x0a80428}
def instr(a,w,destino=None,lento=True,flag=False):
    """C de uma instrucao que nao desvia. destino troca o registrador de uma carga atrasada."""
    op,rs,rt,rd,sh,f=campos(w);i=s16(w);x,y=N(rs),N(rt);G='L' if lento else 'l';H='S' if lento else 'g'
    if w==0:return ''
    D=lambda r,e:f'{destino or N(r)}={e};' if r else (f'(void)({e});' if carga(w) is not None else '')
    ad=f'{x}+({i})' if rs else f'0x{i&0xffffffff:08x}u'
    if op==0:
        if f==12:return f'syscall_(c,0x{a:08x}u);'
        if f==13:return f'break_(c,0x{a:08x}u,{w>>6&0xfffff});'
        if f==16:return D(rd,'r32')
        if f==18:return D(rd,'r33')
        if f==17:return f'r32={x};'
        if f==19:return f'r33={x};'
        if f in(24,25):return f'mult{"u" if f==25 else ""}_(r32,r33,{x},{y});'
        if f in(26,27):return f'div{"u" if f==27 else ""}_(r32,r33,{x},{y});'
        e={0:f'{y}<<{sh}',2:f'{y}>>{sh}',3:f'(u32)((s32){y}>>{sh})',4:f'{y}<<({x}&31)',6:f'{y}>>({x}&31)',7:f'(u32)((s32){y}>>({x}&31))',
           32:f'soma_(c,0x{a:08x}u,{x},{y})',33:f'{x}+{y}',34:f'sub_(c,0x{a:08x}u,{x},{y})',35:f'{x}-{y}',36:f'{x}&{y}',37:f'{x}|{y}',
           38:f'{x}^{y}',39:f'~({x}|{y})',42:f'(u32)((s32){x}<(s32){y})',43:f'(u32)({x}<{y})'}
        if f not in e:raise SystemExit(f'op {a:08x} {w:08x}')
        if f==32 and rd==0:return f'(void){e[f]};'
        return D(rd,e[f])
    if op==8:return D(rt,f'soma_(c,0x{a:08x}u,{x},{i&0xffffffff}u)')
    if op==9:return D(rt,ad)
    if op==10:return D(rt,f'(u32)((s32){x}<({i}))')
    if op==11:return D(rt,f'(u32)({x}<{i&0xffffffff}u)')
    if op in(12,13,14):return D(rt,f'{x}{"&|^"[op-12]}{w&0xffff}u')
    if op==15:return D(rt,f'0x{w&0xffff:04x}0000u')
    if op in(32,33,35,36,37):return D(rt,{32:f'(u32)(s32)(s8){G}8',33:f'(u32)(s32)(s16){G}16',35:G+'32',36:f'(u32){G}8',37:f'(u32){G}16'}[op]+f'(c,{ad})')
    if op in(34,38):return D(rt,f'{"lwl_" if op==34 else "lwr_"}(c,{ad},{y})')
    if op in(40,41,43):return f'{H}{ {40:8,41:16,43:32}[op]}(c,{ad},{y});'
    if op in(42,46):return f'{"swl_" if op==42 else "swr_"}(c,{ad},{y});'
    if op==16:
        if rs==0:return D(rt,f'c->cp0[{rd}]')
        if rs==4:return f'mtc0_(c,{rd},{y});'
        if w==0x42000010:return 'rfe_(c);'
    if op==18:
        if rs==0:return D(rt,f'mfc2(c,{rd})')
        if rs==2:return D(rt,f'c->gc[{rd}]')
        if rs==4:return f'mtc2(c,{rd},{y});'
        if rs==6:return f'ctc2(c,{rd},{y});'
        if rs>=16:return (f'gte_{w&0x1ffffff:07x}(c);' if w&0x1ffffff in GTE_RAPIDO and not flag else f'gte_(c,0x{w&0x1ffffff:07x}u);')
    if op==50:return f'mtc2(c,{rt},{G}32(c,{ad}));'
    if op==58:return f'{H}32(c,{ad},mfc2(c,{rt}));'
    raise SystemExit(f'op {a:08x} {w:08x}')
def corpo(e,F):
    """Instrucoes de uma funcao, sem entrar em outra entrada."""
    v=set();p=[e];alvos=set()
    while p:
        a=p.pop()
        while a not in v and dentro(a) and (a==e or a not in F):
            v.add(a);d=desvio(a)
            if not d:a+=4;continue
            t,x=d
            if t=='jr':
                if a in SW:
                    for k in SW[a][2]:alvos.add(k);p.append(k)
                break
            if t in('cond','j'):alvos.add(x);p.append(x)
            if t=='j':break
            alvos.add(a+8);a+=8
    return v,alvos
def entradas():
    """Alvos de jal, ponteiros montados em codigo e ponteiros em dados que nao sao de switch."""
    # 80189C8C: meio do laco principal, logo apos o ponto de sincronismo dos rastros
    F={0x80010000,0x80189c8c};motivo=collections.Counter()
    tabs={t+4*i for t,n,_ in SW.values() for i in range(n)}
    for a in range(LO,HI,4):
        w=W(a)
        if w>>26==3:F.add((w&0x3ffffff)<<2|0x80000000)
    motivo['jal']=len(F)
    idx={int(x,16) for l in Path('enderecos/funcoes.txt').read_text().splitlines() if l[:1]!='#' for x in l.split()}
    for a in range(B,B+len(g)-3,4):
        if not LO<=a<HI and a not in tabs and W(a) in idx:F.add(W(a))
    motivo['dados']=len(F)-sum(motivo.values())
    for a in range(LO,HI,4):
        w=W(a)
        if w>>26!=15:continue
        r=w>>16&31
        for k in range(a+4,min(a+40,HI),4):
            z=W(k)
            if z>>26 in(9,13) and z>>21&31==r:
                t=((w&0xffff)<<16)+(s16(z) if z>>26==9 else z&0xffff)&0xffffffff
                if t in idx:F.add(t)
                break
    motivo['codigo']=len(F)-sum(motivo.values())
    return F,idx,motivo
TUDO=(1<<34)-2                         # r1..r31, 32=hi, 33=lo
RAIZES={0x80010000,0x80189c8c,0x801f1674}   # inicio, laco principal (rastros) e despachante de interrupcoes
FIEL={0x8019c9e0}                      # o reprodutor de rastros le S2 durante este laco
FW_USO=sum(1<<r for r in(2,3,4,5,6,7,9,29,31));FW_DEF=1<<2|1<<3
SYS_USO=sum(1<<r for r in(2,4,5,6));SYS_DEF=1<<2
N=lambda r:f'r{r}' if r else '0u'
def usos(w):
    op,rs,rt,rd,sh,f=campos(w);m=sum(1<<r for r in le(w))
    if op==0 and w and f==16:m|=1<<32
    if op==0 and w and f==18:m|=1<<33
    return m&~1
def defs(w):
    op,rs,rt,rd,sh,f=campos(w);m=1<<grava(w)
    if op==0 and w:
        if f==17:m|=1<<32
        if f==19:m|=1<<33
        if f in(24,25,26,27):m|=3<<32
    return m&~1
def lento(v):
    """A funcao pode acessar hardware? Se nao, seus acessos dispensam o teste de regiao."""
    a0=min(v)
    if 0x801b0800<=a0<0x801b0d00 or 0x801e7000<=a0<0x801ef000 or 0x801f1500<=a0<0x801fc000:return True
    for a in v:
        w=W(a)
        if w>>26!=15:continue
        h=w&0xffff
        if 0x1f00<=h<=0x1fff and h!=0x1f80 or h in(0x9f80,0xbf80):return True
        if h==0x1f80:
            for k in range(a+4,min(a+40,HI),4):      # o primeiro uso do registrador diz se e scratchpad
                z=W(k)
                if z>>21&31==w>>16&31 and z>>26:
                    if not -4<=s16(z)<0x400:return True
                    break
    return False
def ponteiros(F):
    """Funcoes cujo endereco aparece em dados ou e montado em codigo."""
    tabs={t+4*i for t,n,_ in SW.values() for i in range(n)};T=set()
    for a in range(B,B+len(g)-3,4):
        if not LO<=a<HI and a not in tabs and W(a) in F:T.add(W(a))
    for a in range(LO,HI,4):
        w=W(a)
        if w>>26!=15:continue
        r=w>>16&31
        for k in range(a+4,min(a+40,HI),4):
            z=W(k)
            if z>>26 in(9,13) and z>>21&31==r:
                t=((w&0xffff)<<16)+(s16(z) if z>>26==9 else z&0xffff)&0xffffffff
                if t in F:T.add(t)
    return T-{0x801b16e4}        # tratador de falhas, copiado para o vetor de excecao; ninguem o chama
def vida(IT,T,teste):
    """Vida dos registradores entre funcoes, ate o ponto fixo.
    USO: lidos antes de escritos (a funcao e tudo que ela chama). DEF: talvez escritos. SAI: lidos por alguem depois da volta.
    Quem talvez escreve um registrador lido depois tambem o "usa" na volta; por isso o valor antigo sempre chega certo."""
    DEF={e:0 for e in IT};USO={e:0 for e in IT};SAI={e:TUDO if teste else 0 for e in IT};DEF['sys'],USO['sys'],SAI['sys']=SYS_DEF,SYS_USO,0
    prox={e:set() for e in IT}
    for e,L in IT.items():
        for i in L:
            if i[0]=='C' and i[1]!='sys':prox[e].add(i[1])
            if i[0]=='J':prox[e]|={j[1] for _,j in i[1] if j[0]=='T'}
    pro={e:sum_or(i[2] for i in L if i[0]=='I')|(FW_DEF if any(i[0]=='F' for i in L) else 0)|(SYS_DEF if any(i[:2]==('C','sys') for i in L) else 0) for e,L in IT.items()}
    DEF['ind']=0;mudou=True
    while mudou:
        mudou=False
        for e in IT:
            m=pro[e]
            for x in prox[e]:m|=DEF[x]
            if m!=DEF[e]:DEF[e]=m;mudou=True
        m=sum_or(DEF[t] for t in T)
        if m!=DEF['ind']:DEF['ind']=m;mudou=True
    quem=collections.defaultdict(set)
    for e in IT:
        for x in prox[e]:quem[x].add(e)
    USO['ind']=0;SAI['ind']=0;VIVO={e:{} for e in IT};fila=collections.deque(IT);na=set(IT);voltas=0
    def por(x):
        if x not in na:na.add(x);fila.append(x)
    def sai(x,m):
        if m&~SAI[x]:
            SAI[x]|=m
            if x=='ind':
                for t in T:sai(t,SAI['ind'])
            elif x!='sys':por(x)
    CP={}
    for e,L in IT.items():
        o=[];u=d=0
        for n,i in enumerate(L):
            if i[0]=='I':u|=i[1]&~d;d|=i[2];continue
            if u or d:o.append((-1,('I',u,d)));u=d=0
            o.append((n,i))
        if u or d:o.append((-1,('I',u,d)))
        CP[e]=o[::-1]
    while fila:
        e=fila.popleft();na.discard(e);voltas+=1;L=CP[e];V=VIVO[e];fiel=1<<18 if e in FIEL else 0
        while True:
            m=0;mud=False
            for n,i in L:
                k=i[0]
                if k=='I':m=m&~i[2]|i[1]
                elif k=='L':
                    if V.get(i[1],-1)!=m:V[i[1]]=m;mud=True
                elif k=='C':
                    m|=fiel;V[('d',n)]=m;sai(i[1],m);m=USO[i[1]]|m&~DEF[i[1]]
                elif k=='J':
                    if not i[2]:m=0
                    for _,j in i[1]:
                        if j[0]=='G':m|=V.get(j[1],0)|(fiel if j[2] else 0)
                        else:sai(j[1],SAI[e]);m|=USO[j[1]]|SAI[e]&DEF[e]&~DEF[j[1]]
                elif k=='V':m=SAI[e]&DEF[e]
                elif k=='F':m=FW_USO|SAI[e]&DEF[e]&~FW_DEF
            if not mud:break
        if m!=USO[e]:
            USO[e]=m
            for q in quem[e]:por(q)
            if e in T and m&~USO['ind']:
                USO['ind']|=m
                for q in quem['ind']:por(q)
    return USO,DEF,SAI,VIVO,voltas
def sum_or(x):
    m=0
    for y in x:m|=y
    return m
bits=lambda m:[r for r in range(1,34) if m>>r&1]
NOME=lambda r:'c->hi' if r==32 else 'c->lo' if r==33 else f'R({r})'
def emitir(e,L,USO,DEF,SAI,V,T,teste):
    """C de uma funcao, com os registradores em variaveis locais. c->r so e atualizado quando alguem vai ler."""
    toca=sum_or(i[1]|i[2] for i in L if i[0]=='I');fiel=1<<18 if e in FIEL else 0
    # sujos: registradores que podem estar mais novos na variavel local que em c->r
    S={};mud=True;saida=[]
    def passo(gera):
        nonlocal mud
        m=0;o=[]
        def grava_(q):return ''.join(f'{NOME(r)}=r{r};' for r in bits(q&toca))
        def junta(l,m):
            nonlocal mud
            if m&~S.get(l,0):S[l]=S.get(l,0)|m;mud=True
        for n,i in enumerate(L):
            k=i[0]
            if k=='I':m|=i[2];o.append(i[3])
            elif k=='L':m|=S.get(i[1],0);junta(i[1],m);o.append(f'L_{i[1]:08x}:;')
            elif k=='C':
                q=m&(USO[i[1]]|fiel);de=DEF[i[1]];x=de&V.get(('d',n),0)&toca
                o.append(grava_(q)+i[2]+''.join(f'r{r}={NOME(r)};' for r in bits(x)));m=m&~q&~de
            elif k=='J':
                for pre,j in i[1]:
                    if j[0]=='G':junta(j[1],m);t=(grava_(m&fiel)+f'PONTO(c,0x{j[2]:08x}u);' if j[2] else '')+f'goto L_{j[1]:08x};'
                    else:t=grava_(m&(USO[j[1]]|SAI[e]&DEF[e]&~DEF[j[1]]))+f'CAUDA(c,f_{j[1]:08x});'
                    if len(i)>3 and pre==i[1][0][0]:o.append('switch(k_){')
                    o.append(pre+('{'+t+'}' if pre else t))
                if len(i)>3:o.append(f'default:perdido_(c,0x{i[3]:08x}u,k_);return;}}')
                if not i[2]:m=0
            elif k=='V':o.append(grava_(m&SAI[e]&DEF[e])+'VOLTA(c,k_);');m=0
            elif k=='F':o.append(grava_(m&(FW_USO|SAI[e]&DEF[e]&~FW_DEF))+'FIRMWARE(c,k_);');m=0
        return o
    while mud:mud=False;o=passo(0)
    ent=USO[e]&toca
    d=[f'r{r}={NOME(r)}' if ent>>r&1 else f'r{r}' for r in bits(toca)]
    return '\n'.join([f'void f_{e:08x}(CPU*c){{','u32 '+','.join(['k_','at_']+d)+';']+[x for x in o if x]+['}'])
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--saida',default='build/jogo');ap.add_argument('--partes',type=int,default=24);ap.add_argument('--teste',action='store_true',help='confere retornos e devolve todos os registradores');o=ap.parse_args()
    F,idx,motivo=entradas()
    C={e:corpo(e,F) for e in F}
    cob=lambda:set().union(*(v for v,_ in C.values()))
    usa=cob();usa|={a+4 for a in usa if desvio(a)}
    for e in sorted(idx):             # entradas do indice que nada alcanca viram funcoes
        if e in usa:continue
        F.add(e);motivo['indice']+=1
        C[e]=corpo(e,F);n=C[e][0];usa|=n|{a+4 for a in n if desvio(a)}
    # uma entrada nova pode cortar o corpo de outra, inclusive no meio de uma ja calculada
    C={e:corpo(e,F) for e in F}
    cob=cob();cob|={a+4 for a in cob if desvio(a)}
    assert idx<=cob
    # carga no atraso de `jr ra`: o chamador ainda le o valor antigo na primeira instrucao
    tarde={}
    for e,(v,_) in C.items():
        for a in v:
            if desvio(a)==('jr',31) and carga(W(a+4)):tarde.setdefault(e,set()).add(carga(W(a+4)))
    for e in tarde:
        if len(tarde[e])!=1 or sum(desvio(a)==('jr',31) for a in C[e][0])!=1:raise SystemExit(f'retornos mistos {e:08x}')
        if any(W(a)==e for a in range(B,B+len(g)-3,4)):raise SystemExit(f'ponteiro para {e:08x}, com carga no retorno')
    # chamaveis por ponteiro. No teste, qualquer funcao pode ser sorteada como alvo
    T=set(F) if o.teste else ponteiros(F)
    slots=0;avisos=[];IT={}
    for e in sorted(F):
        v,alvos=C[e];alvos=(alvos&v);IT[e]=L=[];fiel=1<<18 if e in FIEL else 0
        len_=lento(v);flag=any(W(a)>>21==0x242 and W(a)>>11&31==31 for a in v)
        ins=lambda a,w,d=None:instr(a,w,d,len_,flag)
        def I(u,d,x):
            if x:L.append(('I',u&~1,d&~1,x))
        def ir(t,de):
            if t in v and (t not in F or t==e):return ('G',t,t if t<=de else 0)
            if t in F:
                if t in tarde:raise SystemExit(f'cauda para {t:08x}, com carga no retorno')
                return ('T',t)
            raise SystemExit(f'alvo {t:08x} de {de:08x} em {e:08x}')
        for a in v:
            d=desvio(a)
            if d and d[0]=='jal' and d[1] in tarde and next(iter(tarde[d[1]])) in le(W(a+8)):alvos.add(a+12)
        ordem=sorted(v)
        if ordem[0]!=e:L.append(('J',[('',('G',e,0))],0));alvos.add(e)
        pend=None                      # carga atrasada: registrador, valor em at_
        prox=None
        for n,a in enumerate(ordem):
            if prox is not None and a!=prox:raise SystemExit(f'queda perdida {prox:08x} em {e:08x}')
            if a in alvos:
                if pend:raise SystemExit(f'carga pendente num alvo {a:08x}')
                L.append(('L',a))
            w=W(a);d=desvio(a);r=carga(w)
            def atrasada():
                if pend:I(0,1<<pend,f'{N(pend)}=at_;')
            if not d:
                nxt=a+4;usa=r and r in le(W(nxt)) and carga(W(nxt))!=r
                if r and r in le(W(nxt)) and carga(W(nxt))==r and W(nxt)>>26 not in(34,38):usa=True
                if usa:
                    if pend:raise SystemExit(f'cargas encadeadas {a:08x}')
                    I(usos(w),0,ins(a,w,'at_'));pend=r;avisos.append((a,'carga lida no atraso'))
                else:
                    if w>>26==0 and w&63==12:L.append(('C','sys',ins(a,w),0))
                    else:I(usos(w),defs(w),ins(a,w))
                    if grava(w)!=pend:atrasada()
                    pend=None
                prox=a+4
                if prox not in v:
                    if prox in F:
                        if pend:raise SystemExit(f'carga pendente na queda {a:08x}')
                        L.append(('J',[('',('T',prox))],0));prox=None
                    else:raise SystemExit(f'queda fora {prox:08x}')
                continue
            t,x=d;s=a+4;sw=W(s);slots+=1
            if desvio(s) or sw>>26==0 and sw&63==12:raise SystemExit(f'desvio no atraso {s:08x}')
            op,rs,rt,rd,*_=campos(w);rr=carga(sw)
            slot=lambda:I(usos(sw),defs(sw),ins(s,sw))
            if rr:
                for z in ([x] if t in('cond','j') else [])+([a+8] if t=='cond' else [])+(SW[a][2] if a in SW else []):
                    if dentro(z) and rr in le(W(z)) and not(carga(W(z))==rr and W(z)>>26 in(34,38)):
                        avisos.append((s,f'carga no atraso lida em {z:08x}'))
            if t=='cond':
                q={1:'(s32)%s%s0'%(N(rs),'>=' if rt&1 else '<'),4:f'{N(rs)}=={N(rt)}',5:f'{N(rs)}!={N(rt)}',6:f'(s32){N(rs)}<=0',7:f'(s32){N(rs)}>0'}[op]
                I(1<<rs|(1<<rt if op in(4,5) else 0),0,f'k_={q};');atrasada();slot();L.append(('J',[('if(k_)',ir(x,a))],1))
            elif t=='j':atrasada();slot();L.append(('J',[('',ir(x,a))],0))
            elif t=='jal':
                atrasada();I(0,1<<31,f'r31=0x{a+8:08x}u;');slot();L.append(('C',x,f'CHAMA(c,f_{x:08x},0x{a+8:08x}u);',a+8))
                if x in tarde:
                    q,=tarde[x];z=W(a+8)
                    if q in le(z):
                        if desvio(a+8) or carga(z) or grava(z)==q or a+12 not in v:raise SystemExit(f'retorno com carga {a:08x}')
                        I(usos(z),defs(z),ins(a+8,z));I(0,1<<q,f'{N(q)}=c->atraso;');L.append(('J',[('',('G',a+12,0))],0));avisos.append((a,'chamador le o valor antigo'))
                    else:I(0,1<<q,f'{N(q)}=c->atraso;')
            elif t=='jalr':I(1<<x,0,f'k_={N(x)};');atrasada();I(0,1<<rd,f'{N(rd)}=0x{a+8:08x}u;');slot();L.append(('C','ind',f'INDIRETA(c,k_,0x{a+8:08x}u,0x{a:08x}u);',a+8))
            elif x==31:
                if o.teste:I(1<<31,0,'k_=r31;')
                atrasada()
                if rr:I(usos(sw),0,'{u32 t_;'+ins(s,sw,'t_')+'c->atraso=t_;}')
                else:slot()
                L.append(('V',))
            elif a in SW:
                I(1<<x,0,f'k_={N(x)};');atrasada();slot()
                L.append(('J',[(f'case 0x{z:08x}u:',ir(z,a)) for z in sorted(set(SW[a][2]))],0,a))
            else:
                I(1<<x,0,f'k_={N(x)};');atrasada();slot();L.append(('F',))
            pend=None;prox=None
            if t in('cond','jal','jalr'):
                z=a+8
                if z in v and (z not in F or z==e):
                    # o proximo da ordem pode ser o proprio slot, quando ele tambem e alvo
                    prox=z if s not in v else None
                    if s in v:L.append(('J',[('',ir(z,z-1))],0))
                else:L.append(('J',[('',ir(z,z-1))],0))
    # codigo sem nenhuma referencia nao entra na analise (o alvo de um ponteiro desconhecido para com erro)
    vivas=set(F) if o.teste else set();p=[] if o.teste else [x for x in F if x in RAIZES or x in T]
    while p:
        x=p.pop()
        if x in vivas:continue
        vivas.add(x)
        for i in IT[x]:
            if i[0]=='C' and i[1] in IT:p.append(i[1])
            if i[0]=='J':p+=[j[1] for _,j in i[1] if j[0]=='T']
    mortas=set(F)-vivas;IT={e:IT[e] for e in IT if e in vivas};T&=vivas
    USO,DEF,SAI,VIVO,ndep=vida(IT,T,o.teste)
    txt={e:emitir(e,IT[e],USO,DEF,SAI,VIVO[e],T,o.teste) for e in sorted(IT)}
    print(f'{len(vivas)} funcoes alcancaveis, {len(T)} por ponteiro; vida em {ndep} passos; ponteiros leem {bits(USO["ind"])}, depois deles leem {bits(SAI["ind"])}')
    F={e:F_ for e,F_ in ((e,1) for e in F) if e in vivas}
    out=Path(o.saida);out.mkdir(parents=True,exist_ok=True)
    (out/'jogo.h').write_text('// Gerado por ferramentas/tradutor.py a partir da ROM do usuario. Nao distribuir.\n#pragma once\n#include "mips.h"\n'+''.join(f'void f_{e:08x}(CPU*c);\n' for e in sorted(F)),newline='\n')
    (out/'tabela.c').write_text('// Gerado por ferramentas/tradutor.py a partir da ROM do usuario. Nao distribuir.\n#include "jogo.h"\nconst Entrada entradas_jogo[]={\n'+''.join(f'{{0x{e:08x}u,f_{e:08x},{int(e in T)}}},\n' for e in sorted(F))+f'}};\nconst int n_entradas_jogo={len(F)};\n',newline='\n')
    total=sum(map(len,txt.values()));parte=[[]];tam=0
    for e in sorted(F):
        if tam>total/o.partes:parte.append([]);tam=0
        parte[-1].append(txt[e]);tam+=len(txt[e])
    for old in out.glob('jogo_*.c'):old.unlink()
    for i,p in enumerate(parte):(out/f'jogo_{i:02d}.c').write_text('// Gerado por ferramentas/tradutor.py a partir da ROM do usuario. Nao distribuir.\n#include "jogo.h"\n'+'\n'.join(p)+'\n',newline='\n')
    nul=sum(W(a)!=0 and a not in cob for a in range(LO,HI,4))
    print(f'{len(F)} funcoes {dict(motivo)}; {len(cob)} palavras cobertas, {nul} nao nulas fora; {sum(len(v) for v,_ in C.values())} emitidas; {slots} desvios; {total/1e6:.1f} MB')
    for a,m in avisos:print(f'aviso {a:08x} {m}')
if __name__=='__main__':main()
