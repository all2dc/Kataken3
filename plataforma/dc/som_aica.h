#pragma once
#include "../mips.h"
typedef struct{u32 diretas,fluxos,cargas,kb,semmem,semanel,secos;}SomConta;extern SomConta som_conta;
void som_quadro(void);
const u8*onda_ler(u32 origem,u32*n);     // ate *n bytes contiguos da ROM de ondas; ajusta *n (multiplo de 4 quando corta, salvo as ultimas 1 a 3 do bloco)
