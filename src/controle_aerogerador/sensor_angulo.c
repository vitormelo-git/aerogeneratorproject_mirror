#include <stdio.h>
#include <math.h> 
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "SENSOR_ANGULO.H" // Lembre-se de atualizar o .h também!

// --- PINOS I2C - SENSOR 1 (TORRE) ---
#define I2C_0_SDA           21 
#define I2C_0_SCL           22 

// --- PINOS I2C - SENSOR 2 (BIRUTA) ---
#define I2C_1_SDA           18 
#define I2C_1_SCL           19 

#define PINO_MOTOR_1        26
#define PINO_MOTOR_2        33
#define PINO_MOTOR_3        25
#define PINO_MOTOR_4        32

#define PASSOS_POR_VOLTA    2048 
#define RPM_ALVO            5  
#define DELAY_PASSOS_US     (60000000 / (PASSOS_POR_VOLTA * RPM_ALVO))

#define I2C_FREQ_HZ         400000 
#define I2C_TIMEOUT_MS      1000
#define MT6701_ENDERECO     0x06
#define REGISTRADOR_ANGULO  0x03

static float theta_relativo = 0.0;
static int etapa_motor = 0; 
static float angulo_torre_atual = 0.0; 

// --- VARIÁVEIS DE CALIBRAÇÃO (OFFSETS) ---
static float offset_torre = 0.0;
static float offset_biruta = 0.0;

const uint8_t sequencia[4][4] = {
    {1, 1, 0, 0},
    {0, 1, 1, 0},
    {0, 0, 1, 1},
    {1, 0, 0, 1}
};

void iniciar_controle_motor(void){
    gpio_reset_pin(PINO_MOTOR_1); gpio_set_direction(PINO_MOTOR_1, GPIO_MODE_OUTPUT);
    gpio_reset_pin(PINO_MOTOR_2); gpio_set_direction(PINO_MOTOR_2, GPIO_MODE_OUTPUT);
    gpio_reset_pin(PINO_MOTOR_3); gpio_set_direction(PINO_MOTOR_3, GPIO_MODE_OUTPUT);
    gpio_reset_pin(PINO_MOTOR_4); gpio_set_direction(PINO_MOTOR_4, GPIO_MODE_OUTPUT);
    printf("[MOTOR TORRE] Inicializado | Velocidade: %d RPM\n", RPM_ALVO);
}

void iniciar_sensor_angulo(void){
    // Configura o I2C_0 para o Sensor 1 (Torre)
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

    // Configura o I2C_1 para o Sensor 2 (Biruta)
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

    printf("[SENSORES] Dois sensores MT6701 (I2C_0 e I2C_1) iniciados!\n");
}

// Função privada que lê o dado bruto do sensor
static float leitura_raw_i2c(i2c_port_t porta_i2c) {
    uint8_t dados_recebidos[2];
    uint8_t registrador_alvo = REGISTRADOR_ANGULO;
    
    esp_err_t erro = i2c_master_write_read_device(
        porta_i2c, MT6701_ENDERECO, &registrador_alvo, 1, 
        dados_recebidos, 2, pdMS_TO_TICKS(I2C_TIMEOUT_MS)
    );

    if (erro != ESP_OK) { 
        printf("[ERRO I2C] Falha ao ler sensor na porta %d!\n", porta_i2c);
        return -1.0; 
    }

    uint16_t raw_angle = (dados_recebidos[0] << 6) | (dados_recebidos[1] >> 2);
    return (raw_angle * 360.0) / 16384.0;
}

// --- FUNÇÕES PÚBLICAS DE LEITURA (COM APLICAÇÃO DE CALIBRAÇÃO) ---

float obter_angulo_torre_atual(void) { 
    float bruto = leitura_raw_i2c(I2C_NUM_0);
    if (bruto < 0) return -1.0; // Tratamento de erro

    float corrigido = bruto - offset_torre;
    if (corrigido < 0.0) corrigido += 360.0;
    return corrigido;
}

float obter_angulo_biruta_atual(void) {
    float bruto = leitura_raw_i2c(I2C_NUM_1);
    if (bruto < 0) return -1.0; // Tratamento de erro

    float corrigido = bruto - offset_biruta;
    if (corrigido < 0.0) corrigido += 360.0;
    return corrigido;
}

// --- FUNÇÃO PARA CALIBRAR O ZERO VIA MQTT ---
void calibrar_sensores(void) {
    float bruto_torre = leitura_raw_i2c(I2C_NUM_0);
    float bruto_biruta = leitura_raw_i2c(I2C_NUM_1);

    if (bruto_torre >= 0 && bruto_biruta >= 0) {
        offset_torre = bruto_torre;
        offset_biruta = bruto_biruta;
        printf("[CALIBRACAO] Novos Zeros! Torre: %.2f | Biruta: %.2f\n", offset_torre, offset_biruta);
    } else {
        printf("[CALIBRACAO] Erro: Nao foi possivel ler os sensores para calibrar.\n");
    }
}

