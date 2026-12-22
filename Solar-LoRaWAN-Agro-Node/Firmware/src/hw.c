#include "hw.h"
#include "board.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"

static const char *TAG = "hw";
static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t s_cali;
static bool s_cali_ok;
static bool s_led;

static void out_pin(gpio_num_t p, int level)
{
    gpio_hold_dis(p);
    gpio_reset_pin(p);
    gpio_set_level(p, level);
    gpio_set_direction(p, GPIO_MODE_OUTPUT);
    gpio_set_level(p, level);
}

static void in_pin(gpio_num_t p, gpio_pull_mode_t pull)
{
    gpio_hold_dis(p);
    gpio_reset_pin(p);
    gpio_set_direction(p, GPIO_MODE_INPUT);
    gpio_set_pull_mode(p, pull);
}

void hw_init(void)
{
    out_pin(PIN_SENS_EN_N, 1); /* 3V3_SENS desligado */
    out_pin(PIN_BOOST_EN, 0);  /* 12 V desligado */
    hw_rs485_hiz();
    in_pin(PIN_RAIN, GPIO_FLOATING); /* pull-up externo 10k */
    in_pin(PIN_LED_BTN, GPIO_FLOATING);

    adc_oneshot_unit_init_cfg_t ucfg = {.unit_id = ADC_UNIT_1};
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&ucfg, &s_adc));
    adc_oneshot_chan_cfg_t ccfg = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc, ADC_CHANNEL_0, &ccfg));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc, ADC_CHANNEL_1, &ccfg));
    adc_cali_curve_fitting_config_t cal = {
        .unit_id = ADC_UNIT_1, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
    s_cali_ok = adc_cali_create_scheme_curve_fitting(&cal, &s_cali) == ESP_OK;
    if (!s_cali_ok) ESP_LOGW(TAG, "ADC sem calibracao de fabrica (eFuse)");
}

void hw_sens_power(bool on) { gpio_set_level(PIN_SENS_EN_N, on ? 0 : 1); }
void hw_boost_power(bool on) { gpio_set_level(PIN_BOOST_EN, on ? 1 : 0); }

void hw_rs485_hiz(void)
{
    /* sem pull: com o SP3485 desligado, qualquer pull-up alimentaria o chip pelos pinos */
    in_pin(PIN_RS485_RX, GPIO_FLOATING);
    in_pin(PIN_RS485_TX, GPIO_FLOATING);
    in_pin(PIN_RS485_DE, GPIO_FLOATING);
}

void hw_prepare_sleep(void)
{
    hw_rs485_hiz();
    hw_boost_power(false);
    hw_sens_power(false);
    hw_led(false);
    /* segura os niveis de desligado durante o deep-sleep (os pull-ups externos tambem garantem) */
    gpio_hold_en(PIN_SENS_EN_N);
    gpio_hold_en(PIN_BOOST_EN);
}

void hw_led(bool on)
{
    s_led = on;
    if (on) {
        gpio_set_direction(PIN_LED_BTN, GPIO_MODE_OUTPUT);
        gpio_set_level(PIN_LED_BTN, 0);
    } else {
        gpio_set_direction(PIN_LED_BTN, GPIO_MODE_INPUT); /* R12 puxa para 1: LED apagado */
    }
}

void hw_led_blink(int times, int on_ms, int off_ms)
{
    for (int i = 0; i < times; i++) {
        hw_led(true);
        vTaskDelay(pdMS_TO_TICKS(on_ms));
        hw_led(false);
        vTaskDelay(pdMS_TO_TICKS(off_ms));
    }
}

bool hw_button_pressed(void)
{
    bool was = s_led;
    gpio_set_direction(PIN_LED_BTN, GPIO_MODE_INPUT);
    esp_rom_delay_us(50);
    bool pressed = gpio_get_level(PIN_LED_BTN) == 0;
    if (was) hw_led(true);
    return pressed;
}

int hw_adc_mv(int channel, int samples)
{
    int64_t acc = 0;
    int ok = 0;
    for (int i = 0; i < samples; i++) {
        int raw;
        if (adc_oneshot_read(s_adc, (adc_channel_t)channel, &raw) != ESP_OK) continue;
        int mv = raw * 2500 / 4095; /* aproximacao sem calibracao */
        if (s_cali_ok) adc_cali_raw_to_voltage(s_cali, raw, &mv);
        acc += mv;
        ok++;
    }
    return ok ? (int)(acc / ok) : -1;
}

uint16_t hw_vbat_mv(void)
{
    int mv = hw_adc_mv(ADC_CHANNEL_0, 16);
    if (mv < 0) return 0;
    return (uint16_t)(mv * VBAT_DIVIDER_NUM / VBAT_DIVIDER_DEN);
}

uint16_t hw_soil_mv(void)
{
    int mv = hw_adc_mv(ADC_CHANNEL_1, 16);
    return mv < 0 ? 0 : (uint16_t)mv;
}

bool hw_rain_level(void) { return gpio_get_level(PIN_RAIN) == 0; }
