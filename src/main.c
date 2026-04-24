#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "controle_pa.h"

static const char *TAG1 = "Inclinação da Pá:";

void app_main(void){
    ESP_LOG(TAG1, "Iniciando sistema de inclinação da pá...");
    iniciar_coltrole_pa();

    while(1){
        
        processador_controle_pa();


    }




}

