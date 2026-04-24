#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "controle_motor.h"

#define PINO_DIR 26
#define PINO_STEP 27


#define PINO_DIR_2  32
#define PINO_STEP_2 33

#define PASSOS_POR_VOLTA 200
#define DELAY_PASSOS_US 2000

static int angulo_atual=0;

void iniciar_controle_motor(void){
    gpio_reset_pin(PINO_DIR);
    gpio_set_direction(PINO_DIR,GPIO_MODE_OUTPUT);

    gpio_reset_pin(PINO_STEP);
    gpio_set_direction(PINO_STEP,GPIO_MODE_OUTPUT);

    angulo_atual=0;
    printf("motor de passo inicializado");
}


void definir_angulo_motor(int angulo_alvo,int angulo_atual){
if (angulo_alvo == angulo_atual){
    return;
}
int diferenca_graus=angulo_alvo - angulo_atual;

if (diferenca_graus>0){
    gpio_set_level(PINO_DIR,1);
}else{
    gpio_set_level(PINO_DIR,0);
    diferenca_graus = -diferenca_graus;
}

int passos = (diferenca_graus*PASSOS_POR_VOLTA)/ 360;

for(int i =0; i< passos; i++){

    gpio_set_level(PINO_STEP,1);
    esp_rom_delay_us(DELAY_PASSOS_US);

    gpio_set_level(PINO_STEP,0);
    esp_rom_delay_us(DELAY_PASSOS_US);

}
    

printf("Torre alinhou com o vento");


}



