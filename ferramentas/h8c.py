"""Traduz o programa do H8/3002 para C. Uso: python ferramentas/h8c.py rom/tet1vere.11s build/jogo_h8/h8_t.c enderecos/h8.txt
A lista diz quais enderecos sao codigo (vistos em execucao); o resto e alcancado seguindo os desvios. O que falta fica com o interpretador.
Ciclos: os mesmos de h8.c. Indicadores: fz (zero = Z), fn (sinal = N), fc, fv; so sao calculados quando alguem os le."""
import sys,struct,os
rom=open(sys.argv[1],'rb').read();W=lambda a:rom[a]|rom[a+1]<<8
C,V,Z,N,H=1,2,4,8,32;NZ=N|Z;TUDO=C|V|Z|N|H
FORA={0x158a,0x1590}
s8=lambda v:v-256 if v&128 else v
s16=lambda v:v-65536 if v&32768 else v
class I:pass
def R(n,i):                                     # leitura de registrador
    e=f'E({i&7})'
    if n==4:return e
    if n==2:return f'({e}>>16)' if i&8 else f'({e}&0xffff)'
    return f'({e}&0xff)' if i&8 else f'({e}>>8&0xff)'
def G(n,i,v):
    e=f'E({i&7})'
    if n==4:return f'{e}={v};'
    if n==2:return f'{e}=({e}&0xffff)|(u32)({v})<<16;' if i&8 else f'{e}=({e}&0xffff0000u)|((u32)({v})&0xffff);'
    return f'{e}=({e}&0xffffff00u)|((u32)({v})&0xff);' if i&8 else f'{e}=({e}&0xffff00ffu)|((u32)({v})&0xff)<<8;'
SH={1:24,2:16,4:0};M={1:'0xff',2:'0xffff',4:'0xffffffffu'}
def nz(n,v,viva,vz=True):
    t=f'((u32)({v})<<{SH[n]})' if SH[n] else f'(u32)({v})';o=''
    if viva&Z:o+=f'h->fz={t};'
    if viva&N:o+=f'h->fn={t};'
    if vz and viva&V:o+='h->fv=0;'
    return o
def soma(n,viva,x=False):
    o=f'v=a+b{"+h->fc" if x else ""};' ;top=8*n-1
    if viva&V:o+=f'h->fv=(~(a^b)&(a^v))>>{top}&1;'
    if viva&C:o+=(f'h->fc=v>>{8*n}&1;' if n<4 else 'h->fc=v<a;')
    return o+nzx(n,viva,x)
def sub(n,viva,x=False):
    o=f'v=a-b{"-h->fc" if x else ""};';top=8*n-1
    if viva&V:o+=f'h->fv=((a^b)&(a^v))>>{top}&1;'
    if viva&C:o+=(f'h->fc=v>>{8*n}&1;' if n<4 else 'h->fc=a<b;')
    return o+nzx(n,viva,x)
def nzx(n,viva,x):
    if not x:return nz(n,'v',viva,False)
    t=f'((u32)v<<{SH[n]})';return (f'h->fz|={t};' if viva&Z else '')+(f'h->fn={t};' if viva&N else '')
def ler(n,a,k):
    if isinstance(a,int):
        a&=0xffffff
        if n>1:a&=~1
        if 0x80000<=a<0x90000:
            a&=0xffff;return f'h->ram[{a^1:#x}]' if n==1 else f'M16({a:#x})' if n==2 else f'((u32)M16({a:#x})<<16|M16({a+2:#x}))'
        if 0xfffd00<=a<=0xffff20-n:
            i=a-0xfffd00;return f'h->interna[{i^1:#x}]' if n==1 else f'I16({a:#x})' if n==2 else f'((u32)I16({a:#x})<<16|I16({a+2:#x}))'
        if a<0x80000 and n==1:return f'h->rom[{a^1:#x}]'
        a=f'{a:#x}u'
    return f'L{8*n}(h,{a},{k})'
