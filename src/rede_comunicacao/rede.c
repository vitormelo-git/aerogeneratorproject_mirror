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
#include "cJSON.h" 
#include "rede.h"

// CONFIGURAÇÕES DA REDE E DA PLACA
#define WIFI_SSID       "AndroidAP6B06"
#define WIFI_PASS       "qlwx2206"
#define BROKER_URI          "mqtt://igbt.eesc.usp.br:1883"
#define BROKER_USER         "iotsel"
#define BROKER_PASS         "w800btplus"

// IDENTIFICAÇÃO DESTA UNIDADE FÍSICA
#define ID_AEROGERADOR      2  
#define LOCAL_AEROGERADOR   "Casa do João" 

static const char *TAG = "REDE_MQTT";
esp_mqtt_client_handle_t client;

// Variáveis exportadas para a main.c atuar
extern float comando_angulo_gerador;
extern float comando_angulo_helice;
extern bool novo_comando_recebido;
extern bool modo_manual;
extern bool flag_calibrar; 


// TRATAMENTO DE EVENTOS MQTT E FILTRAGEM JSON
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    esp_mqtt_event_handle_t event = event_data;
    
    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "Conectado ao Broker MQTT da USP!");
            
            // 1. Assina o canal de comandos da interface web (Node.js)
            esp_mqtt_client_subscribe(client, "aerogerador/comandos", 0);

            // ---> NOVO: Assina o canal exclusivo de controle manual (Mosquitto/Terminal)
            esp_mqtt_client_subscribe(client, "aerogerador/controle", 0);
            
            // 2. Envia a localização ESTÁTICA apenas UMA vez (com flag Retain = 1)
            char json_local[150];
            sprintf(json_local, "{\"id\":%d, \"local\":\"%s\"}", ID_AEROGERADOR, LOCAL_AEROGERADOR);
            esp_mqtt_client_publish(client, "aerogerador/local", json_local, 0, 1, 1); 
            
            ESP_LOGI(TAG, "📍 Localizacao estatica (%s) publicada com Retain.", LOCAL_AEROGERADOR);
            break;
            
        case MQTT_EVENT_DATA:
            // ---> NOVO: Filtra para processar se o tópico for 'comandos' OU 'controle'
            if ((strncmp(event->topic, "aerogerador/comandos", event->topic_len) == 0) || 
                (strncmp(event->topic, "aerogerador/controle", event->topic_len) == 0)) {
                
                char *json_str = malloc(event->data_len + 1);
                memcpy(json_str, event->data, event->data_len);
                json_str[event->data_len] = '\0';
                
                cJSON *root = cJSON_Parse(json_str);
                if (root != NULL) {
                    cJSON *id_item = cJSON_GetObjectItem(root, "id");
                    
                    // FILTRO DE FROTA: A placa SÓ processa se o "id" do JSON for igual ao dela
                    if (id_item != NULL && id_item->valueint == ID_AEROGERADOR) {
                        
                        // Printa no log qual foi o tópico que enviou a ordem (opcional, mas ótimo para debug)
                        ESP_LOGW(TAG, "📥 [COMANDO] Mensagem recebida via MQTT (%.*s) para esta unidade (#%d)!", 
                                 event->topic_len, event->topic, ID_AEROGERADOR);
                        
                        // Extrai alteração de Modo de Operação
                        cJSON *modo = cJSON_GetObjectItem(root, "modo_manual");
                        if (modo != NULL) {
                            modo_manual = (modo->valueint == 1);
                            ESP_LOGI(TAG, "   └─ Transicionado para o Modo: %s", modo_manual ? "MANUAL" : "AUTOMATICO");
                        }

                        // Extrai o comando de calibração
                        cJSON *cmd_calibrar = cJSON_GetObjectItem(root, "calibrar");
                        if (cmd_calibrar != NULL && cmd_calibrar->valueint == 1) {
                            flag_calibrar = true;
                            ESP_LOGW(TAG, "   └─ Comando de CALIBRACAO (Zero-Set) recebido!");
                        }
                        
                        // Extrai alteração de Ângulos
                        cJSON *gerador = cJSON_GetObjectItem(root, "gerador");
                        cJSON *helice = cJSON_GetObjectItem(root, "helice");
                        
                        if (gerador != NULL && helice != NULL) {
                            comando_angulo_gerador = gerador->valuedouble;
                            comando_angulo_helice = helice->valuedouble;
                            novo_comando_recebido = true;
                            ESP_LOGI(TAG, "   └─ Novos Alvos Recebidos -> Torre (α): %.1f° | Helice (γ): %.1f°", 
                                     comando_angulo_gerador, comando_angulo_helice);
                        }
                    }
                    cJSON_Delete(root);
                }
                free(json_str);
            }
            break;
            
        case MQTT_EVENT_ERROR:
            ESP_LOGE(TAG, "Erro na conexao MQTT");
            break;
            
        default:
            break;
    }
}

// ==========================================
// ROTINAS DE INICIALIZAÇÃO
// ==========================================
static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        esp_wifi_connect();
        ESP_LOGI(TAG, "Tentando reconectar ao Wi-Fi...");
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Wi-Fi conectado! IP: " IPSTR, IP2STR(&event->ip_info.ip));
    }
}

void iniciar_rede(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = BROKER_URI,
        .credentials.username = BROKER_USER,
        .credentials.authentication.password = BROKER_PASS
    };

    client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(client);
}

// FUNÇÃO DE ENVIO DE TELEMETRIA

void enviar_dados_mqtt(float torre, float biruta, float relativo, int pa, float potencia) {
    char json_dados[200]; 
    
    sprintf(json_dados, "{\"id\":%d, \"torre\":%.2f, \"biruta\":%.2f, \"relativo\":%.2f, \"pa\":%d, \"potencia\":%.2f}", 
            ID_AEROGERADOR, torre, biruta, relativo, pa, potencia);

    // Publica no canal único de telemetria
    esp_mqtt_client_publish(client, "aerogerador", json_dados, 0, 1, 0); 
    
    // Mostra no terminal o pacote exato enviado a cada envio
    ESP_LOGI(TAG, "[TELEMETRIA] Publicado em 'aerogerador': %s", json_dados);
}