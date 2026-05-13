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

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    esp_mqtt_event_handle_t event = event_data;
    esp_mqtt_client_handle_t client = event->client;

    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "Conectado ao Broker MQTT!");
            esp_mqtt_client_subscribe(client, TOPIC_SUB, 0);
            ESP_LOGI(TAG, "Inscrito no tópico: %s", TOPIC_SUB);
            break;
            
        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGI(TAG, "Desconectado do Broker MQTT");
            break;
            
        case MQTT_EVENT_DATA:
            ESP_LOGI(TAG, "Mensagem recebida!");
            printf("Tópico: %.*s\r\n", event->topic_len, event->topic);
            printf("Conteúdo: %.*s\r\n", event->data_len, event->data);
            //Fazer lógica de liga e desliga depois 
            break;
            
        default:
            break;
    }
}

//Eventos Wi-Fi
static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI(TAG, "Falha na conexão Wi-Fi");
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Wi-Fi Conectado! IP: " IPSTR, IP2STR(&event->ip_info.ip));
        //Inicia o MQTT apenas após conectar ao Wi-Fi
        if (mqtt_client != NULL) {
            esp_mqtt_client_start(mqtt_client);
        }
    }
}

// Inicialização do Wi-Fi
void wifi_init_sta(void) {
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL);

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
        },
    };

    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    esp_wifi_start();
}

//main
void app_main(void) {
    //Inicializaçõa da flash
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    //Inicializa o Wi-Fi
    ESP_LOGI(TAG, "Iniciando Wi-Fi...");
    wifi_init_sta();

    //Configura o Cliente MQTT
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = BROKER_URI,
    };
    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);

    //Loop de Publicação contínua
    char payload[50];
    int contador = 0;

    while (1) {
        //Atraso de 5 segundos (o FreeRTOS libera o processador nesse tempo)
        vTaskDelay(5000 / portTICK_PERIOD_MS); 

        //Publica apenas se o Wi-Fi e o MQTT já estiverem prontos
        if (mqtt_client != NULL) {
            sprintf(payload, "Olá do ESP-IDF! Mensagem: %d", contador++);
            
            //Publica a mensagem (QoS 0)
            int msg_id = esp_mqtt_client_publish(mqtt_client, TOPIC_PUB, payload, 0, 0, 0);
            if (msg_id != -1) {
                ESP_LOGI(TAG, "Mensagem publicada: %s", payload);
            }
        }
    }
}