def gravar(n,a,v,k):
    if isinstance(a,int):
        a&=0xffffff
        if n>1:a&=~1
        if 0x80000<=a<0x90000:
            a&=0xffff;return f'h->ram[{a^1:#x}]=(u8)({v});' if n==1 else f'M16({a:#x})=(u16)({v});' if n==2 else f'M16({a:#x})=(u16)(({v})>>16);M16({a+2:#x})=(u16)({v});'
        if 0xfffd00<=a<=0xffff20-n:
            i=a-0xfffd00;return f'h->interna[{i^1:#x}]=(u8)({v});' if n==1 else f'I16({a:#x})=(u16)({v});' if n==2 else f'I16({a:#x})=(u16)(({v})>>16);I16({a+2:#x})=(u16)({v});'
        a=f'{a:#x}u'
    return f'S{8*n}(h,{a},{v},{k});'
def dec(pc):
    """devolve I: tam, cic, usa, mata, gera(viva,k)->C, tipo: ''|'b' condicional|'j' salto|'c' chamada|'r' retorno|'i' interpretar; alvo"""
    w=W(pc);o,l=w>>8,w&255;x,y=l>>4,l&15;r=I();r.pc=pc;r.tam=2;r.usa=0;r.mata=0;r.tipo='';r.alvo=None;r.gera=None;ex=0
    q=W(pc+2);q2=W(pc+4);q3=W(pc+6);P=o
    def fim(g,ex=0,tam=2,usa=0,mata=0,tipo='',alvo=None):r.gera=g;r.tam=tam;r.cic=tam+ex;r.usa=usa;r.mata=mata;r.tipo=tipo;r.alvo=alvo;return r
    def interp(tam=2):r.tipo='i';r.usa=TUDO;r.tam=tam;r.cic=0;return r
    def aritm(f,n,d,b,imm=False,tam=2):              # 0 mov 1 add 2 cmp 3 sub 4 or 5 xor 6 and
        if f==0:return fim(lambda vv,k:f'{{u32 v={b};{nz(n,"v",vv)}{G(n,d,"v")}}}',0,tam,0,NZ|V)
        if f in(1,2,3):return fim(lambda vv,k:f'{{u32 a={R(n,d)},b={b},v;{(soma if f==1 else sub)(n,vv)}{"" if f==2 else G(n,d,"v")}}}',0,tam,0,TUDO)
        s={4:'|',5:'^',6:'&'}[f];return fim(lambda vv,k:f'{{u32 v={R(n,d)}{s}{b};{nz(n,"v",vv)}{G(n,d,"v")}}}',0,tam,0,NZ|V)
    if o==0:return fim(lambda vv,k:'')
    if o==1:
        if l==0xf0 and 0x64<=q>>8<=0x66:return aritm((q>>8)-0x60,4,q&7,R(4,q>>4&7),tam=4)
        if l in(0xc0,0xd0):
            p,s,d=q>>8,q>>4&15,q&15
            if p==0x50:return fim(lambda vv,k:f'{{s32 r=(s8){R(1,s)}*(s8){R(2,d)};{nz(2,"r",vv,False)}{G(2,d,"r")}}}',12,4,0,NZ)
            if p==0x52:return fim(lambda vv,k:f'{{s32 r=(s16){R(2,s)}*(s16)E({d&7});{nz(4,"r",vv,False)}E({d&7})=(u32)r;}}',20,4,0,NZ)
            return interp(4)
        if l==0:
            o2,l2=q>>8,q&255;x2,y2=l2>>4,l2&15;st=l2>>7
            def mv(a,pre,pos,ex,tam):
                if st:return fim(lambda vv,k:f'{{u32 v,a;{pre}a={a};v=E({y2&7});{nz(4,"v",vv)}S32(h,a,v,{k}+{tam+ex-4});{pos}}}' if not isinstance(a,int) else f'{{u32 v=E({y2&7});{nz(4,"v",vv)}{gravar(4,a,"v",f"{k}+{tam+ex-4}")}}}',ex,tam,0,NZ|V)
                return fim(lambda vv,k:f'{{u32 v,a;{pre}a={a};{pos}v=L32(h,a,{k}+{tam+ex-4});{nz(4,"v",vv)}E({y2&7})=v;}}' if not isinstance(a,int) else f'{{u32 v={ler(4,a,f"{k}+{tam+ex-4}")};{nz(4,"v",vv)}E({y2&7})=v;}}',ex,tam,0,NZ|V)
            e=f'E({x2&7})'
            if o2==0x69:return mv(e,'','',4,4)
            if o2==0x6d:
                # MOV.L ERs,@-ERd com o mesmo registrador nao ocorre; valor lido depois do decremento, como no interpretador
                return mv(e,f'{e}-=4;' if st else '','' if st else f'{e}+=4;',6,4)
            if o2==0x6f:return mv(f'{e}+{s16(q2)&0xffffffff:#x}u','','',4,6)
            if o2==0x6b:
                if x2&2:return mv((q2<<16|q3)&0xffffff,'','',4,8)
                return mv(s16(q2)&0xffffff,'','',4,6)
            return interp()
        return interp()
    if o in(2,3,4,5,6,7):return interp()
    if o in(8,0x18,0x1c):return aritm({8:1,0x18:3,0x1c:2}[o],1,y,R(1,x))
    if o in(9,0x19,0x1d):return aritm({9:1,0x19:3,0x1d:2}[o],2,y,R(2,x))
    if o==0xc:return aritm(0,1,y,R(1,x))
    if o==0xd:return aritm(0,2,y,R(2,x))
    if o in(0xe,0x1e):return fim(lambda vv,k:f'{{u32 a={R(1,y)},b={R(1,x)},v;{(soma if o==0xe else sub)(1,vv,True)}{G(1,y,"v")}}}',0,2,C|Z,TUDO&~Z)
    if o in(0xa,0x1a):
        if l&0x80:return aritm(1 if o==0xa else 3,4,y&7,R(4,x&7))
        if x==0:return inc(fim,1,y,1 if o==0xa else -1)
        return interp()
    if o in(0xf,0x1f):
        if l&0x80:return aritm(0 if o==0xf else 2,4,y&7,R(4,x&7))
        return interp()                           # DAA e DAS
    if o in(0xb,0x1b):
        s=-1 if o==0x1b else 1
        if x in(0,8,9):d=s*{0:1,8:2,9:4}[x];return fim(lambda vv,k:f'E({y&7})+={d};')
        if x in(5,13):return inc(fim,2,y,s*(1 if x==5 else 2))
        if x in(7,15):return inc(fim,4,y&7,s*(1 if x==7 else 2))
        return interp()
    if 0x10<=o<=0x13:
        n={0:1,1:2,3:4}.get(x&7)
        if not n:return interp()
        t=8*n-1;alt=x>>3;cod=(o-0x10)*2+alt;m=M[n];d=y if n<4 else y&7
        co=f'v>>{t}&1' if cod in(0,1,4,5) else 'v&1'
        rr={0:'v<<1',1:'v<<1',2:'v>>1',3:f'v>>1|(v&{1<<t:#x}u)',4:'v<<1|cy',5:f'v<<1|v>>{t}',6:f'v>>1|cy<<{t}',7:f'v>>1|(v&1)<<{t}'}[cod];us=C if cod in(4,6) else 0
        return fim(lambda vv,k:f'{{u32 v={R(n,d)},{"cy=h->fc," if us else ""}r=({rr})&{m};{f"h->fc={co};" if vv&C else ""}{nz(n,"r",vv,cod!=1)}{f"h->fv=(v^r)>>{t}&1;" if cod==1 and vv&V else ""}{G(n,d,"r")}}}',0,2,us,NZ|V|C)
    if o==0x17:
        if x in(0,1,3):n={0:1,1:2,3:4}[x];d=y if n<4 else y&7;return fim(lambda vv,k:f'{{u32 v=~{R(n,d)}&{M[n]};{nz(n,"v",vv)}{G(n,d,"v")}}}',0,2,0,NZ|V)
        if x in(8,9,11):n={8:1,9:2,11:4}[x];d=y if n<4 else y&7;return fim(lambda vv,k:f'{{u32 a=0,b={R(n,d)},v;{sub(n,vv)}{G(n,d,"v")}}}',0,2,0,TUDO)
        if x==5:return fim(lambda vv,k:f'{{u32 v={R(2,y)}&0xff;{nz(2,"v",vv)}{G(2,y,"v")}}}',0,2,0,NZ|V)
        if x==7:return fim(lambda vv,k:f'{{u32 v=E({y&7})&0xffff;{nz(4,"v",vv)}E({y&7})=v;}}',0,2,0,NZ|V)
        if x==13:return fim(lambda vv,k:f'{{u32 v=(u32)(s32)(s8){R(2,y)};{nz(2,"v",vv)}{G(2,y,"v")}}}',0,2,0,NZ|V)
        if x==15:return fim(lambda vv,k:f'{{u32 v=(u32)(s32)(s16)E({y&7});{nz(4,"v",vv)}E({y&7})=v;}}',0,2,0,NZ|V)
        return interp()
    if o in(0x14,0x15,0x16):return aritm(o-0x10,1,y,R(1,x))
    if o in(0x64,0x65,0x66):return aritm(o-0x60,2,y,R(2,x))
    if o==0x50:return fim(lambda vv,k:f'{{u32 v={R(1,x)}*({R(2,y)}&0xff);{G(2,y,"v")}}}',12)
    if o==0x52:return fim(lambda vv,k:f'E({y&7})={R(2,x)}*(E({y&7})&0xffff);',20)
    if o==0x51:return fim(lambda vv,k:f'{{u32 e={R(1,x)},r={R(2,y)};{nz(1,"e",vv,False)}if(e){{u32 v=(r/e&0xff)|(r%e)<<8;{G(2,y,"v")}}}}}',12,2,0,NZ)
    if o==0x53:return fim(lambda vv,k:f'{{u32 e={R(2,x)},r=E({y&7});{nz(2,"e",vv,False)}if(e)E({y&7})=(r/e&0xffff)|(r%e)<<16;}}',20,2,0,NZ)
    if w==0x5470:return fim(lambda vv,k:f'h->pc=L32(h,E(7),{k}+2)&0xffffff;E(7)+=4;',8,2,TUDO&~H,0,'r')
    if o==0x55:return fim(None,6,2,0,0,'c',(pc+2+s8(l))&0xffffff)
    if o==0x5c:return fim(None,8,4,0,0,'c',(pc+4+s16(q))&0xffffff)
    if o==0x5e:return fim(None,6,4,0,0,'c',l<<16|q)
    if o==0x5d:return fim(lambda vv,k:f'{{u32 a=E({x&7})&0xffffff;E(7)-=4;S32(h,E(7),{pc+2:#x}u,{k}+4);h->pc=a;}}',6,2,TUDO&~H,0,'r')
    if o==0x59:return fim(lambda vv,k:f'h->pc=E({x&7})&0xffffff;',2,2,TUDO&~H,0,'r')
    if o==0x5a:return fim(None,2,4,0,0,'j',l<<16|q)
    if 0x40<=o<0x50 or o==0x58:
        c=o&15 if o!=0x58 else x;a=(pc+2+s8(l) if o!=0x58 else pc+4+s16(q))&0xffffff;t=2 if o!=0x58 else 4
        if c==0:return fim(None,2,t,0,0,'j',a)
        if c==1:return fim(lambda vv,k:'',2,t)
        e,u=[('',0),('h->fc||!h->fz',C|Z),('h->fc',C),('!h->fz',Z),('h->fv',V),('(s32)h->fn<0',N),('(h->fn>>31)!=h->fv',N|V),('!h->fz||(h->fn>>31)!=h->fv',N|V|Z)][c>>1]
        r.cond=e if c&1 else f'!({e})';return fim(None,2,t,u,0,'b',a)
    def bit(p,sel,val,wr,b):
        """codigo e indicadores da operacao de bit p sobre a expressao val, gravando com wr(expr)"""
        alt=sel
        if p in(0x60,0x70):return lambda vv:wr(f'{val}|1u<<{b}'),0,0
        if p in(0x61,0x71):return lambda vv:wr(f'{val}^1u<<{b}'),0,0
        if p in(0x62,0x72):return lambda vv:wr(f'{val}&~(1u<<{b})'),0,0
        if p in(0x63,0x73):return lambda vv:f'h->fz={val}>>{b}&1;' if vv&Z else '',0,Z
        if p==0x67:return lambda vv:wr(f'({val}&~(1u<<{b}))|(h->fc^{alt})<<{b}'),C,0
        s={0x74:'|=',0x75:'^=',0x76:'&=',0x77:'='}[p];return lambda vv:f'h->fc{s}({val}>>{b}&1)^{alt};' if vv&C else '',0 if p==0x77 else C,C
    if o in(0x60,0x61,0x62,0x63,0x67) or 0x70<=o<=0x77:
        b=f'({R(1,x)}&7)' if o<0x67 else x&7;g,u,m=bit(o,x>>3,R(1,y),lambda e:G(1,y,e),b);return fim(lambda vv,k:'{'+g(vv)+'}',0,2,u,m)
    if 0x7c<=o<=0x7f:
        a=f'E({x&7})' if o<0x7e else 0xffff00|l;p=q>>8;b=f'({R(1,q>>4&15)}&7)' if p<0x67 else q>>4&7
        if p not in(0x60,0x61,0x62,0x63,0x67) and not 0x70<=p<=0x77:return interp(4)
        esc=p in(0x60,0x61,0x62,0x67,0x70,0x71,0x72);K=2 if esc else 0
        def gg(vv,k):
            g,_,_=bit(p,q>>7&1,'v',lambda e:gravar(1,a if isinstance(a,int) else 'a',e,f'{k}+6'),b)
            return f'{{u32 a={a if not isinstance(a,int) else 0},v={ler(1,a if isinstance(a,int) else "a",f"{k}+4")};{g(vv)}}}'
        g,u,m=bit(p,0,'v',lambda e:'',b);return fim(gg,2+K,4,u,m)
    if o in(0x68,0x69,0x6c,0x6d,0x6e,0x6f):
        n=(o&1)+1;st=l>>7;e=f'E({x&7})';t=2;ex=2;pre=pos='';a=e
        if o in(0x6c,0x6d):
            ex=4
            if st:pre=f'{e}-={n};'
            else:pos=f'{e}+={n};'
        elif o>=0x6e:a=f'{e}+{s16(q)&0xffffffff:#x}u';t=4
        if st:return fim(lambda vv,k:f'{{u32 a,v;{pre}a={a};v={R(n,y)};{nz(n,"v",vv)}S{8*n}(h,a,v,{k}+{t+ex-2});}}',ex,t,0,NZ|V)
        return fim(lambda vv,k:f'{{u32 a={a},v;{pos}v=L{8*n}(h,a,{k}+{t+ex-2});{nz(n,"v",vv)}{G(n,y,"v")}}}',ex,t,0,NZ|V)
    if o in(0x6a,0x6b):
        n=(o&1)+1
        if x&5:return interp()
        a,t=((q<<16|q2)&0xffffff,6) if x&2 else (s16(q)&0xffffff,4)
        if x&8:return fim(lambda vv,k:f'{{u32 v={R(n,y)};{nz(n,"v",vv)}{gravar(n,a,"v",f"{k}+{t}")}}}',2,t,0,NZ|V)
        return fim(lambda vv,k:f'{{u32 v={ler(n,a,f"{k}+{t}")};{nz(n,"v",vv)}{G(n,y,"v")}}}',2,t,0,NZ|V)
    if o==0x78 and q>>8 in(0x6a,0x6b):
        n=(q>>8&1)+1;a=f'E({x&7})+{q2<<16|q3:#x}u';yy=q&15
        if q&0x80:return fim(lambda vv,k:f'{{u32 v={R(n,yy)};{nz(n,"v",vv)}S{8*n}(h,{a},v,{k}+8);}}',2,8,0,NZ|V)
        return fim(lambda vv,k:f'{{u32 v=L{8*n}(h,{a},{k}+8);{nz(n,"v",vv)}{G(n,yy,"v")}}}',2,8,0,NZ|V)
    if o in(0x79,0x7a) and x<=6:
        n=2 if o==0x79 else 4;return aritm(x,n,y if n==2 else y&7,f'{q if n==2 else q<<16|q2:#x}u',tam=4 if n==2 else 6)
    if 0x20<=o<0x30:a=0xffff00|l;return fim(lambda vv,k:f'{{u32 v={ler(1,a,f"{k}+2")};{nz(1,"v",vv)}{G(1,o&15,"v")}}}',2,2,0,NZ|V)
    if 0x30<=o<0x40:a=0xffff00|l;return fim(lambda vv,k:f'{{u32 v={R(1,o&15)};{nz(1,"v",vv)}{gravar(1,a,"v",f"{k}+2")}}}',2,2,0,NZ|V)
    if o>=0x80:
        d=o&15;g=o>>4
        if g in(8,10):return aritm(1 if g==8 else 2,1,d,f'{l:#x}u')
        if g in(9,11):return fim(lambda vv,k:f'{{u32 a={R(1,d)},b={l:#x}u,v;{(soma if g==9 else sub)(1,vv,True)}{G(1,d,"v")}}}',0,2,C|Z,TUDO&~Z)
        if g in(12,13,14):return aritm(g-8,1,d,f'{l:#x}u')
        return aritm(0,1,d,f'{l:#x}u')
    return interp()
