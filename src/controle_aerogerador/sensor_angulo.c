#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "driver/i2c.h"
#include "SENSOR_ANGULO.H"

// --- Pinos do Sensor 1 (I2C 0) ---
#define I2C_0_SDA           21 
#define I2C_0_SCL           22 

// --- Pinos do Sensor 2 (I2C 1) ---
#define I2C_1_SDA           18 
#define I2C_1_SCL           19 

// Configurações Gerais
#define I2C_FREQ_HZ         400000 
#define I2C_TIMEOUT_MS      1000
#define MT6701_ENDERECO     0x06
#define REGISTRADOR_ANGULO  0x03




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

float ler_angulo(int id_sensor) {
    uint8_t dados_recebidos[2];
    uint8_t registrador_alvo = REGISTRADOR_ANGULO;
    
    // Descobre qual porta de hardware usar com base no pedido
    i2c_port_t porta_i2c;
    if (id_sensor == SENSOR_TORRE) {
        porta_i2c = I2C_NUM_0;
    } else if (id_sensor == SENSOR_BIRUTA) {
        porta_i2c = I2C_NUM_1;
    } else {
        printf("ERRO: Sensor ID invalido!\n");
        return -1.0;
    }

    // Comunica com o sensor selecionado
    esp_err_t erro = i2c_master_write_read_device(
        porta_i2c, 
        MT6701_ENDERECO, 
        &registrador_alvo, 1, 
        dados_recebidos, 2, 
        pdMS_TO_TICKS(I2C_TIMEOUT_MS)
    );

    if (erro != ESP_OK) {
        printf("ERRO: Falha ao ler o Sensor %d. Verifique os fios!\n", id_sensor);
        return -1.0; 
    }

    uint16_t raw_angle = (dados_recebidos[0] << 6) | (dados_recebidos[1] >> 2);
    float angulo_graus = (raw_angle * 360.0) / 16384.0;

    return angulo_graus;
}
