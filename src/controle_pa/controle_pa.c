#include <stdio.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/adc.h"
#include "driver/ledc.h"
#include "controle_pa.h"

#define POTENCIOMETRO_CANAL   ADC1_CHANNEL_6  
#define PINO_SERVO            25
#define LEDC_TIMER            LEDC_TIMER_0
#define LEDC_MODE             LEDC_LOW_SPEED_MODE
#define LEDC_CHANNEL          LEDC_CHANNEL_0
#define LEDC_DUTY_RES         LEDC_TIMER_13_BIT 
#define LEDC_FREQUENCY        50 
#define SERVO_MIN_PULSEWIDTH  200  
#define SERVO_MAX_PULSEWIDTH  1024 

// --- MEMÓRIAS DO MÓDULO ---
static int angulo_atual = 45;       // Onde o servo está fisicamente agora
static int alvo_base_memoria = 45;  // Memória da histerese (salva o vento)
static float potencia_atual = 0.0;  // Agora é float para precisão no site!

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

// Calculo da potencia gerada
void calcular_potencia(int vento_pct, int angulo) {
    
    int angulo_efetivo = angulo > 90 ? (180 - angulo) : angulo;
    float eficiencia = 0.0;
    
    if (angulo_efetivo <= 15) {
        eficiencia = (float)angulo_efetivo / 15.0; 
    } 
    else if (angulo_efetivo <= 90) {
        eficiencia = (90.0 - (float)angulo_efetivo) / 75.0; // normalizado
    }

    if (eficiencia < 0) eficiencia = 0.0;

    float fator_vento = ((float)vento_pct * (float)vento_pct) / 100.0; 
    potencia_atual = fator_vento * 15.5 * eficiencia; 
}

// Funcionamento do sistema
void processar_controle_pa(bool invertido) {
    
    int vento_raw = adc1_get_raw(POTENCIOMETRO_CANAL);
    int vento_pct = map(vento_raw, 0, 4095, 0, 100);
    int alvo_base;
    
    // Inclinação da pá de acordo com o vento
    if (vento_pct < 28) alvo_base = 45; 
    else if (vento_pct > 35 && vento_pct < 75) alvo_base = 15; 
    else if (vento_pct > 82) alvo_base = 90; 
    else alvo_base = alvo_base_memoria; 

    alvo_base_memoria = alvo_base; 
    calcular_potencia(vento_pct, angulo_atual);

    // Angulo de acordo com a direção do vento
    int alvo_real;
    if(invertido){
        alvo_real=(180 - alvo_base);
    } 
    else{alvo_real=alvo_base;}
    
    // Movimento da pá
    if (alvo_real != angulo_atual) {
        
        int passos = 50; 
        int delay_ms = 1000 / passos; 

        for (int i = 1; i <= passos; i++) {
            
            int ang_temp = map(i, 0, passos, angulo_atual, alvo_real);
            
            if(ang_temp < 0) ang_temp = 0;
            if(ang_temp > 180) ang_temp = 180;

            uint32_t duty = map(ang_temp, 0, 180, SERVO_MIN_PULSEWIDTH, SERVO_MAX_PULSEWIDTH);
            ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, duty);
            ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);

            int v_raw = adc1_get_raw(POTENCIOMETRO_CANAL);
            int v_pct = map(v_raw, 0, 4095, 0, 100);

            printf("ADC: %d | Vento: %d%% | >>> Movendo Pa: %d graus (Inv: %s)\n", 
                    v_raw, v_pct, ang_temp, invertido ? "SIM" : "NAO");

            vTaskDelay(pdMS_TO_TICKS(delay_ms)); 
        }

        angulo_atual = alvo_real;
        
    } else {
        printf("ADC: %d | Vento: %d%% | Angulo Pa: %d graus (Inv: %s) | Potencia: %.2f W\n", 
                vento_raw, vento_pct, angulo_atual, invertido ? "SIM" : "NAO", potencia_atual);
        
        vTaskDelay(pdMS_TO_TICKS(50)); 
    }
}

//Dados de angulo e potencia

int obter_angulo_atual_pa(void) {
    return angulo_atual;
}

float obter_potencia(void) {
    return potencia_atual;
}