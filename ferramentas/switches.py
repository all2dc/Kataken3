"""Extrai as tabelas dos switches do programa principal.

Uso: python ferramentas/switches.py   (na raiz; le dados/jogo.bin)
Saida: dados/switches.tsv com salto, tabela, limite e destinos.
Falha se algum `jr v0` nao tiver limite, tabela ou destinos validos.
"""
import struct
from pathlib import Path
B,LO,HI=0x80010000,0x801899f4,0x801fc6f8
g=Path('dados/jogo.bin').read_bytes()
W=lambda a:struct.unpack_from('<I',g,a-B)[0]
s16=lambda x:((x&0xffff)^0x8000)-0x8000
def constante(a,reg):
    """Valor de reg antes de a, seguindo lui/addiu/ori para tras."""
    soma=0
    for p in range(a-4,max(LO,a-4*400),-4):
        w=W(p);op=w>>26;rs,rt,rd=w>>21&31,w>>16&31,w>>11&31
        if op in(8,9,13) and rt==reg:
            soma+=s16(w) if op!=13 else w&0xffff
            if rs==0:return soma&0xffffffff
            reg=rs
        elif op==15 and rt==reg:return ((w&0xffff)<<16)+soma&0xffffffff
        elif op==0 and w&63==33 and rd==reg and 0 in(rs,rt):reg=rs|rt
        elif (op==0 and rd==reg and w and w&63 not in(8,9)) or (32<=op<=38 and rt==reg):return None
    return None
def switch(a):
    p=a-4
    while not(W(p)>>26==35 and (W(p)>>16&31)==2):p-=4
    w=W(p);off=s16(w);base=w>>21&31;q=p-4
    while not(W(q)>>26==0 and W(q)&63==33 and (W(q)>>11&31)==base):q-=4
    ops=[W(q)>>21&31,W(q)>>16&31]
    lim=next(W(k)&0xffff for k in range(q,q-64,-4) if W(k)>>26==11)
    for r in ops:
        # o registrador do indice escalado e definido por sll; o outro e a base
        d=next((W(k) for k in range(q-4,q-40,-4) if (W(k)>>26==0 and (W(k)>>11&31)==r and W(k)&63==0 and W(k))),None)
        if d is not None and (d>>6&31)==2:continue
        c=constante(q,r)
        if c is not None:return c+off&0xffffffff,lim
    raise SystemExit(f'sem base: {a:08x}')
def todos():
    r=[]
    for a in range(LO,HI,4):
        w=W(a)
        if w>>26==0 and w&63==8 and (w>>21&31)==2:
            t,n=switch(a);d=[W(t+4*i) for i in range(n)]
            assert all(LO<=x<HI and x%4==0 for x in d),(hex(a),hex(t),n)
            r.append((a,t,n,d))
    return r
if __name__=='__main__':
    r=todos()
    Path('dados/switches.tsv').write_text('salto\ttabela\tlimite\tdestinos\n'+''.join(f'{a:08x}\t{t:08x}\t{n}\t{" ".join(f"{x:08x}" for x in d)}\n' for a,t,n,d in r),newline='\n')
    print(len(r),'switches',sum(x[2] for x in r),'entradas')
