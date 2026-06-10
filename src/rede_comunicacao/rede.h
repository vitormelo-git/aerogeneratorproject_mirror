#ifndef REDE_H
#define REDE_H

void iniciar_rede(void);
void enviar_dados_mqtt(float torre, float biruta, float relativo, int pa, float potencia);

#endif