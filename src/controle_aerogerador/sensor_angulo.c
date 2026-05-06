#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "driver/i2c.h"
#include "SENSOR_ANGULO.H"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"


// --- Pinos do Sensor 1 (I2C 0) ---
#define I2C_0_SDA           21 
#define I2C_0_SCL           22 

// --- Pinos do Sensor 2 (I2C 1) ---
#define I2C_1_SDA           18 
#define I2C_1_SCL           19 

#define PINO_DIR 26
#define PINO_STEP 27


#define PASSOS_POR_VOLTA 200
#define DELAY_PASSOS_US 2000

// Configurações Gerais
#define I2C_FREQ_HZ         400000 
#define I2C_TIMEOUT_MS      1000
#define MT6701_ENDERECO     0x06
#define REGISTRADOR_ANGULO  0x03

void iniciar_controle_motor(void){
    gpio_reset_pin(PINO_DIR);
    gpio_set_direction(PINO_DIR,GPIO_MODE_OUTPUT);

    gpio_reset_pin(PINO_STEP);
    gpio_set_direction(PINO_STEP,GPIO_MODE_OUTPUT);

    
    printf("motor de passo inicializado");
}


void iniciar_sensor_angulo(void){

    // 1. Configura a primeira via (Sensor Torre)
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

    // 2. Configura a segunda via (Sensor Pás)
    i2c_config_t conf_1 = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_1_SDA,
        .scl_io_num = I2C_1_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_FREQ_HZ,
    };
    i2c_param_config(I2C_NUM_1, &conf_1);
    i2c_driver_install(I2C_NUM_1, conf_1.mode, 0, 0, 0);

    printf("MT6701: Sensor 1 (Pinos 21/22) e Sensor 2 (Pinos 18/19) iniciados!\n");
}


static float leitura_individual(i2c_port_t porta_i2c) {
    uint8_t dados_recebidos[2];
    uint8_t registrador_alvo = REGISTRADOR_ANGULO;
    
    esp_err_t erro = i2c_master_write_read_device(
        porta_i2c, MT6701_ENDERECO, &registrador_alvo, 1, 
        dados_recebidos, 2, pdMS_TO_TICKS(I2C_TIMEOUT_MS)
    );

    if (erro != ESP_OK) {
        return -1.0; // Retorna -1 se o fio estiver solto
    }

    uint16_t raw_angle = (dados_recebidos[0] << 6) | (dados_recebidos[1] >> 2);
    return (raw_angle * 360.0) / 16384.0;
}


static float theta_relativo = 0.0;

bool controle_alinhamento(float *angulo_torre, float *angulo_biruta) {
    
    *angulo_torre = leitura_individual(I2C_NUM_0);
    *angulo_biruta = leitura_individual(I2C_NUM_1);

    // Proteção: Se falhar, assume falso para segurança
    if (*angulo_torre < 0 || *angulo_biruta < 0) {
        return false; 
    }
    
    float val_torre = *angulo_torre;
    float val_biruta = *angulo_biruta;
    float diferenca = val_biruta - val_torre;

    // --- A MÁGICA DO CAMINHO MAIS CURTO ---
    if (diferenca > 180.0) {
        diferenca -= 360.0;
    } else if (diferenca < -180.0) {
        diferenca += 360.0;
    }

    theta_relativo = diferenca;
   
    // --- LÓGICA DE INVERSÃO E SINALIZADOR ---
    bool modo_invertido = false; // Começa assumindo que está de frente

    if (diferenca > 135.0) {  
        diferenca = diferenca - 180.0;
        modo_invertido = true; // Avisa que virou de costas!
    } else if (diferenca < -135.0) {
        diferenca = diferenca + 180.0;
        modo_invertido = true; // Avisa que virou de costas!
    }

    // --- ZONA MORTA ---
    if (diferenca > -3.0 && diferenca < 3.0) {
        // Se já está alinhado, só devolve o estado atual (frente ou costas)
        return modo_invertido; 
    }

    // --- MOVIMENTO DO MOTOR ---
    int diferenca_graus = (int)diferenca;

    if (diferenca_graus > 0) {
        gpio_set_level(PINO_DIR, 1); 
    } else {
        gpio_set_level(PINO_DIR, 0); 
        diferenca_graus = -diferenca_graus; 
    }

    int passos = (diferenca_graus * PASSOS_POR_VOLTA) / 360;

    for(int i = 0; i < passos; i++) {
        gpio_set_level(PINO_STEP, 1);
        esp_rom_delay_us(DELAY_PASSOS_US);
        gpio_set_level(PINO_STEP, 0);
        esp_rom_delay_us(DELAY_PASSOS_US);
    }
    
    printf("Torre ajustada! Moveu: %d graus | Modo Invertido: %s\n", (int)diferenca, modo_invertido ? "SIM" : "NAO");

    // Retorna a resposta final para o main
    return modo_invertido;
}

float obter_theta_relativo(void) { return theta_relativo; }