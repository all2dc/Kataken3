#pragma once
#include "../mips.h"
typedef struct{u32 cenas,decod,kb,expulsas,semmem,estouro,fortes,semi,espera,pior,puladas,ocupado,nocup,maxocup;}PvrConta;
extern PvrConta pvr_conta;
void pvr_ligar(void);void pvr_mostrar(void);
