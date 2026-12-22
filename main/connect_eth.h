// connect_eth.h
#ifndef __CONNECT_ETH_H__
#define __CONNECT_ETH_H__

#include "esp_netif.h"
#include "esp_eth.h"
#include "global_state.h"
#include "ethernet_init.h"

typedef enum {
    MINER_ETH_DISCONNECTED,
    MINER_ETH_CONNECTED,
    MINER_ETH_LINK_UP,       // 添加前缀避免冲突
    MINER_ETH_LINK_DOWN,     // 添加前缀避免冲突
    MINER_ETH_NEGOTIATING,
    MINER_ETH_RETRYING,
    MINER_ETH_CONNECT_FAILED
} miner_eth_status_t;        // 修改类型名称

typedef struct {
    esp_eth_handle_t *eth_handles;
    uint8_t eth_port_cnt;
} EthContext;

int init_ethernet(EthContext *ctx, char * ip_addr_str);
void start_ethernet(EthContext *ctx);
void set_eth_status(miner_eth_status_t status, uint16_t retry_count);

#endif // __CONNECT_ETH_H__
