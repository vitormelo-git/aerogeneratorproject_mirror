#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "controle_aerogerador/sensor_angulo.h"
#include "controle_pa/controle_pa.h"

static const char *TAG1 = "Inclinação da Pá:";
static const char *TAG2 = "Direção do aerogerador:";



void app_main(void){
    ESP_LOG(TAG1, "Iniciando sistema de inclinação da pá...");
    ESP_LOG(TAG1, "Iniciando sistema de inclinação da pá...");
    iniciar_controle_motor();
    iniciar_sensor_angulo();
    iniciar_coltrole_pa();

    float angulo_torre = 0.0;
    float angulo_biruta = 0.0;
    bool estado_invertido = false;


    while(1){
        
        processador_controle_pa(estado_invertido);
        controle_alinhamento(&angulo_torre, &angulo_biruta);
        int angulo_pa = obter_angulo_atual_pa();

        vTaskDelay(pdMS_TO_TICKS(10));

    }

}