def inc(fim,n,d,k):
    b=f'(h->fv=({"a&~v" if k<0 else "~a&v"})>>{8*n-1}&1)'
    return fim(lambda vv,kk:f'{{u32 a={R(n,d)},v=(a+({k}))&{M[n]};{nz(n,"v",vv,False)}{b+";" if vv&V else ""}{G(n,d,"v")}}}',0,2,0,NZ|V)
# ---- alcance
vistos={}
for f in sys.argv[3:]:
    for l in open(f):
        if l[0]!='#':
            for x in l.split():vistos[int(x,16)]=1
fila=[p for p in vistos if p<0x8000];ins={};ent=set();LIM=0x7000
while fila:
    p=fila.pop()
    if p in ins or p in FORA or p>=LIM:continue
    d=dec(p);ins[p]=d
    if d.tipo=='i':
        if W(p)>>8 not in(0x56,0x54):ent.add(p+d.tam)
        continue
    if d.alvo is not None:ent.add(d.alvo);fila.append(d.alvo)
    if d.tipo in('','b','c'):fila.append(p+d.tam)
    if d.tipo=='c':ent.add(p+d.tam)
    if d.tipo=='r' and W(p)>>8==0x5d:ent.add(p+2);fila.append(p+2)
    if d.tipo=='b':ent.add(p+d.tam)
