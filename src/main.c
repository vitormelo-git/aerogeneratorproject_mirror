#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "controle_aerogerador/sensor_angulo.h"
#include "controle_pa/controle_pa.h"
#include "rede_comunicacao/rede.h"

static const char *TAG1 = "Inclinacao da Pá:";
static const char *TAG2 = "Direcao do aerogerador:";

void app_main(void){
    ESP_LOGI(TAG1 ,"Iniciando sistema de inclinacao da pá...");
    ESP_LOGI(TAG2 ,"Iniciando sistema de direcionamento do aerogerador...");
    
    // Inicialização do Hardware
    iniciar_controle_motor();
    iniciar_sensor_angulo();
    iniciar_controle_pa();

    iniciar_rede(); //Inicialização da Rede

    float angulo_torre = 0.0;
    float angulo_biruta = 0.0;
    bool estado_invertido = false;

    //Controle de tempo para envio MQTT
    TickType_t ultimo_envio_mqtt = xTaskGetTickCount();
    const TickType_t intervalo_mqtt = pdMS_TO_TICKS(5000); //5 segundos

    while(1){
        
        //Atualiza a posição da torre e pega o estado (frente/costas)
        estado_invertido = controle_alinhamento(&angulo_torre, &angulo_biruta);
        
        //Ajusta a pá baseada no vento e se a torre virou de costas
        processar_controle_pa(estado_invertido);
        //Coleta dados
        float alpha = angulo_torre;
        float beta  = angulo_biruta;
        float theta = obter_theta_relativo();
        int   gamma = obter_angulo_atual_pa();
        float pt    = obter_potencia();

        //Envia os dados para a nuvem apenas se já passou o tempo estipulado
        if ((xTaskGetTickCount() - ultimo_envio_mqtt) >= intervalo_mqtt) {
            enviar_dados_mqtt(alpha, beta, theta, gamma, pt, estado_invertido);
            ultimo_envio_mqtt = xTaskGetTickCount(); //Reseta o cronômetro
        }

        //Delay vital de 10ms para evitar travamento
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}