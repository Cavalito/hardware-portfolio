/* CampoNode v3 - firmware principal
 *
 * Funcionamento:
 *  - Ligou ou apertou RESET: abre a janela de configuracao (3 min, BLE + USB), mede e transmite na hora
 *    (faz o join e manda um uplink de status). Depois dorme.
 *  - Acordou pelo timer: mede, transmite e volta a dormir (alguns segundos acordado).
 *  - Acordou pelo pluviometro: conta a basculada e volta a dormir em ~50 ms, sem ligar radio.
 *  - BOOT (durante a janela): toque = mede e transmite agora; segurar 10 s = configuracao de fabrica.
 */
#include <string.h>
#include <sys/time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "esp_ota_ops.h"
#include "esp_attr.h"
#include "esp_idf_version.h"
#include "app.h"
#include "hw.h"
#include "rain.h"
#include "storage.h"
#include "rak3172.h"
#include "ble.h"
#include "console.h"

static const char *TAG = "main";
#define WINDOW_MS (3 * 60 * 1000)

static RTC_DATA_ATTR int64_t s_next_tx_s; /* proxima transmissao (relogio RTC, segundos) */

static int64_t now_s(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec;
}

static uint32_t interval_s(void)
{
    uint32_t s = (uint32_t)g_app.cfg.interval_min * 60u;
    if (g_app.last.crit_batt) s *= 4; /* bateria critica: economiza */
    return s;
}

static void go_to_sleep(void)
{
    int64_t wait = s_next_tx_s - now_s();
    if (wait < 5) wait = 5;
    ESP_LOGI(TAG, "dormindo %lld s", (long long)wait);
    if (g_app.cfg.rain_en) rain_arm_wakeup();
    hw_prepare_sleep();
    esp_sleep_enable_timer_wakeup((uint64_t)wait * 1000000ULL);
    esp_deep_sleep_start();
}

static void start_radio(void)
{
    g_app.rak_ok = rak_init();
    if (!g_app.rak_ok) return;
    rak_version(g_app.rak_version, sizeof(g_app.rak_version));
    rak_get_deveui(g_app.rak_deveui);
    app_apply_lora(false);
}

static void do_cycle(bool status_first)
{
    if (!g_app.rak_ok) start_radio();
    app_cycle(status_first);
    s_next_tx_s = now_s() + interval_s();
}

static void handle_button(void)
{
    static int held_ms;
    if (hw_button_pressed()) {
        held_ms += 100;
        if (held_ms == 10000) {
            ESP_LOGW(TAG, "BOOT segurado 10 s: configuracao de fabrica");
            hw_led_blink(10, 50, 50);
            storage_factory_reset();
            esp_restart();
        }
    } else {
        if (held_ms > 0 && held_ms < 2000) {
            ESP_LOGI(TAG, "BOOT: transmitir agora");
            g_app.request_send = true;
            app_extend_window(WINDOW_MS);
        }
        held_ms = 0;
    }
}

void app_main(void)
{
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 0, 0)
    uint32_t causes = esp_sleep_get_wakeup_causes();
#else
    uint32_t causes = 1u << esp_sleep_get_wakeup_cause();
#endif
    bool woke_rain = causes & (1u << ESP_SLEEP_WAKEUP_GPIO);
    bool woke_timer = causes & (1u << ESP_SLEEP_WAKEUP_TIMER);
    bool cold = !woke_rain && !woke_timer;

    hw_init();
    rain_init(woke_rain);

    /* caminho rapido: basculada no meio do intervalo, nem liga o resto */
    if (woke_rain && now_s() < s_next_tx_s) {
        storage_init();
        storage_load(&g_app.cfg);
        go_to_sleep();
    }

    ESP_ERROR_CHECK(storage_init());
    storage_load(&g_app.cfg);
    if (cn_is_zero(g_app.cfg.app_key, 16)) {
        /* primeira vez: gera uma AppKey unica para este no (ver com o comando 'keys') */
        esp_fill_random(g_app.cfg.app_key, 16);
        storage_save(&g_app.cfg);
        ESP_LOGW(TAG, "AppKey gerada; cadastre o no na rede (comando 'keys' ou pagina BLE)");
    }
    esp_ota_mark_app_valid_cancel_rollback();

    if (!cold) {
        do_cycle(false);
        if (g_app.request_reboot) esp_restart();
        go_to_sleep();
    }

    /* ---------- partida a frio: janela de configuracao ---------- */
    ESP_LOGI(TAG, "CampoNode fw %s - janela de configuracao aberta por %d s", CAMPONODE_FW_VERSION, WINDOW_MS / 1000);
    hw_led_blink(3, 100, 100);
    app_extend_window(WINDOW_MS);
    start_radio();
    console_start();
    ble_start(g_app.cfg.name);

    do_cycle(true); /* join + status + primeira medicao */

    int tick = 0;
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(100));
        tick++;
        handle_button();
        if (tick % 20 == 0) hw_led_blink(1, 15, 0); /* pisca a cada 2 s: janela aberta */

        if (g_app.request_reboot) {
            vTaskDelay(pdMS_TO_TICKS(500));
            esp_restart();
        }
        if (g_app.request_lora_cfg && g_app.rak_ok) app_apply_lora(false);
        if (g_app.request_measure) {
            g_app.request_measure = false;
            g_app.busy = true;
            cn_measure_t m;
            app_measure(&m);
            g_app.last = m;
            g_app.busy = false;
        }
        if (g_app.request_join) { /* comando 'join' ou chaves novas */
            if (!g_app.rak_ok) start_radio();
            if (g_app.rak_ok) {
                app_apply_lora(true);
                g_app.request_join = true;
                app_ensure_joined(30000);
            } else {
                g_app.request_join = false;
            }
        }
        if (g_app.request_send || now_s() >= s_next_tx_s) {
            g_app.request_send = false;
            do_cycle(false);
        }
        if (esp_timer_get_time() > g_app.window_until_us && !ble_connected() && !g_app.busy) {
            ESP_LOGI(TAG, "janela de configuracao encerrada");
            ble_stop();
            go_to_sleep();
        }
    }
}
