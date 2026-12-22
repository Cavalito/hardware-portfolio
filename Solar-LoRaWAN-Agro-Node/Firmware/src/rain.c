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
#define OPEN_MIN_MS 50 /* so conta outra basculada depois de o contato ficar aberto este tempo; ignora repiques */

static RTC_DATA_ATTR uint32_t s_total;
static RTC_DATA_ATTR uint32_t s_at_last_tx;
static volatile bool s_open;
static volatile uint32_t s_open_ms; /* instante em que o contato abriu */

static inline uint32_t IRAM_ATTR now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

/* chamada nas duas bordas */
static void IRAM_ATTR rain_isr(void *arg)
{
    bool open = gpio_get_level(PIN_RAIN) != 0;
    if (open == s_open) return;
    uint32_t now = now_ms();
    if (open) s_open_ms = now;
    else if (now - s_open_ms >= OPEN_MIN_MS) s_total++;
    s_open = open;
}

void rain_init(bool woke_by_rain)
{
    if (woke_by_rain) s_total++; /* a basculada que acordou o chip */
    s_open = gpio_get_level(PIN_RAIN) != 0;
    /* se acordou por chuva, o contato acabou de abrir; senao, ja estava aberto ha muito tempo */
    s_open_ms = now_ms() - (woke_by_rain ? 0 : OPEN_MIN_MS);
    gpio_set_intr_type(PIN_RAIN, GPIO_INTR_ANYEDGE);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(PIN_RAIN, rain_isr, NULL);
}

uint32_t rain_total(void) { return s_total; }

uint32_t rain_pending(void) { return s_total - s_at_last_tx; }

void rain_commit(uint32_t tips) { s_at_last_tx += tips; }

bool rain_arm_wakeup(void)
{
    /* espera o contato abrir e parar de repicar (bascula parada no meio fica fechada ate 0,5 s) */
    for (int i = 0; i < 200 && !(s_open && now_ms() - s_open_ms >= OPEN_MIN_MS); i++) vTaskDelay(pdMS_TO_TICKS(10));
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
