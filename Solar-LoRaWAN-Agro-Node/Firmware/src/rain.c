#include "rain.h"
#include "board.h"
#include "esp_attr.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "esp_idf_version.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "rain";
#define DEBOUNCE_US 80000 /* bascula fecha ~100 ms; ignora repiques */

static RTC_DATA_ATTR uint32_t s_total;
static RTC_DATA_ATTR uint32_t s_at_last_tx;
static int64_t s_last_edge_us;

static void IRAM_ATTR rain_isr(void *arg)
{
    int64_t now = esp_timer_get_time();
    if (now - s_last_edge_us > DEBOUNCE_US) s_total++;
    s_last_edge_us = now;
}

void rain_init(bool woke_by_rain)
{
    if (woke_by_rain) {
        s_total++;
        s_last_edge_us = esp_timer_get_time();
    }
    gpio_set_intr_type(PIN_RAIN, GPIO_INTR_NEGEDGE);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(PIN_RAIN, rain_isr, NULL);
}

uint32_t rain_total(void) { return s_total; }

uint32_t rain_take_interval(bool commit)
{
    uint32_t t = s_total;
    uint32_t d = t - s_at_last_tx;
    if (commit) s_at_last_tx = t;
    return d;
}

bool rain_arm_wakeup(void)
{
    /* espera o contato abrir (bascula parada no meio fica fechada ate 0,5 s) */
    for (int i = 0; i < 40 && gpio_get_level(PIN_RAIN) == 0; i++) vTaskDelay(pdMS_TO_TICKS(50));
    gpio_isr_handler_remove(PIN_RAIN);
    if (gpio_get_level(PIN_RAIN) == 0) {
        ESP_LOGW(TAG, "contato preso em 0: wake por chuva desligado ate o proximo ciclo");
        return false;
    }
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 0, 0)
    esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown(1ULL << PIN_RAIN, ESP_GPIO_WAKEUP_GPIO_LOW);
#else
    esp_deep_sleep_enable_gpio_wakeup(1ULL << PIN_RAIN, ESP_GPIO_WAKEUP_GPIO_LOW);
#endif
    return true;
}
