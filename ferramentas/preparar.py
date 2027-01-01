"""Confere as ROMs do usuario e prepara os dados. Uso: python ferramentas/preparar.py
Entradas: rom/ e roms.json (nome, tamanho e SHA-1). O que faltar em rom/ e procurado, pelo SHA-1, nos .zip que estiverem nela. Saidas, em dados/ (contem dados da ROM; nao distribuir):
main.bin (ROM principal de 4 MB), banks.bin (bancos), jogo.bin (programa descomprimido) e eeprom.bin (vazia)."""
import hashlib,json,struct,sys,zipfile,zlib
from pathlib import Path
raiz=Path(__file__).resolve().parents[1];rom=raiz/'rom';dados=raiz/'dados'
def ler(nome):return (rom/nome).read_bytes()
def intercalar(a,b):
    x=bytearray(2*len(a));x[::2],x[1::2]=a,b;return x
erros=[];roms=json.loads((raiz/'roms.json').read_text())
falta={sha1:(nome,tam) for nome,(tam,sha1) in roms.items() if not (rom/nome).is_file()}
for z in sorted(rom.glob('*.[zZ][iI][pP]')) if falta else ():
    try:
        with zipfile.ZipFile(z) as arq:
            for i in arq.infolist():
                if not any(i.file_size==tam for _,tam in falta.values()):continue
                d=arq.read(i);h=hashlib.sha1(d).hexdigest()
                if h in falta:(rom/falta.pop(h)[0]).write_bytes(d)
    except (zipfile.BadZipFile,zipfile.LargeZipFile,NotImplementedError,RuntimeError,zlib.error,EOFError) as e:erros.append(f'rom/{z.name}: nao consegui ler ({e})')
for nome,(tam,sha1) in roms.items():
    if not (rom/nome).is_file():erros.append(f'falta rom/{nome}');continue
    d=ler(nome)
    if len(d)!=tam or hashlib.sha1(d).hexdigest()!=sha1:erros.append(f'rom/{nome} nao confere com o conjunto esperado')
if erros:sys.exit('\n'.join(erros))
dados.mkdir(exist_ok=True)
main=intercalar(ler('tet2vere1.2e'),ler('tet2vere1.2j'));(dados/'main.bin').write_bytes(main)
pares=[('tet1rom0l.6','tet1rom0u.9'),('tet1rom1l.7','tet1rom1u.10'),('tet1rom2l.8','tet1rom2u.11'),('tet1fl3l.12','tet1fl3u.13')]
(dados/'banks.bin').write_bytes(b''.join(intercalar(ler(a),ler(b)) for a,b in pares))
def descomprimir(x,p):
    """LZ: cada byte de controle traz 7 sinais; 1 = literal, 0 = copia (5 bits de tamanho, 11 de distancia)."""
    y=bytearray()
    while x[p]:
        sinais=x[p];p+=1
        while sinais>1:
            if sinais&1:y.append(x[p]);p+=1
            else:
                v=x[p]<<8|x[p+1];p+=2;dist=v&2047 or 2048
                for _ in range(v>>11 or 32):y.append(y[-dist])
            sinais>>=1
    return y
origem,=struct.unpack_from('<I',main,0x20238)
jogo=descomprimir(main,origem-0x1fc00000);(dados/'jogo.bin').write_bytes(jogo)
(dados/'eeprom.bin').write_bytes(b'\xff'*2048)
print('ROMs conferidas; programa com',len(jogo),'bytes')
