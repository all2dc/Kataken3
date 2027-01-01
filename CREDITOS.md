# Créditos e licenças

O código do Kataken3 usa a licença MIT (`LICENSE`), exceto o que está listado aqui.

| Parte | Origem | Licença |
|---|---|---|
| `terceiros/gte/gte.cpp`, `gte.h` | [MAME 0.289](https://github.com/mamedev/mame/tree/mame0289/src/devices/cpu/psx), copyright smf | BSD-3-Clause (`terceiros/gte/BSD-3-Clause.txt`) |
| `plataforma/gte_rapido.*` | Nosso, com trechos adaptados do `gte.cpp` do MAME (divisão e tabela), copyright smf | MIT; os trechos do MAME, BSD-3-Clause (`terceiros/gte/BSD-3-Clause.txt`) |
| `plataforma/c352.h`, `plataforma/dc/som_aica.c` | Nossos, com trechos adaptados do [`c352.cpp` do MAME](https://github.com/mamedev/mame/blob/mame0289/src/devices/sound/c352.cpp) (busca de amostras, tabela mu-law, sinais), copyright R. Belmont e superctr | MIT; os trechos do MAME, BSD-3-Clause (`terceiros/c352/BSD-3-Clause.txt`) |
| `plataforma/mdec.*` | Escrito por nós; formato conforme a documentação pública psx-spx, de nocash | MIT |

`terceiros/gte/emu.h` é um substituto mínimo, nosso, do cabeçalho de mesmo nome do MAME.

Usados, mas não incluídos: [KallistiOS](https://github.com/KallistiOS/KallistiOS) e mkdcdisc.
Um disco gerado inclui partes do KallistiOS, que tem licença própria, e trechos do MAME, cujos avisos precisam acompanhá-lo.
