#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "esp_wifi.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "mqtt_client.h"

//Configurações da rede
#define WIFI_SSID      "NOME_DA_SUA_REDE_WIFI" //Alterar depois
#define WIFI_PASS      "SENHA_DA_SUA_REDE_WIFI" //Aterar depois
#define BROKER_URI     "mqtt://broker.hivemq.com"
#define TOPIC_PUB      "esp32/teste/enviar"
#define TOPIC_SUB      "esp32/teste/receber"

static const char *TAG = "MQTT_APP";
esp_mqtt_client_handle_t mqtt_client = NULL;

//Eventos MQTT
