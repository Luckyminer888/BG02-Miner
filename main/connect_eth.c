// connect_eth.c
#include "connect_eth.h"
#include "esp_log.h"
#include "esp_event.h"
#include "esp_eth.h" 
#include "esp_netif.h"
#include "global_state.h"
#include <string.h>

static const char *TAG = "ETH";

static char * _ip_addr_str;

static void eth_event_handler(void *arg, esp_event_base_t event_base, 
                            int32_t event_id, void *event_data)
{
    (void)arg;  // 明确表示不使用参数
    (void)event_base;
    (void)event_data;
    
    switch (event_id) {
    case ETHERNET_EVENT_START:
        ESP_LOGI(TAG, "Ethernet started");
        set_eth_status(MINER_ETH_NEGOTIATING, 0);
        break;
    case ETHERNET_EVENT_CONNECTED:
        ESP_LOGI(TAG, "Ethernet link up");
        set_eth_status(MINER_ETH_LINK_UP, 0);
        break;
    case ETHERNET_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "Ethernet link down");
        set_eth_status(MINER_ETH_LINK_DOWN, 0);
        break;
    case ETHERNET_EVENT_STOP:
        ESP_LOGI(TAG, "Ethernet stopped");
        set_eth_status(MINER_ETH_CONNECT_FAILED, 0);
        break;
    default:
        break;
    }
}
static void got_ip_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_id == IP_EVENT_ETH_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        snprintf(_ip_addr_str, IP4ADDR_STRLEN_MAX, IPSTR, IP2STR(&event->ip_info.ip));
        ESP_LOGI(TAG, "Got IP: %s", _ip_addr_str);
        set_eth_status(MINER_ETH_CONNECTED, 0);
    }
}

int init_ethernet(EthContext *ctx, char * ip_addr_str)
{

    _ip_addr_str = ip_addr_str;
    // 不再初始化netif和event loop，因为它们已经在app_main中初始化
    
    esp_event_handler_instance_t eth_event_instance = NULL;
    esp_event_handler_instance_t got_ip_event_instance = NULL;
    
    esp_err_t ret;
    
    // 注册事件处理器
    ret = esp_event_handler_instance_register(ETH_EVENT, ESP_EVENT_ANY_ID,
                                           &eth_event_handler, ctx, &eth_event_instance);
    if(ret != ESP_OK) {
        ESP_LOGE(TAG, "Register ETH_EVENT handler failed: %s", esp_err_to_name(ret));
        return -1;
    }
    ret = esp_event_handler_instance_register(IP_EVENT, IP_EVENT_ETH_GOT_IP,
                                           &got_ip_event_handler, ctx, &got_ip_event_instance);
    if(ret != ESP_OK) {
        ESP_LOGE(TAG, "Register IP_EVENT handler failed: %s", esp_err_to_name(ret));
        esp_event_handler_instance_unregister(ETH_EVENT, ESP_EVENT_ANY_ID, eth_event_instance);
        return -1;
    }
    ret = ethernet_init_all(&ctx->eth_handles, &ctx->eth_port_cnt);
    if(ret != ESP_OK) {
        ESP_LOGE(TAG, "Ethernet init failed: %s", esp_err_to_name(ret));
        esp_event_handler_instance_unregister(ETH_EVENT, ESP_EVENT_ANY_ID, eth_event_instance);
        esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_ETH_GOT_IP, got_ip_event_instance);
        return -1;
    }
    
    return 0;
}

void start_ethernet(EthContext *ctx)
{
    esp_netif_config_t cfg;
    esp_netif_inherent_config_t eth_netif_cfg;
    char if_key_str[10];
    char if_desc_str[10];

    if (ctx->eth_port_cnt == 1) {
        eth_netif_cfg = *(ESP_NETIF_BASE_DEFAULT_ETH);
    } else {
        eth_netif_cfg = (esp_netif_inherent_config_t)ESP_NETIF_INHERENT_DEFAULT_ETH();
    }

    cfg = (esp_netif_config_t){
        .base = &eth_netif_cfg,
        .stack = ESP_NETIF_NETSTACK_DEFAULT_ETH
    };

    for (int i = 0; i < ctx->eth_port_cnt; i++) {
        sprintf(if_key_str, "eth%d", i);
        sprintf(if_desc_str, "eth%d", i);
        eth_netif_cfg.if_key = if_key_str;
        eth_netif_cfg.if_desc = if_desc_str;
        eth_netif_cfg.route_prio -= i * 5;

        esp_netif_t *eth_netif = esp_netif_new(&cfg);
        ESP_ERROR_CHECK(esp_netif_attach(eth_netif, esp_eth_new_netif_glue(ctx->eth_handles[i])));
        ESP_ERROR_CHECK(esp_eth_start(ctx->eth_handles[i]));
    }
}

void set_eth_status(miner_eth_status_t status, uint16_t retry_count)
{
    GlobalState *gs = get_global_state(); // 使用函数获取全局状态指针
    
    switch(status) {
        case MINER_ETH_CONNECTED:
            strncpy(gs->SYSTEM_MODULE.network_status, "ETH Connected",
                   sizeof(gs->SYSTEM_MODULE.network_status) - 1);
            break;
        case MINER_ETH_NEGOTIATING:
            strncpy(gs->SYSTEM_MODULE.network_status, "ETH Negotiating",
                   sizeof(gs->SYSTEM_MODULE.network_status) - 1);
            break;
        case MINER_ETH_LINK_UP:
            strncpy(gs->SYSTEM_MODULE.network_status, "ETH Link Up",
                   sizeof(gs->SYSTEM_MODULE.network_status) - 1);
            break;
        case MINER_ETH_LINK_DOWN:
            strncpy(gs->SYSTEM_MODULE.network_status, "ETH Link Down",
                   sizeof(gs->SYSTEM_MODULE.network_status) - 1);
            break;
        case MINER_ETH_CONNECT_FAILED:
            // 使用更简洁的状态信息避免截断
            strncpy(gs->SYSTEM_MODULE.network_status, "ETH Failed",
                   sizeof(gs->SYSTEM_MODULE.network_status) - 1);
            break;
        default:
            strncpy(gs->SYSTEM_MODULE.network_status, "ETH Unknown",
                   sizeof(gs->SYSTEM_MODULE.network_status) - 1);
            break;
    }
    gs->SYSTEM_MODULE.network_status[sizeof(gs->SYSTEM_MODULE.network_status) - 1] = '\0';
}
