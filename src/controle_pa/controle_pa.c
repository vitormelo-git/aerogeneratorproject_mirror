#include <stdio.h>
#include <stdbool.h>
#include <math.h> 
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/adc.h"
#include "driver/ledc.h"
#include "controle_pa.h"


extern int modo_operacao;
extern float velocidade_externa; //Velocidade para o modo de operação 2 (interação com outros grupos)

#define POTENCIOMETRO_CANAL   ADC1_CHANNEL_6  
#define PINO_SERVO            13
#define LEDC_TIMER            LEDC_TIMER_0
#define LEDC_MODE             LEDC_LOW_SPEED_MODE
#define LEDC_CHANNEL          LEDC_CHANNEL_0
#define LEDC_DUTY_RES         LEDC_TIMER_13_BIT 
#define LEDC_FREQUENCY        50 
#define SERVO_MIN_PULSEWIDTH  200  
#define SERVO_MAX_PULSEWIDTH  1024 

static int angulo_atual = 45;       
static int alvo_base_memoria = 45;  
static float potencia_atual = 0.0;  
static float angulo_relativo_atual = 0.0; 

long map(long x, long in_min, long in_max, long out_min, long out_max) {
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

//FUNÇÃO DE MAPEAMENTO (0-12 m/s para 0-100%)
int converter_vento_climatico(float vel_ms) {
    //Saturação por segurança (limita entre 0 e 12 m/s)
    if (vel_ms > 12.0) vel_ms = 12.0;
    if (vel_ms < 0.0) vel_ms = 0.0;
    return (int)((vel_ms / 12.0) * 100.0);//Regra de três: (vel_ms / 12) * 100
}

void iniciar_controle_pa(void) {
    adc1_config_width(ADC_WIDTH_BIT_12);
    adc1_config_channel_atten(POTENCIOMETRO_CANAL, ADC_ATTEN_DB_12);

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

void atualizar_angulo_relativo_pa(float theta) { 
    angulo_relativo_atual = theta; 
}

void calcular_potencia(int vento_pct, int angulo_pa) {
    float v_norm = (float)vento_pct / 100.0;
    float fator_vento = v_norm * v_norm * v_norm; 

    float eficiencia_pa = 0.0;
    if (angulo_pa <= 15) {
        eficiencia_pa = (float)angulo_pa / 15.0; 
    } 
    else if (angulo_pa <= 90) {
        float erro_pa = ((float)angulo_pa - 15.0) / 75.0;
        eficiencia_pa = 1.0 - (erro_pa * erro_pa); 
    }
    if (eficiencia_pa < 0.0) eficiencia_pa = 0.0;

    float radianos = angulo_relativo_atual * M_PI / 180.0;
    float fator_yaw = pow(cos(radianos), 2); 

    potencia_atual = 15.5 * fator_vento * eficiencia_pa * fator_yaw;
}

void atualizar_calculo_potencia(void) {
    int vento_pct;
    
    if (modo_operacao == 2) {
        //Converte de 0-12m/s para 0-100%
        vento_pct = converter_vento_climatico(velocidade_externa); 
    } else {
        //Usa o potenciômetro 0-100%
        int vento_raw = adc1_get_raw(POTENCIOMETRO_CANAL);
        vento_pct = map(vento_raw, 0, 4095, 0, 100);
    }
    calcular_potencia(vento_pct, angulo_atual);
}

void processar_controle_pa(void) {
    int vento_pct;
    
    if (modo_operacao == 2) {
        // Converte de 0-12m/s para 0-100%
        vento_pct = converter_vento_climatico(velocidade_externa);
    } else {
        // Usa o potenciômetro 0-100%
        int vento_raw = adc1_get_raw(POTENCIOMETRO_CANAL);
        vento_pct = map(vento_raw, 0, 4095, 0, 100);
    }

    int alvo_base;
    if (vento_pct < 28) alvo_base = 45; 
    else if (vento_pct > 35 && vento_pct < 75) alvo_base = 15; 
    else if (vento_pct > 82) alvo_base = 90; 
    else alvo_base = alvo_base_memoria; 

    alvo_base_memoria = alvo_base; 

    if (alvo_base != angulo_atual) {
        int passos = 50; 
        int delay_ms = 1000 / passos; 

        for (int i = 1; i <= passos; i++) {
            int ang_temp = map(i, 0, passos, angulo_atual, alvo_base);
            if(ang_temp < 0) ang_temp = 0;
            if(ang_temp > 180) ang_temp = 180;

            uint32_t duty = map(ang_temp, 0, 180, SERVO_MIN_PULSEWIDTH, SERVO_MAX_PULSEWIDTH);
            ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, duty);
            ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
            vTaskDelay(pdMS_TO_TICKS(delay_ms)); 
        }
        angulo_atual = alvo_base;
    } else {
        vTaskDelay(pdMS_TO_TICKS(50)); 
    }
}

int obter_angulo_atual_pa(void) { return angulo_atual; }
float obter_potencia(void) { return potencia_atual; }

void mover_pa_manual(int angulo_alvo) {
    if(angulo_alvo < 0) angulo_alvo = 0;
    if(angulo_alvo > 180) angulo_alvo = 180;

    if (angulo_alvo != angulo_atual) {
        int passos = 50; 
        int delay_ms = 1000 / passos; 
        for (int i = 1; i <= passos; i++) {
            int ang_temp = map(i, 0, passos, angulo_atual, angulo_alvo);
            uint32_t duty = map(ang_temp, 0, 180, SERVO_MIN_PULSEWIDTH, SERVO_MAX_PULSEWIDTH);
            ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, duty);
            ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
            vTaskDelay(pdMS_TO_TICKS(delay_ms)); 
        }
        angulo_atual = angulo_alvo;
    }
}