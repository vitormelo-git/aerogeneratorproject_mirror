#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/adc.h"
#include "driver/gpio.h" 
#include "esp_rom_sys.h"
#include "controle_pa.h"

#define POTENCIOMETRO_CANAL   ADC1_CHANNEL_6  
#define PINO_DIR_2  32
#define PINO_STEP_2 33

#define PASSOS_POR_VOLTA 200
#define DELAY_PASSOS_US 2000

static int ultimo_angulo_alvo=45;

long map(long x, long in_min, long in_max, long out_min, long out_max) {
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}



void iniciar_controle_pa(void){

    adc1_config_width(ADC_WIDTH_BIT_12);
    adc1_config_channel_atten(POTENCIOMETRO_CANAL, ADC_ATTEN_DB_11);

    gpio_reset_pin(PINO_DIR_2);
    gpio_set_direction(PINO_DIR_2,GPIO_MODE_OUTPUT);

    gpio_reset_pin(PINO_STEP_2);
    gpio_set_direction(PINO_STEP_2,GPIO_MODE_OUTPUT);

    printf("motor de passo inicializado");
}

// Funcionamento do sistema

void processar_controle_pa(void) {
    
        int forca_vento_raw = adc1_get_raw(POTENCIOMETRO_CANAL);
        int vento_porcentagem = map(forca_vento_raw, 0, 4095, 0, 100);
        int angulo_alvo = 45; 
        
        // --- A HISTERESE ---
        if (vento_porcentagem < 28) {
            angulo_alvo = 45; 
        } else if (vento_porcentagem > 35 && vento_porcentagem < 75) {
            angulo_alvo = 15; 
        } else if (vento_porcentagem > 82) {
            angulo_alvo = 90; 
        } else {
            angulo_alvo = ultimo_angulo_alvo; // Mantém o estado na zona morta
        }

        // --- LÓGICA DE MOVIMENTO GRADUAL E PRINT CONTÍNUO ---
        if (angulo_alvo != ultimo_angulo_alvo) {
            
                
                int diferenca_graus=angulo_alvo - ultimo_angulo_alvo;

                if (diferenca_graus>0){
                    gpio_set_level(PINO_DIR_2,1);} 
               
                else{
                    gpio_set_level(PINO_DIR_2,0);
                    diferenca_graus = -diferenca_graus;}

                int passos = (diferenca_graus*PASSOS_POR_VOLTA)/ 360;
                int delay_ms_por_passo = 1000 / (passos > 0 ? passos : 1);

                for(int i =0; i< passos; i++){

                    gpio_set_level(PINO_STEP_2,1);
                    esp_rom_delay_us(DELAY_PASSOS_US);

                    gpio_set_level(PINO_STEP_2,0);
                    esp_rom_delay_us(DELAY_PASSOS_US);
                    
                    int vento_vivo_raw = adc1_get_raw(POTENCIOMETRO_CANAL);
                    int vento_vivo_porc = map(vento_vivo_raw, 0, 4095, 0, 100);
                    int angulo_intermediario = map(i, 0, passos, ultimo_angulo_alvo, angulo_alvo);

                    // Print contínuo durante o movimento!
                    printf("Sinal ADC: %d | Vento: %d%% | >>> Movendo Pa: %d graus\n", vento_vivo_raw, vento_vivo_porc, angulo_intermediario);

                     // Deixa o FreeRTOS respirar e faz a transição durar exatamente ~1 segundo
                    vTaskDelay(pdMS_TO_TICKS(delay_ms_por_passo));

}
    
                ultimo_angulo_alvo=angulo_alvo;
          
        } else {
            // SE NÃO PRECISA MOVER: Apenas imprime o estado normal e dá um delay curto
            printf("Sinal ADC: %d | Vento: %d%% | Angulo da Pa: %d graus\n", forca_vento_raw, vento_porcentagem, ultimo_angulo_alvo);
            
            vTaskDelay(pdMS_TO_TICKS(50)); 
        }
    
}