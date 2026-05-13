#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "controle_aerogerador/sensor_angulo.h"
#include "controle_pa/controle_pa.h"

static const char *TAG1 = "Inclinacao da Pá:";
static const char *TAG2 = "Direcao do aerogerador:";



void app_main(void){
    ESP_LOGI(TAG1 ,"Iniciando sistema de inclinacao da pá...");
    ESP_LOGI(TAG2 ,"Iniciando sistema de direcionamento do aerogerador...");
    iniciar_controle_motor();
    iniciar_sensor_angulo();
    iniciar_controle_pa();

    float angulo_torre = 0.0;
    float angulo_biruta = 0.0;
    

    bool estado_invertido = false;


    while(1){
        
        processar_controle_pa(estado_invertido);
        controle_alinhamento(&angulo_torre, &angulo_biruta);
        int angulo_pa = obter_angulo_atual_pa();
        float alpha = angulo_torre;
        float beta  = angulo_biruta;
        float theta = obter_theta_relativo();
        int   gamma = obter_angulo_atual_pa();
        float pt    = obter_potencia();
        vTaskDelay(pdMS_TO_TICKS(10));

    }

}

