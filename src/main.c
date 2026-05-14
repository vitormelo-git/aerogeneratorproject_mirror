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
    iniciar_controle_motor();
    iniciar_sensor_angulo();
    iniciar_controle_pa();
    iniciar_rede_mqtt();

    float angulo_torre = 0.0;
    float angulo_biruta = 0.0;
    char payload_json[200];
    

    bool estado_invertido = false;


    while(1){
        
        processar_controle_pa(estado_invertido);
        controle_alinhamento(&angulo_torre, &angulo_biruta);
        float alpha = angulo_torre;
        float beta  = angulo_biruta;
        float theta = obter_theta_relativo();
        int   gamma = obter_angulo_atual_pa();
        float pt    = obter_potencia();



        // --- TELEMETRIA (Preparando o pacote) ---
        // O comando sprintf funciona como o printf, mas em vez de jogar na tela, ele salva dentro da variavel payload_json
        sprintf(payload_json, "{\"Ângulo relativo\": %.2f, \"Ângulo do Aerogerador\": %.2f, \"Ângulo da biruta\": %.2f, \"Ângulo da pá\": %d, \"pt\": %.2f}", 
                theta, alpha, beta, gamma, pt);

        // Mostra no terminal para você acompanhar
        printf("ENVIANDO PARA O SITE -> %s\n", payload_json);

        // Entrega o pacote para o "Carteiro" enviar via Wi-Fi/MQTT
        publicar_telemetria_mqtt(payload_json);

        // Pausa de 1 segundo (aumentamos um pouquinho para não inundar o servidor MQTT com mensagens)
        vTaskDelay(pdMS_TO_TICKS(1000));
        

    }

}

