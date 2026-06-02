#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h> 
#include "esp_wifi.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "rede.h" 
#include "controle_aerogerador/sensor_angulo.h"

#define WIFI_SSID       "AndroidAP6B06"
#define WIFI_PASS       "qlwx2206"
#define BROKER_URI      "mqtt://broker.hivemq.com"

// =======================================================
// MUDE ESTE NUMERO PARA IDENTIFICAR A PLACA FISICA
// =======================================================
#define ID_AEROGERADOR  "2" 

// Constrói os tópicos dinamicamente durante a compilação
#define TOPIC_PUB       "aerogerador/" ID_AEROGERADOR "/telemetria"
#define TOPIC_SUB       "aerogerador/" ID_AEROGERADOR "/comandos"

static const char *TAG = "REDE_MQTT";
esp_mqtt_client_handle_t mqtt_client = NULL;

extern float comando_angulo_gerador;
extern float comando_angulo_helice;
extern bool novo_comando_recebido;
extern bool modo_manual; 

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    esp_mqtt_event_handle_t event = event_data;
    esp_mqtt_client_handle_t client = event->client;

    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "Conectado ao Broker! Inscrito no topico: %s", TOPIC_SUB);
            esp_mqtt_client_subscribe(client, TOPIC_SUB, 0);
            break;
            
        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "Desconectado do Broker MQTT");
            break;
            
        case MQTT_EVENT_DATA:
            if (strncmp(event->topic, TOPIC_SUB, event->topic_len) == 0) {
                char *json_string = malloc(event->data_len + 1);
                if (json_string != NULL) {
                    memcpy(json_string, event->data, event->data_len);
                    json_string[event->data_len] = '\0';
                    
                    ESP_LOGI(TAG, "Mensagem RAW Recebida: %s", json_string);

                    // ==========================================
                    // 1. CHECA SE É COMANDO DE CALIBRAÇÃO
                    // ==========================================
                    if (strstr(json_string, "\"calibrar\":1") != NULL) {
                        ESP_LOGW(TAG, ">>> COMANDO REMOTO: CALIBRANDO SENSORES ZERO <<<");
                        calibrar_sensores();
                    } 
                    // ==========================================
                    // 2. CHECA SE É MODO MANUAL
                    // ==========================================
                    else if (strstr(json_string, "\"modo_manual\":1") != NULL) {
                        modo_manual = true;
                        ESP_LOGW(TAG, ">>> MODO MANUAL ATIVADO <<<");
                    } 
                    // ==========================================
                    // 3. CHECA SE É MODO AUTOMÁTICO
                    // ==========================================
                    else if (strstr(json_string, "\"modo_manual\":0") != NULL) {
                        modo_manual = false;
                        ESP_LOGI(TAG, ">>> MODO AUTOMATICO ATIVADO <<<");
                    }
                    // ==========================================
                    // 4. RECEBE OS ÂNGULOS (SE ESTIVER MANUAL)
                    // ==========================================
                    else {
                        float g = 0.0, h = 0.0;
                        if (sscanf(json_string, "{\"gerador\":%f,\"helice\":%f}", &g, &h) == 2) {
                            comando_angulo_gerador = g;
                            comando_angulo_helice = h;
                            novo_comando_recebido = true;
                            ESP_LOGW(TAG, "COMANDO ACEITO -> Gerador: %.2f | Helice: %.2f", g, h);
                        } else {
                            ESP_LOGE(TAG, "Falha ao interpretar JSON dos angulos ou comando invalido.");
                        }
                    }
                    free(json_string);
                }
            }
            break;
            default:
            break;
    }
}

static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        ESP_LOGI(TAG, "Iniciando conexao Wi-Fi...");
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGE(TAG, "Falha na conexão Wi-Fi. Tentando reconectar...");
        vTaskDelay(pdMS_TO_TICKS(3000));
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Wi-Fi Conectado! IP: " IPSTR, IP2STR(&event->ip_info.ip));
        if (mqtt_client != NULL) esp_mqtt_client_start(mqtt_client);
    }
}

void iniciar_rede(void) {
    ESP_LOGI(TAG, "Inicializando Aerogerador ID: %s", ID_AEROGERADOR);
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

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

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = BROKER_URI,
    };
    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
}

void enviar_dados_mqtt(float alpha, float beta, float theta, int gamma, float pt, bool invertido) {
    if (mqtt_client != NULL) {
        char payload[150];
        snprintf(payload, sizeof(payload), 
                 "{\"torre\":%.2f, \"biruta\":%.2f, \"relativo\":%.2f, \"pa\":%d, \"potencia\":%.2f, \"invertido\":%d}",
                 alpha, beta, theta, gamma, pt, invertido ? 1 : 0);
        
        esp_mqtt_client_publish(mqtt_client, TOPIC_PUB, payload, 0, 0, 0);
        
        // --- PRINT RESTAURADO ---
        ESP_LOGI(TAG, "Telemetria enviada para [%s]: %s", TOPIC_PUB, payload);
    }
}