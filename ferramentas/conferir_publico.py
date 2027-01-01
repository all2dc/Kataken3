"""Confere se ha algo que nao deve ser publicado. Uso: python ferramentas/conferir_publico.py [PASTA_COM_ROM_E_DADOS]
Sem a pasta, usa a do projeto. Se nela houver rom/ e dados/, compara as fontes com a ROM. Saida: 0 limpo, 1 achou algo, 2 sem ROM para comparar.
Limites: nao reconhece codigo do jogo reescrito a mao, textos com menos de 8 letras nem tabelas com menos de 8 bytes ou muito repetitivas."""
import getpass,re,struct,sys
from pathlib import Path
raiz=Path(__file__).resolve().parents[1];orig=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else raiz
SOLTOS={'.gitignore','.gitattributes','README.md','LEIA-ME.md','LICENSE','CREDITOS.md','roms.json'}
PASTAS={'plataforma','ferramentas','terceiros','enderecos'};PRIVADAS={'rom','dados','build','.git'};TIPOS={'.c','.h','.cpp','.py','.sh','.txt'}
PESSOAL=r'(?<![A-Za-z])[A-Za-z]:(?:\\\\?|/(?!/))\w|/home/\w|/Users/\w|(?<![\w.])/mnt/[a-z]/\w|(?<![\w.])/[a-z]/[A-Z]\w+|[\w.+-]+@[\w-]+\.[a-z]{2,}\b'
if len(getpass.getuser())>3:PESSOAL+=r'|\b(?i:'+re.escape(getpass.getuser())+r')\b'
ruim=[];fontes=[]
for p in sorted(raiz.rglob('*')):
    r=p.relative_to(raiz)
    if not p.is_file() or r.parts[0] in PRIVADAS or '__pycache__' in r.parts:continue
    if not(str(r) in SOLTOS or len(r.parts)>1 and r.parts[0] in PASTAS and p.suffix in TIPOS):ruim.append(f'{r}: fora da lista permitida')
    b=p.read_bytes()
    try:t=b.decode('utf-8')
    except UnicodeDecodeError:ruim.append(f'{r}: nao e texto');continue
    if '\0' in t:ruim.append(f'{r}: contem byte zero')
    fontes.append((r,b,t))
    for m in re.finditer(PESSOAL,t):ruim.append(f'{r}:{t.count(chr(10),0,m.start())+1}: caminho, endereco ou usuario: {m.group()}')
    if p.suffix in('.c','.h','.cpp') and (p.name in('jogo.h','tabela.c','h8_t.c') or p.name.startswith('jogo_') or 'Gerado por ferramentas/' in t or len(re.findall(r'\bf_80[0-9a-f]{6}\b',t))>=20):
        ruim.append(f'{r}: codigo traduzido da ROM')
roms=[(p.name,p.read_bytes()) for d in('rom','dados') for p in sorted((orig/d).glob('*')) if p.is_file() and p.name not in('eeprom.bin','switches.tsv')]
completo={'jogo.bin','main.bin','banks.bin','tet1vere.11s','tet1wave0.5','tet1wave1.4'}<={n for n,_ in roms}
for n,d in roms[:]:
    if n=='tet1vere.11s':x=bytearray(d);x[::2],x[1::2]=d[1::2],d[::2];roms.append((n+' (bytes trocados)',bytes(x)))
cand={}
def por(b,onde):
    if len(set(b))>=6:cand.setdefault(bytes(b),[]).append(onde)
# Tabela de divisao do GTE: sai de uma formula do hardware do PlayStation, nao da ROM. Uma onda de som tem 16 bytes iguais por acaso.
GTE=bytes(max(0,(0x40000//(i+0x100)+1)//2-0x101) for i in range(257))
def sequencia(v):return len({y-x for x,y in zip(v,v[1:])})==1
N=r'-?(?:0[xX][0-9a-fA-F]+|\d+)';NUM=re.compile(N);LISTA=re.compile(r'(?<![\w.])(?:'+N+r'[uUlL]*[\s,;{}()\[\]]+)+'+N)
def sem_comentario(t,tipo):
    apaga=lambda m:re.sub(r'[^\n]',' ',m.group())
    return re.sub(r'#[^\n]*',apaga,t) if tipo in('.py','.sh') else re.sub(r'(?s)/\*.*?\*/|//[^\n]*',apaga,t)
for r,b,t in fontes:
    lin=lambda k:f'{r}:{t.count(chr(10),0,k)+1}'
    for i in range(0,len(b)-23,24):por(b[i:i+24],f'{r}: bytes {i}')
    for m in re.finditer(r'"([^"\n]{8,})"|\'([^\'\n]{8,})\'',t if r.name!='LICENSE' else ''):
        s=(m.group(1) or m.group(2)).encode();por(s,lin(m.start())+': texto')
        if rb'\x' in s:por(re.sub(rb'\\x([0-9a-fA-F]{2})',lambda m:bytes([int(m.group(1),16)]),s),lin(m.start())+': texto com escapes')
    for m in re.finditer(r'\b[0-9a-fA-F]{24,}\b',t):
        h=m.group();por(bytes.fromhex(h[:len(h)&~1]),lin(m.start())+': hexadecimal')
    if r.parts[0]=='enderecos':continue            # listas de enderecos: a propria ROM tem ponteiros para eles
    for m in LISTA.finditer(sem_comentario(t,r.suffix)):
        v=[int(x,16) if 'x' in x.lower() else int(x) for x in NUM.findall(m.group())]
        for f,bits,n in(('B',8,8),('H',16,4),('I',32,3)):
            for i in range(0,len(v)-n+1):
                s=v[i:i+n]
                if min(s)<-(1<<bits-1) or max(s)>=1<<bits or len(set(s))<n*3//4 or sequencia(s):continue
                s=[x&(1<<bits)-1 for x in s]
                if f=='B' and bytes(s) in GTE:continue
                for e in'<>':por(struct.pack(f'{e}{n}{f}',*s),lin(m.start())+f': tabela {f}, item {i}: {v[i:i+n]}')
total=len(cand)
if roms:
    # Todo trecho de 2n-1 bytes ou mais contem uma palavra alinhada de n bytes da ROM: isso escolhe os suspeitos, e so eles sao procurados
    chaves={4:{},8:{}}
    for b in cand:
        n=8 if len(b)>=15 else 4
        for k in range(n):chaves[n].setdefault(int.from_bytes(b[k:k+n],sys.byteorder),set()).add(b)
    for nome,d in roms:
        susp=set()
        for n,tipo in((4,'I'),(8,'Q')):
            for x in chaves[n].keys()&set(memoryview(d[:len(d)&~7]).cast(tipo)):susp|=chaves[n][x]
        for b in susp:
            if b in cand and b in d:ruim+=[f'{o}: igual a um trecho de {nome}' for o in cand.pop(b)]
if not completo:print('INCOMPLETO: faltam rom/ e dados/ em',orig if len(sys.argv)>1 else 'PASTA','- nada foi garantido sobre a ROM')
print('\n'.join(ruim) or 'nada encontrado');print(len(fontes),'arquivos;',total,'trechos;',len(roms),'arquivos da ROM')
sys.exit(1 if ruim else 0 if completo else 2)
