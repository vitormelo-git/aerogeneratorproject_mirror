#ifndef CONTROLE_PA_H
#define CONTROLE_PA_H

void iniciar_controle_pa(void);
void processar_controle_pa(void);
int obter_angulo_atual_pa(void);
float obter_potencia(void);
void mover_pa_manual(int angulo_alvo);
void atualizar_angulo_relativo_pa(float theta);
void atualizar_calculo_potencia(void);

#endif