// -------------------------------------------------------------

bool controle_alinhamento(float *angulo_torre, float *angulo_biruta) {
    *angulo_torre = obter_angulo_torre_atual();
    *angulo_biruta = obter_angulo_biruta_atual();

    if (*angulo_torre < 0 || *angulo_biruta < 0) return false; 
    
    float val_torre = *angulo_torre;
    float val_biruta = *angulo_biruta;
    float diferenca = val_biruta - val_torre;

    if (diferenca > 180.0) diferenca -= 360.0;
    else if (diferenca < -180.0) diferenca += 360.0;

    theta_relativo = diferenca;
    bool modo_invertido = false; 

    if (diferenca > 135.0) {  
        diferenca = diferenca - 180.0;
        modo_invertido = true; 
    } else if (diferenca < -135.0) {
        diferenca = diferenca + 180.0;
        modo_invertido = true; 
    }

    if (diferenca > -30.0 && diferenca < 30.0) {
        return modo_invertido; 
    }

    int diferenca_graus = (int)diferenca;
    int passos_a_dar = (diferenca_graus * PASSOS_POR_VOLTA) / 360;
    
    int direcao = (passos_a_dar > 0) ? 1 : -1;
    if (passos_a_dar < 0) passos_a_dar = -passos_a_dar; 

    const char* str_direcao = (direcao == 1) ? "Horario" : "Anti-horario";
    printf("[AUTO-TORRE] Movendo: %s | Passos: %d (Invertido: %s)\n", str_direcao, passos_a_dar, modo_invertido ? "SIM" : "NAO");

    for(int i = 0; i < passos_a_dar; i++) {
        if (direcao == 1) etapa_motor = (etapa_motor + 1) % 4;
        else etapa_motor = (etapa_motor - 1 + 4) % 4;

        gpio_set_level(PINO_MOTOR_1, sequencia[etapa_motor][0]);
        gpio_set_level(PINO_MOTOR_2, sequencia[etapa_motor][1]);
        gpio_set_level(PINO_MOTOR_3, sequencia[etapa_motor][2]);
        gpio_set_level(PINO_MOTOR_4, sequencia[etapa_motor][3]);
        esp_rom_delay_us(DELAY_PASSOS_US);
    }
    
    gpio_set_level(PINO_MOTOR_1, 0); gpio_set_level(PINO_MOTOR_2, 0);
    gpio_set_level(PINO_MOTOR_3, 0); gpio_set_level(PINO_MOTOR_4, 0);

    return modo_invertido;
}

float obter_theta_relativo(void) { return theta_relativo; }

void mover_torre_manual(float angulo_alvo) {
    angulo_torre_atual = obter_angulo_torre_atual();
    if (angulo_torre_atual < 0) return; 

    float diferenca = angulo_alvo - angulo_torre_atual;

    if (diferenca > 180.0) diferenca -= 360.0;
    else if (diferenca < -180.0) diferenca += 360.0;

    if (fabs(diferenca) < 2.0) { 
        printf("[MANUAL-TORRE] Ja esta no angulo alvo (%.2f)\n", angulo_alvo);
        return; 
    }

    int diferenca_graus = (int)diferenca;
    int passos_a_dar = (diferenca_graus * PASSOS_POR_VOLTA) / 360;
    
    int direcao = (passos_a_dar > 0) ? 1 : -1;
    if (passos_a_dar < 0) passos_a_dar = -passos_a_dar; 

    const char* str_direcao = (direcao == 1) ? "Horario" : "Anti-horario";
    printf("[MANUAL-TORRE] Direcao: %s | De %.2f para %.2f | Passos: %d\n", str_direcao, angulo_torre_atual, angulo_alvo, passos_a_dar);

    for(int i = 0; i < passos_a_dar; i++) {
        if (direcao == 1) etapa_motor = (etapa_motor + 1) % 4;
        else etapa_motor = (etapa_motor - 1 + 4) % 4;

        gpio_set_level(PINO_MOTOR_1, sequencia[etapa_motor][0]);
        gpio_set_level(PINO_MOTOR_2, sequencia[etapa_motor][1]);
        gpio_set_level(PINO_MOTOR_3, sequencia[etapa_motor][2]);
        gpio_set_level(PINO_MOTOR_4, sequencia[etapa_motor][3]);
        
        esp_rom_delay_us(DELAY_PASSOS_US);
    }
    
    gpio_set_level(PINO_MOTOR_1, 0); gpio_set_level(PINO_MOTOR_2, 0);
    gpio_set_level(PINO_MOTOR_3, 0); gpio_set_level(PINO_MOTOR_4, 0);
}