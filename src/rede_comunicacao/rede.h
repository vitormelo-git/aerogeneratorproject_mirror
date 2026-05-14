#ifndef REDE_H
#define REDE_H

#include <stdbool.h>
void iniciar_rede(void);
//Envia o pacote de dados do aerogerador para o Broker
void enviar_dados_mqtt(float alpha, float beta, float theta, int gamma, float pt, bool invertido);

#endif