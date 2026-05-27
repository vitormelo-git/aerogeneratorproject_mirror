#ifndef CONTROLE_PA_H
#define CONTROLE_PA_H

#include <stdbool.h>

void iniciar_controle_pa(void);
void processar_controle_pa(bool invertido);
int obter_angulo_atual_pa(void);
float obter_potencia(void);

// Nova função para o modo manual
void mover_pa_manual(int angulo_alvo);

#endif