# entradas: alvos, retornos, e enderecos vistos sem antecessor em linha
seg={p+d.tam for p,d in ins.items() if d.tipo in('','b')}
for p in ins:
    if p not in seg:ent.add(p)
ent&=set(ins)
# ---- vida dos indicadores
viva={}
def saida(d):
    p=d.pc
    if d.tipo in('r','i'):return TUDO
    if d.tipo=='j':return viva.get(d.alvo,TUDO if d.alvo not in ins else 0)
    if d.tipo=='c':return viva.get(d.alvo,TUDO if d.alvo not in ins else 0)
    n=viva.get(p+d.tam,TUDO if p+d.tam not in ins else 0)
    if d.tipo=='b':n|=viva.get(d.alvo,TUDO if d.alvo not in ins else 0)
    return n
mud=True
while mud:
    mud=False
    for p in sorted(ins,reverse=True):
        d=ins[p];n=(saida(d)&~d.mata)|d.usa
        if d.tipo in('r','i'):n=(TUDO&~d.mata)|d.usa
        if viva.get(p)!=n:viva[p]=n;mud=True
# H so existe no interpretador: quem o deixa vivo ate um DAA/DAS e interpretado tambem
for p,d in ins.items():
    q=p+d.tam
    if d.mata&H and q in ins and ins[q].tipo=='i' and W(q)>>8 in(0x0f,0x1f):d.tipo='i';ent.add(q);ent.add(p)
