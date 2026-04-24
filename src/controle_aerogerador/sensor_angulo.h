#ifndef SENSOR_ANGULO.H
#define SENSOR_ANGULO.H

#define SENSOR_TORRE 0
#define SENSOR_BIRUTA 1

void iniciar_sensor_angulo(void);
float ler_angulo(int id_sensor);

#endif