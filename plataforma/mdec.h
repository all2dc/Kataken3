#pragma once
#include "nucleo.h"
typedef struct{u32 macros;}MdecConta;extern MdecConta mdec_conta;
void mdec_controle(u32 v);void mdec_comando(u32 v);u32 mdec_estado(void);void mdec_entrada(const void*p,u32 palavras);int mdec_saida(void*d,u32 palavras);
