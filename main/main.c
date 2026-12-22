
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"

// #include "protocol_examples_common.h"
#include "main.h"

#include "asic_result_task.h"
#include "asic_task.h"
#include "create_jobs_task.h"
#include "esp_netif.h"
#include "system.h"
#include "http_server.h"
#include "nvs_config.h"
#include "serial.h"
#include "stratum_task.h"
#include "user_input_task.h"
#include "i2c_lucky.h"
#include "adc.h"
#include "nvs_device.h"
#include "self_test.h"
#include <string.h>
#include "esp_eth.h"
#include "esp_console.h"

#include "iperf_cmd.h"
#include "sdkconfig.h"
#include "driver/spi_master.h"
#include "connect_eth.h"
#include "global_state.h"

// 单一定义全局状态实例
static GlobalState GLOBAL_STATE = {
    .SYSTEM_MODULE = {
        .network_status = {0},
        .startup_done = false
    },
    .extranonce_str = NULL,
    .extranonce_2_len = 0,
    .abandon_work = 0,
    .version_mask = 0,
    .ASIC_initalized = false,
    .new_stratum_version_rolling_msg = false
};

GlobalState* get_global_state(void) {
    return &GLOBAL_STATE;
}

// 定义并初始化
double g_btc_price = 0.0;
double g_btc_price_change = 0.0;

static const char * TAG = "lucky";
static uint8_t network_retry_count = 0;

void app_main(void)
{
    
    ESP_LOGI(TAG, "Welcome to the lucky - hack the planet!");

    // Init I2C
    ESP_ERROR_CHECK(i2c_lucky_init());
    ESP_LOGI(TAG, "I2C initialized successfully");

    //wait for I2C to init
    vTaskDelay(100 / portTICK_PERIOD_MS);

    //Init ADC
    ADC_init();

    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    //initialize the ESP32 NVS
    if (NVSDevice_init() != ESP_OK){
        ESP_LOGE(TAG, "Failed to init NVS");
        return;
    }

    //parse the NVS config into GLOBAL_STATE
    if (NVSDevice_parse_config(&GLOBAL_STATE) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to parse NVS config");
        return;
    }

    SYSTEM_init_system(&GLOBAL_STATE);

    char * wifi_ssid = nvs_config_get_string(NVS_CONFIG_WIFI_SSID, WIFI_SSID);
    snprintf(GLOBAL_STATE.SYSTEM_MODULE.ssid, sizeof(GLOBAL_STATE.SYSTEM_MODULE.ssid), wifi_ssid);
    GLOBAL_STATE.SYSTEM_MODULE.ssid[sizeof(GLOBAL_STATE.SYSTEM_MODULE.ssid)-1] = 0;
    free(wifi_ssid);

    SYSTEM_init_peripherals(&GLOBAL_STATE);

    //start the API
    start_rest_server((void *) &GLOBAL_STATE);

    //should we run the self test?
    // if (should_test(&GLOBAL_STATE)) {
    //     self_test((void *) &GLOBAL_STATE);
    //     vTaskDelay(60 * 60 * 1000 / portTICK_PERIOD_MS);
    // 
    GLOBAL_STATE.SYSTEM_MODULE.network_enabled = false;
    GLOBAL_STATE.SYSTEM_MODULE.eth_enabled = false;

    MAIN_RETRY:
    if(network_retry_count == 0) {
        // 首次尝试以太网
        ESP_LOGI(TAG, "Attempt Ethernet connection...");
        EthContext eth_ctx;
        if(init_ethernet(&eth_ctx, GLOBAL_STATE.SYSTEM_MODULE.ip_addr_str) == 0) {
            start_ethernet(&eth_ctx);
            set_eth_status(MINER_ETH_NEGOTIATING, 0);
            
            // 等待IP获取，最多10秒
            for(int i = 0; i < 20; i++) {
            if(strcmp(GLOBAL_STATE.SYSTEM_MODULE.network_status, "ETH Connected") == 0) {
                ESP_LOGI(TAG, "Ethernet connection successful");
                GLOBAL_STATE.SYSTEM_MODULE.network_enabled = true;
                GLOBAL_STATE.SYSTEM_MODULE.eth_enabled = true;
                goto NETWORK_SUCCESS;
            }
            vTaskDelay(500 / portTICK_PERIOD_MS);
        }
        ESP_LOGW(TAG, "Ethernet IP acquisition timeout");
    } else {
        ESP_LOGE(TAG, "Ethernet initialization failed");
    }
        network_retry_count++;
        goto MAIN_RETRY;
    } else {  // 如果以太网尝试次数超过限制，切换到WiFi
        ESP_LOGI(TAG, "Attempt WiFi connection...");
        wifi_start();
        ESP_LOGI(TAG, "WIFI connection successful");
    }

    NETWORK_SUCCESS:

    // xTaskCreate(SYSTEM_task, "SYSTEM_task", 4096, (void *) &GLOBAL_STATE, 3, NULL);
    xTaskCreate(POWER_MANAGEMENT_task, "power mangement", 8192, (void *) &GLOBAL_STATE, 5, NULL);

    // set the startup_done flag
    GLOBAL_STATE.SYSTEM_MODULE.startup_done = true;
    GLOBAL_STATE.new_stratum_version_rolling_msg = false;

    //xTaskCreate(USER_INPUT_task, "user input", 8192, (void *) &GLOBAL_STATE, 5, NULL);

    if (GLOBAL_STATE.ASIC_functions.init_fn != NULL) {
        queue_init(&GLOBAL_STATE.stratum_queue);
        queue_init(&GLOBAL_STATE.ASIC_jobs_queue);

        SERIAL_init();
        //(*GLOBAL_STATE.ASIC_functions.init_fn)(GLOBAL_STATE.POWER_MANAGEMENT_MODULE.frequency_value, GLOBAL_STATE.asic_count);
        uint8_t chips_detected = (GLOBAL_STATE.ASIC_functions.init_fn)(GLOBAL_STATE.POWER_MANAGEMENT_MODULE.frequency_value, GLOBAL_STATE.asic_count);
        ESP_LOGI(TAG, "%u chips detected.", chips_detected);
        GLOBAL_STATE.asic_detected = chips_detected;

        SERIAL_set_baud((*GLOBAL_STATE.ASIC_functions.set_max_baud_fn)());
        SERIAL_clear_buffer();

        GLOBAL_STATE.ASIC_initalized = true;

        xTaskCreate(stratum_task, "stratum admin", 8192, (void *) &GLOBAL_STATE, 5, NULL);
        xTaskCreate(create_jobs_task, "stratum miner", 8192, (void *) &GLOBAL_STATE, 10, NULL);
        xTaskCreate(ASIC_task, "asic", 8192, (void *) &GLOBAL_STATE, 10, NULL);
        xTaskCreate(ASIC_result_task, "asic result", 8192, (void *) &GLOBAL_STATE, 15, NULL);
    }
}



