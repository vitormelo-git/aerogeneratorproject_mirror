#ifndef SENSOR_ANGULO.H
#define SENSOR_ANGULO.H

#define SENSOR_TORRE 0
#define SENSOR_BIRUTA 1

void iniciar_sensor_angulo(void);
bool controle_alinhamento(float *angulo_torre, float *angulo_biruta);
void iniciar_controle_motor(void);
float obter_theta_relativo(void) ;

#endif