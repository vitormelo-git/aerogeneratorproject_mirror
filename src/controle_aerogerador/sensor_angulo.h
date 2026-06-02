#ifndef SENSOR_ANGULO_H
#define SENSOR_ANGULO_H

#include <stdbool.h>

void calibrar_sensores(void);
void iniciar_controle_motor(void);
void iniciar_sensor_angulo(void);
bool controle_alinhamento(float *angulo_torre, float *angulo_biruta);
float obter_theta_relativo(void);

// Novas funções para o modo manual
void mover_torre_manual(float angulo_alvo);
float obter_angulo_torre_atual(void);
float obter_angulo_biruta_atual(void);


#endif