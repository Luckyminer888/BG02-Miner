#include <stdio.h>

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "global_state.h"
#include "screen.h"

static const char * TAG = "coin_price";

#define TASK_DELAY_MS 11000
static char s_price_buf[512];
static size_t s_price_len = 0;

static char s_btc_price[100] = "00.00";
static char s_btc_percent_change[100] = "0";

static esp_err_t http_client_event_handler(esp_http_client_event_t * evt)
{
    if (evt->event_id == HTTP_EVENT_ON_DATA && evt->data_len > 0) {
        if (s_price_len + evt->data_len < sizeof(s_price_buf)) {
            memcpy(s_price_buf + s_price_len, evt->data, evt->data_len);
            s_price_len += evt->data_len;
        }
    }
    if (evt->event_id == HTTP_EVENT_ON_FINISH) {
        if (s_price_len < sizeof(s_price_buf)) {
            s_price_buf[s_price_len] = '\0';
        }
    }
    return ESP_OK;
}

/**
 * {"code":0,"data":{"c":2.82,"p":90133.99},"msg":""}
 * @param json
 * @return ESP_OK or ESP_FAIL
 */
static esp_err_t parse_price(char * response)
{
    // ESP_LOGI(TAG, "Received JSON: %s", response);

    cJSON * root = cJSON_Parse(response);
    if (root == NULL) {
        ESP_LOGI(TAG, "Failed to parse JSON");
        return ESP_OK;
    }

    cJSON * data = cJSON_GetObjectItem(root, "data");
    if (data == NULL) {
        ESP_LOGI(TAG, "No data object found");
        cJSON_Delete(root);
        return ESP_OK;
    }

    cJSON * price_js = cJSON_GetObjectItem(data, "p");
    cJSON * percent_js = cJSON_GetObjectItem(data, "c");
    if (price_js && percent_js) {
        snprintf(s_btc_price, sizeof(s_btc_price), "%.2f", price_js->valuedouble);
        snprintf(s_btc_percent_change, sizeof(s_btc_percent_change), "%.2f", percent_js->valuedouble);

        g_btc_price = price_js->valuedouble;
        // ESP_LOGI(TAG, "Parsed BTC price: %.2f", g_btc_price);
        g_btc_price_change = percent_js->valuedouble;

    } else {
        ESP_LOGI(TAG, "Missing cp or r in t object");
    }

    cJSON_Delete(root); // 清理 JSON 对象
    return ESP_OK;
}

/** 发起http请求，获取价格数据
 * @param 无
 * @return ESP_OK or ESP_FAIL
 */
static void price_http_request(void)
{
    memset(s_price_buf, 0, sizeof(s_price_buf));
    s_price_len = 0;

    // 定义http配置结构体
    esp_http_client_config_t config = {
        .url = "http://apim.magicminer.cc/v1/base/getBtcPrice",
        .event_handler = http_client_event_handler,
        .timeout_ms = 3000,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client)
        return;

    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) {
        parse_price(s_price_buf);
    } else {
        ESP_LOGW(TAG, "HTTP failed: %s", esp_err_to_name(err));
    }

    esp_http_client_cleanup(client);
}

void page_main(void * pvParameters)
{
    ESP_LOGI(TAG, "Start coin price task");
    vTaskDelay(pdMS_TO_TICKS(2000));

    while (1) {
        price_http_request();
        vTaskDelay(pdMS_TO_TICKS(TASK_DELAY_MS));
    }
}
