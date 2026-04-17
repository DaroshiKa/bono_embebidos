#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_timer.h"
#include "esp_adc/adc_oneshot.h"

#define PWM_GPIO        25
#define ADC_CHANNEL     ADC_CHANNEL_6

#define DIG1 5
#define DIG2 17
#define DIG3 16

#define A 32
#define B 33
#define C 26
#define D 27
#define E 14
#define F 12
#define G 13

#define LED_RED 2
#define LED_GREEN 4

#define BTN_LEFT 18
#define BTN_RIGHT 19

#define DIR_LEFT 22
#define DIR_RIGHT 23

#define DEBOUNCE_TIME_US 200000

// twt

static volatile int direccion = 0;
static volatile int estado = 0;

static volatile int flag_left = 0;
static volatile int flag_right = 0;

static volatile int64_t last_left = 0;
static volatile int64_t last_right = 0;

static int display_val[3] = {0,0,0};

adc_oneshot_unit_handle_t adc_handle;

// -w-

const uint8_t tabla[10] = {
    0b00111111,0b00000110,0b01011011,0b01001111,0b01100110,
    0b01101101,0b01111101,0b00000111,0b01111111,0b01101111
};

void set_segments(uint8_t val){
    gpio_set_level(A, !((val>>0)&1));
    gpio_set_level(B, !((val>>1)&1));
    gpio_set_level(C, !((val>>2)&1));
    gpio_set_level(D, !((val>>3)&1));
    gpio_set_level(E, !((val>>4)&1));
    gpio_set_level(F, !((val>>5)&1));
    gpio_set_level(G, !((val>>6)&1));
}

void update_display(){
    int digs[3] = {DIG1, DIG2, DIG3};

    for(int i=0;i<3;i++){
        gpio_set_level(DIG1,1);
        gpio_set_level(DIG2,1);
        gpio_set_level(DIG3,1);

        set_segments(tabla[display_val[i]]);
        gpio_set_level(digs[i],0);

        vTaskDelay(pdMS_TO_TICKS(3));
    }
}

// :p

void IRAM_ATTR isr_left(void* arg){
    int64_t now = esp_timer_get_time();

    if((now - last_left) > DEBOUNCE_TIME_US){
        if(gpio_get_level(BTN_LEFT) == 0){
            flag_left = 1;
            last_left = now;
        }
    }
}

void IRAM_ATTR isr_right(void* arg){
    int64_t now = esp_timer_get_time();

    if((now - last_right) > DEBOUNCE_TIME_US){
        if(gpio_get_level(BTN_RIGHT) == 0){
            flag_right = 1;
            last_right = now;
        }
    }
}

// :3c
void pwm_init(){
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_12_BIT,
        .freq_hz = 5000
    };
    ledc_timer_config(&timer);

    ledc_channel_config_t ch = {
        .gpio_num = PWM_GPIO,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0
    };
    ledc_channel_config(&ch);
}

void set_motor_power(int adc_value){

    int duty;
    if(adc_value < 50){
        duty = 0;
    }else{
        duty = adc_value;
    }

    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);

    // porcentaje para display
    int porcentaje = (adc_value * 100) / 4095;

    display_val[0] = porcentaje / 100;
    display_val[1] = (porcentaje / 10) % 10;
    display_val[2] = porcentaje % 10;
}

// :o

void safe_change_direction(int nueva_dir){

    // APpp
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);

    vTaskDelay(pdMS_TO_TICKS(300));

    // Dirrec
    if(nueva_dir == 1){
        gpio_set_level(LED_RED,1);
        gpio_set_level(LED_GREEN,0);
        gpio_set_level(DIR_LEFT,1);
        gpio_set_level(DIR_RIGHT,0);
        estado = 1;
    }else{
        gpio_set_level(LED_RED,0);
        gpio_set_level(LED_GREEN,1);
        gpio_set_level(DIR_LEFT,0);
        gpio_set_level(DIR_RIGHT,1);
        estado = 0;
    }

    //aashdjsd
    vTaskDelay(pdMS_TO_TICKS(300));
}

// iziqderch

void update_direction(){

    if(flag_left){
        direccion = 1;
        flag_left = 0;
    }

    if(flag_right){
        direccion = 2;
        flag_right = 0;
    }

    if(direccion == 1 && estado == 0){
        safe_change_direction(1);
        direccion = 0;
    }

    else if(direccion == 2 && estado == 1){
        safe_change_direction(2);
        direccion = 0;
    }
}

//3:

void gpio_init_all(){

    gpio_config_t out = {
        .pin_bit_mask =
        (1ULL<<A)|(1ULL<<B)|(1ULL<<C)|(1ULL<<D)|
        (1ULL<<E)|(1ULL<<F)|(1ULL<<G)|
        (1ULL<<DIG1)|(1ULL<<DIG2)|(1ULL<<DIG3)|
        (1ULL<<LED_RED)|(1ULL<<LED_GREEN)|
        (1ULL<<DIR_LEFT)|(1ULL<<DIR_RIGHT),
        .mode = GPIO_MODE_OUTPUT
    };
    gpio_config(&out);

    gpio_config_t in = {
        .pin_bit_mask = (1ULL<<BTN_LEFT)|(1ULL<<BTN_RIGHT),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_NEGEDGE
    };
    gpio_config(&in);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(BTN_LEFT, isr_left, NULL);
    gpio_isr_handler_add(BTN_RIGHT, isr_right, NULL);
}

void adc_init(){
    adc_oneshot_unit_init_cfg_t cfg = {.unit_id = ADC_UNIT_1};
    adc_oneshot_new_unit(&cfg, &adc_handle);

    adc_oneshot_chan_cfg_t ch = {
        .atten = ADC_ATTEN_DB_12
    };
    adc_oneshot_config_channel(adc_handle, ADC_CHANNEL, &ch);
}

// :D

void app_main(){

    gpio_init_all();
    adc_init();
    pwm_init();

    int adc_raw;

    while(1){

        adc_oneshot_read(adc_handle, ADC_CHANNEL, &adc_raw);

        set_motor_power(adc_raw);
        update_direction();
        update_display();
    }
}