# ---- regioes: funcoes C de ate ~1200 bytes de codigo, cortadas em retornos
ps=sorted(ins);reg=[];at=[]
for i,p in enumerate(ps):
    at.append(p);d=ins[p]
    if d.tipo in('r','j') and p-at[0]>700 or i==len(ps)-1:reg.append(at);at=[]
onde={p:i for i,g in enumerate(reg) for p in g}
o=['// Gerado por ferramentas/h8c.py a partir da ROM do usuario. Nao distribuir.','#include "../../plataforma/h8_t.h"']
tab={}
for ri,g in enumerate(reg):
    es=[p for p in g if p in ent];L=[f'static void r{ri}(H8*h,int e){{\n static void*const t[]={{'+','.join(f'&&L{p:x}' for p in es)+'};\n goto *t[e];']
    for i,p in enumerate(es):tab[p]=(ri,i)
    k=0
    def ir(a,sai=True):
        if onde.get(a)==ri and a in ent:return f'{{if(h->gasto<h->limite)goto L{a:x};h->pc={a:#x};return;}}'
        return f'{{h->pc={a:#x};return;}}'
    for p in g:
        d=ins[p]
        if p in ent:L.append(f'L{p:x}:')
        n=p+d.tam
        if d.tipo=='i':L.append(f'h->gasto+={k};h->pc={p:#x};h8_um(h);return;');k=0;continue
        v=saida(d)
        if d.gera and d.tipo!='r':
            L.append(d.gera(v,k))
        k+=d.cic
        if d.tipo=='r':L.append(d.gera(v,k-d.cic)+f'h->gasto+={k};return;');k=0
        elif d.tipo=='j':L.append(f'h->gasto+={k};'+ir(d.alvo));k=0
        elif d.tipo=='c':L.append(f'E(7)-=4;S32(h,E(7),{n:#x}u,{k-4});h->gasto+={k};'+ir(d.alvo));k=0
        elif d.tipo=='b':L.append(f'h->gasto+={k};if({d.cond}){ir(d.alvo)}');k=0
        if d.tipo in('','b') and (n in ent or n not in ins or onde.get(n)!=ri):
            if k:L.append(f'h->gasto+={k};');k=0
            if not(onde.get(n)==ri and n in ent and g.index(p)+1<len(g) and g[g.index(p)+1]==n):L.append(ir(n))
            elif d.tipo=='b' or True:pass
    L.append('}');o.append('\n'.join(L))
o.append(f'#define H8_LIM {LIM:#x}\nstatic void(*const rs[])(H8*,int)={{'+','.join(f'r{i}' for i in range(len(reg)))+'};')
v=[0]*(LIM//2)
for p,(r,e) in tab.items():v[p//2]=(r+1)<<10|e
assert max(e for _,e in tab.values())<1024 and len(reg)<63
o.append('static const u16 tb[]={'+','.join(map(str,v))+'};\nint h8_tem(u32 pc){return pc<H8_LIM&&tb[pc>>1];}\nvoid h8_traduzido(H8*h){while(h->gasto<h->limite){u32 k=h->pc<H8_LIM?tb[h->pc>>1]:0;if(!k)return;rs[(k>>10)-1](h,k&1023);}}')
os.makedirs(os.path.dirname(sys.argv[2]),exist_ok=True);open(sys.argv[2],'w',newline='\n').write('\n'.join(o)+'\n')
print(len(ins),'instrucoes',len(ent),'entradas',len(reg),'regioes; interpretadas',sum(d.tipo=='i' for d in ins.values()),'peso',round(100*sum(vistos.get(p,0) for p,d in ins.items() if d.tipo=='i')/max(1,sum(vistos.values())),2),'%')
