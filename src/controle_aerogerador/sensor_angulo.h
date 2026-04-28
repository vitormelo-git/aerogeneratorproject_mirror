#ifndef sensor_angulo.h
#define sensor_angulo.h

#define SENSOR_TORRE 0
#define SENSOR_BIRUTA 1

void iniciar_sensor_angulo(void);
void controle_alinhamento(float *angulo_torre, float *angulo_biruta);
void iniciar_controle_motor(void);

#endif