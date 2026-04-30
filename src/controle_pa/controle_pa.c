#include <stdio.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/adc.h"
#include "driver/ledc.h"
#include  "controle_pa.h"



#define POTENCIOMETRO_CANAL   ADC1_CHANNEL_6  
#define PINO_SERVO            25
#define LEDC_TIMER            LEDC_TIMER_0
#define LEDC_MODE             LEDC_LOW_SPEED_MODE
#define LEDC_CHANNEL          LEDC_CHANNEL_0
#define LEDC_DUTY_RES         LEDC_TIMER_13_BIT 
#define LEDC_FREQUENCY        50 
#define SERVO_MIN_PULSEWIDTH  200  
#define SERVO_MAX_PULSEWIDTH  1024 

static int ultimo_angulo_alvo=45;

long map(long x, long in_min, long in_max, long out_min, long out_max) {
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}


void iniciar_controle_pa(void) {
    adc1_config_width(ADC_WIDTH_BIT_12);
    adc1_config_channel_atten(POTENCIOMETRO_CANAL, ADC_ATTEN_DB_11);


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

// Funcionamento do sistema

void processar_controle_pa(bool modo_invertido) {
    
    int forca_vento_raw = adc1_get_raw(POTENCIOMETRO_CANAL);
    int vento_porcentagem = map(forca_vento_raw, 0, 4095, 0, 100);
    int angulo_alvo_vento=45;
    int ultimo_estado_vento=45; 
    
    // --- 1. DECIDE A POSIÇÃO BASEADA APENAS NO VENTO ---
    if (vento_porcentagem < 28) {
        angulo_alvo_vento = 45; 
    } else if (vento_porcentagem > 35 && vento_porcentagem < 75) {
        angulo_alvo_vento = 15; 
    } else if (vento_porcentagem > 82) {
        angulo_alvo_vento = 90; 
    } else {
        angulo_alvo_vento = ultimo_estado_vento; // Mantém a última decisão do vento
    }

    // Salva a decisão limpa do vento para usar na próxima zona morta
    ultimo_estado_vento = angulo_alvo_vento;

    // --- 2. LÓGICA DE INVERSÃO (Adaptada para Servomotor) ---
    int angulo_alvo_final = angulo_alvo_vento;
    if (modo_invertido) {
        // Se a torre está de costas, a pá vira para o lado oposto (180 - x)
        angulo_alvo_final = 180 - angulo_alvo_vento;
    }       
    
    // --- 3. MOVIMENTO GRADUAL E PRINT CONTÍNUO ---
    if (angulo_alvo_final != ultimo_angulo_alvo) {
        
        int passos_transicao = 50; 
        int delay_por_passo = 1000 / passos_transicao; // Resulta em 20ms por passo (1 segundo total)

        for (int i = 1; i <= passos_transicao; i++) {
            
            int angulo_intermediario = map(i, 0, passos_transicao, ultimo_angulo_alvo, angulo_alvo_final);
            
            // Trava de Segurança Extra para não quebrar o servo caso a matemática fuja de 0-180
            if(angulo_intermediario < 0) angulo_intermediario = 0;
            if(angulo_intermediario > 180) angulo_intermediario = 180;

            uint32_t duty = map(angulo_intermediario, 0, 180, SERVO_MIN_PULSEWIDTH, SERVO_MAX_PULSEWIDTH);
            ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, duty);
            ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);

            int vento_vivo_raw = adc1_get_raw(POTENCIOMETRO_CANAL);
            int vento_vivo_porc = map(vento_vivo_raw, 0, 4095, 0, 100);

            printf("Sinal ADC: %d | Vento: %d%% | >>> Movendo Pa: %d graus (Invertido: %s)\n", 
                    vento_vivo_raw, vento_vivo_porc, angulo_intermediario, modo_invertido ? "SIM" : "NAO");

            vTaskDelay(pdMS_TO_TICKS(delay_por_passo)); 
        }

        ultimo_angulo_alvo = angulo_alvo_final;
        
    } else {
        printf("Sinal ADC: %d | Vento: %d%% | Angulo da Pa: %d graus (Invertido: %s)\n", 
                forca_vento_raw, vento_porcentagem, ultimo_angulo_alvo, modo_invertido ? "SIM" : "NAO");
        
        vTaskDelay(pdMS_TO_TICKS(50)); 
    }
}

int obter_angulo_atual_pa(void){
    return ultimo_angulo_alvo;
}