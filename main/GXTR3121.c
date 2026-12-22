#include <stdio.h>
#include <math.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "i2c_lucky.h"
#include "GXTR3121.h"

#define GXTR3121_I2C_ADDR         0x4D  // 0x4C GXTR3121  0x4D 是TMP432B  // 0x98 >> 1
static const char *TAG = "GXTR3121";

static i2c_master_dev_handle_t gxtr3121_dev_handle;

esp_err_t GXTR3121_init() {
    if (i2c_lucky_add_device(GXTR3121_I2C_ADDR, &gxtr3121_dev_handle) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add GXTR3121 device");
        return ESP_FAIL;
    }

    // 设置寄存器 0x09 = 0x04，启动芯片
    ESP_ERROR_CHECK(i2c_lucky_register_write_byte(gxtr3121_dev_handle, 0x09, 0x04));
    vTaskDelay(pdMS_TO_TICKS(10));

    // uint8_t data;
    // ESP_ERROR_CHECK(i2c_lucky_register_read(gxtr3121_dev_handle, 0x09, &data, 1));
    // if (data != 0x04) {
    //     ESP_LOGE(TAG, "GXTR3121 init failed, status: 0x%02X", data);
    //     return ESP_FAIL;
    // }

    return ESP_OK;
}

esp_err_t GXTR3121_shutdown() {
    // 写入寄存器 0x09，设置 Shutdown 位（bit 6）为 1
    ESP_ERROR_CHECK(i2c_lucky_register_write_byte(gxtr3121_dev_handle, 0x09, 0x40));
    vTaskDelay(pdMS_TO_TICKS(10));

    // 读取确认是否成功写入
    uint8_t status = 0;
    ESP_ERROR_CHECK(i2c_lucky_register_read(gxtr3121_dev_handle, 0x09, &status, 1));

    // 检查 bit6 是否为 1
    if ((status & 0x40) != 0x40) {
        ESP_LOGE(TAG, "GXTR3121 shutdown failed, status: 0x%02X", status);
        return ESP_FAIL;
    }

    return ESP_OK;
}

float GXTR3121_temp_local(void) {
    uint8_t msb = 0, lsb = 0;
    uint16_t raw = 0;

    if (i2c_lucky_register_read(gxtr3121_dev_handle, 0x00, &msb, 1) != ESP_OK ||
        i2c_lucky_register_read(gxtr3121_dev_handle, 0x29, &lsb, 1) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read local temperature registers");
        return 0;
    }

    raw = ((uint16_t)msb << 8) | lsb;
    float temp = raw * 0.00390625f - 64.0f;
    ESP_LOGI(TAG, "GXTR3121 Local Temp: %.2f", temp);
    return temp;
}

float GXTR3121_temp_remote1(void) {
    uint8_t msb = 0, lsb = 0;
    uint16_t raw = 0;

    if (i2c_lucky_register_read(gxtr3121_dev_handle, 0x01, &msb, 1) != ESP_OK ||
        i2c_lucky_register_read(gxtr3121_dev_handle, 0x10, &lsb, 1) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read Remote1 temperature registers");
        return 0;
    }

    raw = ((uint16_t)msb << 8) | lsb;
    float temp = raw * 0.00390625f - 64.0f;
    ESP_LOGI(TAG, "GXTR3121 Remote1 Temp: %.2f", temp);
    return temp;
}

float GXTR3121_temp_remote2(void) {
    uint8_t msb = 0, lsb = 0;
    uint16_t raw = 0;

    if (i2c_lucky_register_read(gxtr3121_dev_handle, 0x23, &msb, 1) != ESP_OK ||
        i2c_lucky_register_read(gxtr3121_dev_handle, 0x24, &lsb, 1) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read Remote2 temperature registers");
        return 0;
    }

    raw = ((uint16_t)msb << 8) | lsb;
    float temp = raw * 0.00390625f - 64.0f;
    ESP_LOGI(TAG, "GXTR3121 Remote2 Temp: %.2f", temp);
    return temp;
}