void MINER_set_wifi_status(wifi_status_t status, uint16_t retry_count)
{
    if (network_retry_count == 0) {
        void set_eth_status(miner_eth_status_t status, uint16_t retry_count);
    } else {
        if (status == WIFI_CONNECTED) {
            snprintf(GLOBAL_STATE.SYSTEM_MODULE.network_status, 20, "WiFi Connected!");
            return;
        }
        else if (status == WIFI_RETRYING) {
            snprintf(GLOBAL_STATE.SYSTEM_MODULE.network_status, 20, "Retrying: %d", retry_count);
            return;
        } else if (status == WIFI_CONNECT_FAILED) {
            snprintf(GLOBAL_STATE.SYSTEM_MODULE.network_status, 20, "Connect Failed!");
            return;
        }
    }
}

void wifi_start(void)
{
    char * wifi_ssid = nvs_config_get_string(NVS_CONFIG_WIFI_SSID, WIFI_SSID);
    char * wifi_pass = nvs_config_get_string(NVS_CONFIG_WIFI_PASS, WIFI_PASS);
    char * hostname  = nvs_config_get_string(NVS_CONFIG_HOSTNAME, HOSTNAME);
    // snprintf(GLOBAL_STATE.SYSTEM_MODULE.ssid, sizeof(GLOBAL_STATE.SYSTEM_MODULE.ssid), wifi_ssid);
    // GLOBAL_STATE.SYSTEM_MODULE.ssid[sizeof(GLOBAL_STATE.SYSTEM_MODULE.ssid)-1] = 0;
    GLOBAL_STATE.SYSTEM_MODULE.ap_enabled = true;
    snprintf(GLOBAL_STATE.SYSTEM_MODULE.network_status, 20, " ");

    wifi_init(wifi_ssid, wifi_pass, hostname, GLOBAL_STATE.SYSTEM_MODULE.ip_addr_str);
    generate_ssid(GLOBAL_STATE.SYSTEM_MODULE.ap_ssid);
    EventBits_t result_bits = wifi_connect();

    if (result_bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "Connected to SSID: %s", wifi_ssid);
        snprintf(GLOBAL_STATE.SYSTEM_MODULE.network_status, 20, "WiFi Connected!");
    } else if (result_bits & WIFI_FAIL_BIT) {
        ESP_LOGE(TAG, "Failed to connect to SSID: %s", wifi_ssid);
        snprintf(GLOBAL_STATE.SYSTEM_MODULE.network_status, 20, "Failed to connect");
        // User might be trying to configure with AP, just chill here
        ESP_LOGI(TAG, "Finished, waiting for user input.");
        while (1) {
            vTaskDelay(1000 / portTICK_PERIOD_MS);
        }
    } else {
        ESP_LOGE(TAG, "UNEXPECTED EVENT");
        snprintf(GLOBAL_STATE.SYSTEM_MODULE.network_status, 20, "unexpected error");
        // User might be trying to configure with AP, just chill here
        ESP_LOGI(TAG, "Finished, waiting for user input.");
        while (1) {
            vTaskDelay(1000 / portTICK_PERIOD_MS);
        }
    }

    free(wifi_ssid);
    free(wifi_pass);
    free(hostname);
    
    GLOBAL_STATE.SYSTEM_MODULE.network_enabled = true;
    GLOBAL_STATE.SYSTEM_MODULE.ap_enabled = false;
    wifi_softap_off();
   
}
