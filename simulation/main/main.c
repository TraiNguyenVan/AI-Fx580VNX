#include "demo.h"
#include "protocol.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_err.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <stdio.h>
#include <string.h>

enum {
    KP_INT = 5, KP_RST = 6, ON_RESET = 7, KP_SDA = 8, KP_SCL = 9,
    EPD_CS = 10, EPD_DIN = 11, EPD_CLK = 12, EPD_DC = 13, EPD_RST = 14, EPD_BUSY = 21,
    IO_TIMEOUT_MS = 50, BUSY_TIMEOUT_MS = 500,
};

static i2c_master_dev_handle_t keypad;
static spi_device_handle_t panel;

static bool key_read(uint8_t reg, uint8_t *value)
{
    return i2c_master_transmit_receive(keypad, &reg, 1, value, 1, IO_TIMEOUT_MS) == ESP_OK;
}

static bool key_write(uint8_t reg, uint8_t value)
{
    uint8_t bytes[] = {reg, value};
    return i2c_master_transmit(keypad, bytes, sizeof(bytes), IO_TIMEOUT_MS) == ESP_OK;
}

static bool panel_tx(bool data, const uint8_t *bytes, size_t size)
{
    spi_transaction_t tx = {.length = size * 8};
    if (size <= sizeof(tx.tx_data)) {
        tx.flags = SPI_TRANS_USE_TXDATA;
        memcpy(tx.tx_data, bytes, size);
    } else {
        tx.tx_buffer = bytes;
    }
    gpio_set_level(EPD_DC, data);
    return spi_device_polling_transmit(panel, &tx) == ESP_OK;
}

static void pulse_reset(gpio_num_t pin)
{
    gpio_set_level(pin, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(pin, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
}

static void panel_reset(void)
{
    pulse_reset(EPD_RST);
}

static bool panel_wait(void)
{
    TickType_t start = xTaskGetTickCount();
    while (gpio_get_level(EPD_BUSY)) {
        if (xTaskGetTickCount() - start >= pdMS_TO_TICKS(BUSY_TIMEOUT_MS)) {
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    return true;
}

static void print_event(const char *event, const char *label, unsigned code)
{
    if (code) {
        printf("%s %s [%u]\n", event, label, code);
    } else if (label) {
        printf("%s %s\n", event, label);
    } else {
        puts(event);
    }
    fflush(stdout);
}

static void setup(void)
{
    ESP_ERROR_CHECK(gpio_config(&(gpio_config_t){
        .pin_bit_mask = (1ULL << KP_RST) | (1ULL << EPD_DC) | (1ULL << EPD_RST),
        .mode = GPIO_MODE_OUTPUT,
    }));
    ESP_ERROR_CHECK(gpio_config(&(gpio_config_t){
        .pin_bit_mask = (1ULL << KP_INT) | (1ULL << ON_RESET),
        .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE,
    }));
    ESP_ERROR_CHECK(gpio_config(&(gpio_config_t){
        .pin_bit_mask = 1ULL << EPD_BUSY, .mode = GPIO_MODE_INPUT,
    }));
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&(i2c_master_bus_config_t){
        .i2c_port = I2C_NUM_0, .sda_io_num = KP_SDA, .scl_io_num = KP_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    }, &bus));
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &(i2c_device_config_t){
        .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = TCA_ADDRESS,
        .scl_speed_hz = 100000,
    }, &keypad));
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &(spi_bus_config_t){
        .mosi_io_num = EPD_DIN, .miso_io_num = -1, .sclk_io_num = EPD_CLK,
        .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = EPD_BYTES,
        .data4_io_num = -1, .data5_io_num = -1, .data6_io_num = -1, .data7_io_num = -1,
    }, SPI_DMA_CH_AUTO));
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &(spi_device_interface_config_t){
        .mode = 0, .clock_speed_hz = 1000000, .spics_io_num = EPD_CS, .queue_size = 1,
    }, &panel));
    pulse_reset(KP_RST);
}

void app_main(void)
{
    static const demo_io_t io = {
        .key_read = key_read, .key_write = key_write,
        .panel_tx = panel_tx, .panel_reset = panel_reset, .panel_wait = panel_wait,
        .log = print_event,
    };
    demo_t demo = {.io = &io};
    setup();
    while (!demo_init_keypad(&demo)) {
        puts("KEYPAD I2C ERROR during setup");
        vTaskDelay(pdMS_TO_TICKS(250));
    }
    demo_show(&demo, "Ready");
    for (;;) {
        if (!gpio_get_level(ON_RESET)) {
            while (!gpio_get_level(ON_RESET)) {
                vTaskDelay(pdMS_TO_TICKS(2));
            }
            esp_restart();
        }
        if (!gpio_get_level(KP_INT) && !demo_read_keys(&demo)) {
            puts("KEYPAD I2C ERROR reading events");
            vTaskDelay(pdMS_TO_TICKS(100));
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}
