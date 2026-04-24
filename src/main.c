#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/adc.h"
#include "driver/ledc.h"
#include "esp_log.h"

static const char *TAG = "POC_SERVO";

#define POTENCIOMETRO_CANAL   ADC1_CHANNEL_6  
#define PINO_SERVO            25

#define LEDC_TIMER            LEDC_TIMER_0
#define LEDC_MODE             LEDC_LOW_SPEED_MODE
#define LEDC_CHANNEL          LEDC_CHANNEL_0
#define LEDC_DUTY_RES         LEDC_TIMER_13_BIT 
#define LEDC_FREQUENCY        50 

#define SERVO_MIN_PULSEWIDTH  200  
#define SERVO_MAX_PULSEWIDTH  1024 

void adc_init(void) {
    adc1_config_width(ADC_WIDTH_BIT_12);
    adc1_config_channel_atten(POTENCIOMETRO_CANAL, ADC_ATTEN_DB_11);
}

void servo_init(void) {
    ledc_timer_config_t ledc_timer = {
        .speed_mode       = LEDC_MODE,
        .timer_num        = LEDC_TIMER,
        .duty_resolution  = LEDC_DUTY_RES,
        .freq_hz          = LEDC_FREQUENCY,  
        .clk_cfg          = LEDC_AUTO_CLK
    };
    ledc_timer_config(&ledc_timer);

    ledc_channel_config_t ledc_channel = {
        .speed_mode     = LEDC_MODE,
        .channel        = LEDC_CHANNEL,
        .timer_sel      = LEDC_TIMER,
        .intr_type      = LEDC_INTR_DISABLE,
        .gpio_num       = PINO_SERVO,
        .duty           = 0, 
        .hpoint         = 0
    };
    ledc_channel_config(&ledc_channel);
}

long map(long x, long in_min, long in_max, long out_min, long out_max) {
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

// --- LOOP PRINCIPAL ---
void app_main(void) {
    ESP_LOGI(TAG, "Iniciando PoC: Movimento Gradual e Print Continuo");

    adc_init();
    servo_init();

    // Começamos em 45 graus para não ter um pulo brusco na primeira vez que ligar
    int ultimo_angulo_alvo = 45; 

    while (1) {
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
            
            // Fatiamos 1 segundo em 50 passos de 20 milissegundos
            int passos_transicao = 50; 
            int delay_por_passo = 100 / passos_transicao; // Resulta em 20ms

            for (int i = 1; i <= passos_transicao; i++) {
                
                // A MÁGICA DO MAP AQUI: Interpola o ângulo do passo atual!
                int angulo_intermediario = map(i, 0, passos_transicao, ultimo_angulo_alvo, angulo_alvo);
                
                // Manda para o motor a posição intermediária
                uint32_t duty = map(angulo_intermediario, 0, 180, SERVO_MIN_PULSEWIDTH, SERVO_MAX_PULSEWIDTH);
                ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, duty);
                ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);

                // Como estamos num loop demorado, precisamos ler o sensor DENTRO dele
                // para o terminal não imprimir o mesmo valor velho 50 vezes.
                int vento_vivo_raw = adc1_get_raw(POTENCIOMETRO_CANAL);
                int vento_vivo_porc = map(vento_vivo_raw, 0, 4095, 0, 100);

                // Print indicando que está em movimento
                printf("Sinal ADC: %d | Vento: %d%% | >>> Movendo Pa: %d graus\n", vento_vivo_raw, vento_vivo_porc, angulo_intermediario);

                // Dorme só 20ms e repete
                vTaskDelay(pdMS_TO_TICKS(delay_por_passo)); 
            }

            // Atualiza a memória quando terminar a viagem
            ultimo_angulo_alvo = angulo_alvo;
            
        } else {
            // SE NÃO PRECISA MOVER: Apenas imprime o estado normal e dá um delay curto
            printf("Sinal ADC: %d | Vento: %d%% | Angulo da Pa: %d graus\n", forca_vento_raw, vento_porcentagem, ultimo_angulo_alvo);
            
            vTaskDelay(pdMS_TO_TICKS(50)); 
        }
    }
}