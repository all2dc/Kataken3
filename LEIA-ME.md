# Kataken3

Ferramentas que traduzem o programa de *Tekken 3* de arcade (System 12, conjunto TET2/VER.E1, `tekken3` no MAME 0.289) para C e o fazem rodar no
Dreamcast. O programa original em MIPS e H8/3002 vira código C, compilado sobre uma reescrita da placa.

**Este projeto não contém o jogo.** Não há ROM, imagem, som nem código traduzido aqui. É preciso ter o seu próprio
conjunto de ROMs; não peça nem compartilhe ROMs neste projeto.

Projeto de fãs, sem vínculo com a Bandai Namco nem com a Sega. *Tekken* é marca da Bandai Namco.

## Estado

- **Nunca rodou num Dreamcast real.** Só foi testado num emulador derivado do Flycast.
- Leituras de disco durante a luta podem causar pausas maiores num console, que o emulador não simula.
- Em cenas pesadas, parte dos quadros não é desenhada; a velocidade do jogo não muda.
- Sombras subtrativas e brilhos fortes são aproximados.

## 1. ROMs

Ponha em `rom/` o `tekken3.zip` do MAME, ou os 13 arquivos listados em `roms.json`, com esses nomes. O zip é extraído ali mesmo. O gerador confere o tamanho e o SHA-1 de cada um.

## 2. Disco de Dreamcast

Precisa de Bash e de Python 3.10 ou mais novo (no Windows, também o `python3` do WSL). No Linux ou no WSL:

- [KallistiOS](https://github.com/KallistiOS/KallistiOS) em `~/dc/kos`, com `environ.sh` pronto (usado: commit `74faced4`, GCC 13.2, com C++20);
- [`mkdcdisc`](https://gitlab.com/simulant/mkdcdisc) compilado em `~/dc/mkdcdisc/builddir/` (usado: commit `2b98b0d9`).

```
bash ferramentas/dc/gerar.sh
```

Sai em `build/kataken3.cdi`. No Windows, rode no Git Bash; a distribuição do WSL é `Ubuntu-24.04`, e `KATAKEN_DISTRO`
troca. No Linux, `KOS_ENV` e `MKDCDISC` trocam os caminhos. O caminho da pasta do projeto não pode ter espaços.

## Controles

| Dreamcast | Função |
|---|---|
| Direcional ou analógico | Direção |
| X, Y | Soco esquerdo, soco direito |
| A, B | Chute esquerdo, chute direito |
| L, R | Dois socos, dois chutes |
| Start | Põe a ficha se faltar crédito, inicia, continua |

Os 18 lutadores já vêm liberados. Para o comportamento do arcade, use `liberar=0` em `plataforma/nucleo.c`.
No Dreamcast, recordes e ajustes ficam no VMU, em `KATAKEN3.EEP`.

## Pastas

| Pasta | O que é |
|---|---|
| `ferramentas/` | Tradutores (`tradutor.py` MIPS, `h8c.py` H8), preparo das ROMs e geração |
| `plataforma/` | A placa System 12 em C; `dc/` é a camada do Dreamcast |
| `enderecos/` | Listas de números obtidas na análise: posições de funções, de código de som e ordem dos blocos de áudio. Não têm conteúdo da ROM |
| `terceiros/` | GTE do MAME e as licenças do que foi adaptado dele |
| `rom/`, `dados/`, `build/` e `~/kataken3` (no Linux ou WSL) | Criadas por você ou pela geração. **Contêm dados da ROM: nunca publique** |

## Antes de publicar uma mudança

```
python ferramentas/conferir_publico.py PASTA
```

`PASTA` é uma cópia do projeto com `rom/` e `dados/` já gerados. Procura arquivos fora da lista, código traduzido, caminhos
pessoais e trechos da ROM. Sem a ROM, a conferência fica incompleta e sai com código 2. Ele não reconhece código do jogo
reescrito à mão nem trechos muito curtos: a leitura continua necessária.

## Licença

MIT para o nosso código; o GTE e os trechos adaptados do MAME são BSD-3-Clause. Ver `CREDITOS.md`.
