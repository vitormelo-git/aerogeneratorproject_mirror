#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "driver/gpio.h"
#include "driver/adc.h" 
#include "esp_rom_sys.h"
#include "SENSOR_ANGULO.H"

// Pinos do Sensor 1 (I2C 0 - Torre)
#define I2C_0_SDA           21 
#define I2C_0_SCL           22 

// Pino do Potenciômetro (Substituindo o Sensor 2 - Biruta)
#define PINO_POTENCIOMETRO  ADC1_CHANNEL_7 // Corresponde ao GPIO34

// Pinos do Motor (Padrão 4 fios: IN1, IN2, IN3, IN4)
#define PINO_MOTOR_1        26
#define PINO_MOTOR_2        33
#define PINO_MOTOR_3        25
#define PINO_MOTOR_4        32

// --- CONFIGURAÇÃO DE VELOCIDADE (9 RPM) ---
// SE FOR O MOTOR 28BYJ-48, MUDE O VALOR ABAIXO PARA 2048!
#define PASSOS_POR_VOLTA    2048 
#define RPM_ALVO            9

// Fórmula que calcula automaticamente o delay necessário em microssegundos
#define DELAY_PASSOS_US     (60000000 / (PASSOS_POR_VOLTA * RPM_ALVO))

// Configurações Gerais I2C
#define I2C_FREQ_HZ         400000 
#define I2C_TIMEOUT_MS      1000
#define MT6701_ENDERECO     0x06
#define REGISTRADOR_ANGULO  0x03

void iniciar_controle_motor(void){
    // Configura os 4 pinos do motor como saída
    gpio_reset_pin(PINO_MOTOR_1); gpio_set_direction(PINO_MOTOR_1, GPIO_MODE_OUTPUT);
    gpio_reset_pin(PINO_MOTOR_2); gpio_set_direction(PINO_MOTOR_2, GPIO_MODE_OUTPUT);
    gpio_reset_pin(PINO_MOTOR_3); gpio_set_direction(PINO_MOTOR_3, GPIO_MODE_OUTPUT);
    gpio_reset_pin(PINO_MOTOR_4); gpio_set_direction(PINO_MOTOR_4, GPIO_MODE_OUTPUT);

    printf("Motor inicializado | Velocidade: %d RPM | Delay calc: %d us\n", RPM_ALVO, DELAY_PASSOS_US);
}

void iniciar_sensor_angulo(void){

    // Configura a via I2C (Sensor Torre)
    i2c_config_t conf_0 = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_0_SDA,
        .scl_io_num = I2C_0_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_FREQ_HZ,
    };
    i2c_param_config(I2C_NUM_0, &conf_0);
    i2c_driver_install(I2C_NUM_0, conf_0.mode, 0, 0, 0);

    // Configura o ADC para o Potenciômetro
    adc1_config_width(ADC_WIDTH_BIT_12); 
    adc1_config_channel_atten(PINO_POTENCIOMETRO, ADC_ATTEN_DB_12); 

    printf("MT6701: Sensor 1 (Pinos 21/22) e Potenciômetro (GPIO34) iniciados!\n");
}

static float leitura_individual(i2c_port_t porta_i2c) {
    uint8_t dados_recebidos[2];
    uint8_t registrador_alvo = REGISTRADOR_ANGULO;
    
    esp_err_t erro = i2c_master_write_read_device(
        porta_i2c, MT6701_ENDERECO, &registrador_alvo, 1, 
        dados_recebidos, 2, pdMS_TO_TICKS(I2C_TIMEOUT_MS)
    );

    if (erro != ESP_OK) {
        return -1.0; 
    }

    uint16_t raw_angle = (dados_recebidos[0] << 6) | (dados_recebidos[1] >> 2);
    return (raw_angle * 360.0) / 16384.0;
}

static float theta_relativo = 0.0;
static int etapa_motor = 0; // Guarda a posição da sequência do motor

bool controle_alinhamento(float *angulo_torre, float *angulo_biruta) {
    
    *angulo_torre = leitura_individual(I2C_NUM_0);
    int adc_raw = adc1_get_raw(PINO_POTENCIOMETRO);
    *angulo_biruta = ((float)adc_raw * 360.0) / 4095.0;

    if (*angulo_torre < 0) {
        return false; 
    }
    
    float val_torre = *angulo_torre;
    float val_biruta = *angulo_biruta;
    float diferenca = val_biruta - val_torre;

    if (diferenca > 180.0) {
        diferenca -= 360.0;
    } else if (diferenca < -180.0) {
        diferenca += 360.0;
    }

    theta_relativo = diferenca;
   
    // --- LÓGICA DE INVERSÃO E SINALIZADOR ---
    bool modo_invertido = false; 

    if (diferenca > 135.0) {  
        diferenca = diferenca - 180.0;
        modo_invertido = true; 
    } else if (diferenca < -135.0) {
        diferenca = diferenca + 180.0;
        modo_invertido = true; 
    }

    // ZONA MORTA
    if (diferenca > -30.0 && diferenca < 30.0) {
        return modo_invertido; 
    }

    // --- MOVIMENTO DO MOTOR (4 FIOS) ---
    int diferenca_graus = (int)diferenca;
    int passos_a_dar = (diferenca_graus * PASSOS_POR_VOLTA) / 360;
    
    // Determina a direção (+1 para um lado, -1 para o outro)
    int direcao = (passos_a_dar > 0) ? 1 : -1;
    if (passos_a_dar < 0) passos_a_dar = -passos_a_dar; // Torna positivo para o loop

    // Sequência de ativação das bobinas equivalente à biblioteca Stepper do Arduino
    const uint8_t sequencia[4][4] = {
        {1, 0, 1, 0},
        {0, 1, 1, 0},
        {0, 1, 0, 1},
        {1, 0, 0, 1}
    };

    for(int i = 0; i < passos_a_dar; i++) {
        // Atualiza a etapa do motor mantendo-a entre 0 e 3
        if (direcao == 1) {
            etapa_motor = (etapa_motor + 1) % 4;
        } else {
            etapa_motor = (etapa_motor - 1 + 4) % 4;
        }

        // Aciona os pinos com a sequência atual
        gpio_set_level(PINO_MOTOR_1, sequencia[etapa_motor][0]);
        gpio_set_level(PINO_MOTOR_2, sequencia[etapa_motor][1]);
        gpio_set_level(PINO_MOTOR_3, sequencia[etapa_motor][2]);
        gpio_set_level(PINO_MOTOR_4, sequencia[etapa_motor][3]);
        
        esp_rom_delay_us(DELAY_PASSOS_US);
    }
    
    // Opcional: Desliga as bobinas após o movimento para evitar aquecimento do driver
    gpio_set_level(PINO_MOTOR_1, 0);
    gpio_set_level(PINO_MOTOR_2, 0);
    gpio_set_level(PINO_MOTOR_3, 0);
    gpio_set_level(PINO_MOTOR_4, 0);

    printf("Torre: %.2f | Biruta (Pot): %.2f | Ajuste: %d graus | Invertido: %s\n", 
           val_torre, val_biruta, (int)diferenca, modo_invertido ? "SIM" : "NAO");

    return modo_invertido;
}

float obter_theta_relativo(void) { return theta_relativo; }