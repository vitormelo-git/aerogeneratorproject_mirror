#include <stdio.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "controle_aerogerador/sensor_angulo.h"
#include "controle_pa/controle_pa.h"          
#include "rede_comunicacao/rede.h"            

static const char *TAG1 = "Inclinacao da Pa:";
static const char *TAG2 = "Direcao do aerogerador:";

// Variáveis globais vindas do módulo MQTT (rede.c)
float comando_angulo_gerador = 0.0;
float comando_angulo_helice = 0.0;
bool novo_comando_recebido = false;
bool flag_calibrar = false; 

// --- NOVOS MODOS DE OPERAÇÃO ---
// 0 = Automático Local (Sensores Físicos)
// 1 = Manual (Terminal/Site)
// 2 = Automático Externo (Dados do canal 'climatic')
int modo_operacao = 0; 
float velocidade_externa = 0.0;
float angulo_externo = 0.0;

void app_main(void){
    ESP_LOGI(TAG1 ,"Iniciando sistema de inclinacao da pá...");
    ESP_LOGI(TAG2 ,"Iniciando sistema de direcionamento do aerogerador...");
    
    iniciar_controle_motor();
    iniciar_sensor_angulo();
    iniciar_controle_pa();
    iniciar_rede(); 

    float angulo_torre = 0.0;
    float angulo_biruta = 0.0;

    TickType_t ultimo_envio_mqtt = xTaskGetTickCount();
    const TickType_t intervalo_mqtt = pdMS_TO_TICKS(10000); 

    while(1){
        // --- 1. VERIFICA COMANDO DE CALIBRAÇÃO ---
        if (flag_calibrar) {
            ESP_LOGW("MAIN", "Executando calibração dos sensores de ângulo...");
            calibrar_sensores();
            flag_calibrar = false; 
        }

        // --- 2. FÍSICA E ALINHAMENTO ---
        float theta_atual = obter_theta_relativo();
        
        atualizar_angulo_relativo_pa(theta_atual);
        atualizar_calculo_potencia();
        
        if (modo_operacao == 1) {
            // == MODO MANUAL ==
            if (novo_comando_recebido) {
                novo_comando_recebido = false; 
                ESP_LOGW("MAIN", "EXECUTANDO ORDEM REMOTA MANUAL!");
                
                mover_torre_manual(comando_angulo_gerador);
                mover_pa_manual((int)comando_angulo_helice);
            }
            
            angulo_torre = obter_angulo_torre_atual();
            angulo_biruta = obter_angulo_biruta_atual();
            
        } else {
            // == MODO AUTOMÁTICO (Físico ou Climático) ==
            controle_alinhamento(&angulo_torre, &angulo_biruta);
            processar_controle_pa();
        }

        // --- 3. TELEMETRIA ---
        float alpha = angulo_torre;
        float beta  = angulo_biruta;
        float theta = theta_atual; 
        int   gamma = obter_angulo_atual_pa();
        float pt    = obter_potencia();

        if ((xTaskGetTickCount() - ultimo_envio_mqtt) >= intervalo_mqtt) {
            enviar_dados_mqtt(alpha, beta, theta, gamma, pt);
            ultimo_envio_mqtt = xTaskGetTickCount(); 
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}