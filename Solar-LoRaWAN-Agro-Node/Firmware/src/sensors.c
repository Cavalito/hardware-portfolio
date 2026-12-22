#include "sensors.h"
#include <string.h>
#include "board.h"
#include "hw.h"
#include "cn_proto.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"
#include "driver/uart.h"
#include "esp_log.h"

static const char *TAG = "sensors";

/* ---------------- I2C / SHT40 ---------------- */
static i2c_master_bus_handle_t i2c_bus(void)
{
    static i2c_master_bus_handle_t bus;
    if (!bus) {
        i2c_master_bus_config_t cfg = {
            .i2c_port = I2C_NUM_0,
            .sda_io_num = PIN_I2C_SDA,
            .scl_io_num = PIN_I2C_SCL,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .flags.enable_internal_pullup = false, /* 4k7 externos */
        };
        if (i2c_new_master_bus(&cfg, &bus) != ESP_OK) bus = NULL;
    }
    return bus;
}

bool sht40_read(int16_t *t_c100, uint16_t *rh_c100)
{
    i2c_master_bus_handle_t bus = i2c_bus();
    if (!bus) return false;
    i2c_device_config_t dc = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = SHT40_ADDR, .scl_speed_hz = 100000};
    i2c_master_dev_handle_t dev;
    if (i2c_master_bus_add_device(bus, &dc, &dev) != ESP_OK) return false;
    bool ok = false;
    for (int attempt = 0; attempt < 3 && !ok; attempt++) {
        uint8_t cmd = 0xFD; /* medida de alta precisao, sem aquecedor */
        uint8_t raw[6];
        if (i2c_master_transmit(dev, &cmd, 1, 50) != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
        if (i2c_master_receive(dev, raw, sizeof(raw), 50) == ESP_OK) ok = cn_sht_convert(raw, t_c100, rh_c100);
    }
    i2c_master_bus_rm_device(dev);
    if (!ok) ESP_LOGW(TAG, "SHT40 sem resposta");
    return ok;
}

int i2c_scan(uint8_t *found, int max)
{
    i2c_master_bus_handle_t bus = i2c_bus();
    int n = 0;
    if (!bus) return 0;
    for (uint8_t a = 0x08; a < 0x78 && n < max; a++)
        if (i2c_master_probe(bus, a, 20) == ESP_OK) found[n++] = a;
    return n;
}

/* ---------------- Modbus RTU ---------------- */
#define MB_UART UART_NUM_1

bool modbus_read(uint32_t baud, uint8_t addr, uint16_t start, uint8_t count, uint16_t *regs)
{
    if (count < 1 || count > 8) return false;
    uart_config_t uc = {
        .baud_rate = (int)baud,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    if (uart_driver_install(MB_UART, 256, 0, 0, NULL, 0) != ESP_OK) return false;
    uart_param_config(MB_UART, &uc);
    /* DE no pino RTS em modo half-duplex: o driver liga o transmissor so durante o envio */
    uart_set_pin(MB_UART, PIN_RS485_TX, PIN_RS485_RX, PIN_RS485_DE, UART_PIN_NO_CHANGE);
    uart_set_mode(MB_UART, UART_MODE_RS485_HALF_DUPLEX);
    uart_set_rx_timeout(MB_UART, 3);

    uint8_t req[8], rx[32];
    cn_modbus_build_read(addr, start, count, req);
    size_t need = cn_modbus_resp_len(count);
    /* tempo da resposta: bytes*10 bits/baud + atraso da sonda (folgado) */
    int timeout_ms = (int)(need * 10 * 1000 / baud) + 300;
    bool ok = false;
    for (int attempt = 0; attempt < 3 && !ok; attempt++) {
        uart_flush_input(MB_UART);
        uart_write_bytes(MB_UART, req, sizeof(req));
        uart_wait_tx_done(MB_UART, pdMS_TO_TICKS(100));
        size_t got = 0;
        TickType_t t_end = xTaskGetTickCount() + pdMS_TO_TICKS(timeout_ms);
        while (got < sizeof(rx) && xTaskGetTickCount() < t_end) {
            int r = uart_read_bytes(MB_UART, rx + got, sizeof(rx) - got, pdMS_TO_TICKS(20));
            if (r > 0) got += (size_t)r;
            else if (got >= need) break;
        }
        int res = cn_modbus_parse_read(rx, got, addr, count, regs);
        ok = res == 0;
        if (!ok) {
            ESP_LOGW(TAG, "Modbus tentativa %d: %d bytes, erro %d", attempt + 1, (int)got, res);
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
    uart_driver_delete(MB_UART);
    hw_rs485_hiz();
    return ok;
}
