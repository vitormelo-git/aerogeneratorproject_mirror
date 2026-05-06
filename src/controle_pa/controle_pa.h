#ifndef controle_pa.h
#define controle_pa.h
#include <stdbool.h>

void iniciar_coltrole_pa(void);
void processar_controle_pa(bool modo_invertido);
int obter_angulo_atual_pa(void);
float obter_potencia(void);
void calcular_potencia(int vento_pct, int angulo);

#endif