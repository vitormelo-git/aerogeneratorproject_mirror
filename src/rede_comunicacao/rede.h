#ifndef REDE_H
#define REDE_H

// Configurações

#define WIFI_SSID      "NOME_DA_SUA_REDE_WIFI"
#define WIFI_PASS      "SENHA_DA_SUA_REDE_WIFI"
#define BROKER_URI     "mqtt://broker.hivemq.com"
#define TOPIC_PUB      "esp32/teste/enviar"
#define TOPIC_SUB      "esp32/teste/receber"

//Inicializa o Wi-Fi no modo Station
void wifi_init_sta(void);
//Configura o cliente MQTT e registra os eventos
void mqtt_app_init(void);
//Função auxiliar para publicar a mensagem com o contador
void mqtt_publish_message(int contador);

void iniciar_rede_mqtt(void);

void publicar_telemetria_mqtt(const char* mensagem_json);

#endif 