#include <string.h>
#include "esp_log.h"
#include "esp_err.h"
#include "esp_check.h"
#include "lvgl.h"
#include "esp_lvgl_port.h"
#include "global_state.h"
#include "screen.h"
#include "nvs_config.h"
#include "display.h"

typedef enum {
    //SCR_SELF_TEST,
    SCR_OVERHEAT,
    //SCR_ASIC_STATUS,
    SCR_CONFIGURE,
    //SCR_FIRMWARE_UPDATE,
    SCR_CONNECTION,
    // SCR_BITAXE_LOGO,
    SCR_STATS,
    SCR_URLS,
    MAX_SCREENS,
} screen_t;

#define SCREEN_UPDATE_MS 1000

#define SCR_CAROUSEL_START SCR_STATS
#define SCR_CAROUSEL_END SCR_URLS

extern const lv_img_dsc_t logo_wb;
extern const lv_img_dsc_t bg1;

static lv_obj_t * screens[MAX_SCREENS];
static int delays_ms[MAX_SCREENS] = {0,10000, 0, 10000, 10000, 10000};

static screen_t current_screen = -1;
static int current_screen_time_ms;
static int current_screen_delay_ms;

static GlobalState * GLOBAL_STATE;

static lv_obj_t *asic_status_label;

static lv_style_t style_value;

static lv_obj_t *hashrate_label;
static lv_obj_t *ip_label;
static lv_obj_t *efficiency_label;
static lv_obj_t *difficulty_label;
static lv_obj_t *chip_temp_label;

static lv_obj_t *firmware_update_scr_filename_label;
static lv_obj_t *firmware_update_scr_status_label;
static lv_obj_t *ip_addr_scr_overheat_label;
static lv_obj_t *ip_addr_scr_urls_label;
//static lv_obj_t *mining_url_scr_urls_label;
static lv_obj_t *wifi_status_label;
static lv_obj_t *wifi_ap_ssid_label;

static lv_obj_t *price_label = NULL; 
static lv_obj_t *percent_label = NULL; 

static lv_obj_t *self_test_message_label;
static lv_obj_t *self_test_result_label;
static lv_obj_t *self_test_finished_label;

static double current_hashrate;
static uint16_t current_fan_rpm;
static float current_power;
static uint64_t current_difficulty;
static float current_chip_temp;
static bool found_block;

static double current_btc_price;
static double current_btc_price_change;

static bool g_fetch_price_enabled = false;

static lv_obj_t * create_scr_self_test() {
    lv_obj_t * scr = lv_obj_create(NULL);

    lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(scr, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *label1 = lv_label_create(scr);
    lv_label_set_text(label1, "BITAXE SELF TEST");

    self_test_message_label = lv_label_create(scr);
    self_test_result_label = lv_label_create(scr);

    self_test_finished_label = lv_label_create(scr);
    lv_obj_set_width(self_test_finished_label, LV_HOR_RES);
    lv_label_set_long_mode(self_test_finished_label, LV_LABEL_LONG_SCROLL_CIRCULAR);

    return scr;
}

static lv_obj_t * create_scr_overheat(SystemModule * module) {
    lv_obj_t * scr = lv_obj_create(NULL);

    lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(scr, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *label1 = lv_label_create(scr);
    lv_label_set_text(label1, "DEVICE OVERHEAT!");

    lv_obj_t *label2 = lv_label_create(scr);
    lv_obj_set_width(label2, LV_HOR_RES);
    lv_label_set_long_mode(label2, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(label2, "Power, frequency and fan configurations have been reset. Go to reconfigure device.");

    lv_obj_t *label3 = lv_label_create(scr);
    lv_label_set_text(label3, "IP Address:");

    ip_addr_scr_overheat_label = lv_label_create(scr);

    return scr;
}

static lv_obj_t * create_scr_asic_status(SystemModule * module) {
    lv_obj_t * scr = lv_obj_create(NULL);

    lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(scr, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *label1 = lv_label_create(scr);
    lv_label_set_text(label1, "ASIC STATUS:");

    asic_status_label = lv_label_create(scr);
    lv_label_set_long_mode(asic_status_label, LV_LABEL_LONG_SCROLL_CIRCULAR);

    return scr;
}

static lv_obj_t * create_scr_configure(SystemModule * module) {
    lv_obj_t * scr = lv_obj_create(NULL);

    lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(scr, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *label1 = lv_label_create(scr);
    lv_obj_set_width(label1, LV_HOR_RES);
    lv_obj_set_style_anim_duration(label1, 15000, LV_PART_MAIN);
    lv_label_set_long_mode(label1, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(label1, "Welcome to your new Magic! Connect the Magic to your network.");

    // skip a line, it looks nicer this way
    lv_label_create(scr);

    lv_obj_t *label2 = lv_label_create(scr);
    lv_label_set_text(label2, "Wired network connection in progress");

    // lv_obj_t *label3 = lv_label_create(scr);
    // lv_label_set_text(label3, module->ssid);

    return scr;
}

static lv_obj_t * create_scr_ota(SystemModule * module) {
    lv_obj_t * scr = lv_obj_create(NULL);

    lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(scr, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *label1 = lv_label_create(scr);
    lv_obj_set_width(label1, LV_HOR_RES);
    lv_label_set_text(label1, "Firmware update");

    firmware_update_scr_filename_label = lv_label_create(scr);

    firmware_update_scr_status_label = lv_label_create(scr);

    return scr;
}

static lv_obj_t * create_scr_connection(SystemModule * module) {
    lv_obj_t * scr = lv_obj_create(NULL);

    lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(scr, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *label1 = lv_label_create(scr);
    lv_obj_set_width(label1, LV_HOR_RES);
    lv_label_set_long_mode(label1, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text_fmt(label1, "Wi-Fi: %s", module->ssid);

    wifi_status_label = lv_label_create(scr);
    lv_obj_set_width(wifi_status_label, LV_HOR_RES);
    lv_label_set_long_mode(wifi_status_label, LV_LABEL_LONG_SCROLL_CIRCULAR);

    lv_obj_t *label3 = lv_label_create(scr);
    lv_label_set_text(label3, "Wi-Fi (for setup):");

    wifi_ap_ssid_label = lv_label_create(scr);
    lv_label_set_text(wifi_ap_ssid_label, "");

    return scr;
}

static lv_obj_t * create_scr_logo(const lv_img_dsc_t *logo) {
    lv_obj_t * scr = lv_obj_create(NULL);

    lv_obj_t *img = lv_img_create(scr);
    lv_img_set_src(img, logo);
    lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);

    return scr;
}

static lv_obj_t * create_scr_urls(SystemModule * module) {
    lv_obj_t * scr = lv_obj_create(NULL);

    // 创建背景样式
    static lv_style_t bg_style;
    lv_style_init(&bg_style);
    lv_style_set_bg_img_src(&bg_style, &bg1); // 设置背景图
    lv_style_set_bg_opa(&bg_style, LV_OPA_COVER);
    
    // 应用背景样式
    lv_obj_add_style(scr, &bg_style, 0);

    // lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
    // lv_obj_set_flex_align(scr, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *bg_box = lv_obj_create(scr);
    lv_obj_set_size(bg_box, 320, 110);  // 宽320
    lv_obj_align(bg_box, LV_ALIGN_BOTTOM_MID, 0, 0);  // 底部中间对齐

    // 可选样式
    lv_obj_set_style_border_width(bg_box, 0, 0);
    lv_obj_set_style_bg_color(bg_box, lv_color_hex(0x2b2e35), 0); 
    lv_obj_set_style_bg_opa(bg_box, LV_OPA_COVER, 0);

    ip_addr_scr_urls_label = lv_label_create(scr);
    lv_label_set_text(ip_addr_scr_urls_label, "IP: --");
    lv_obj_align(ip_addr_scr_urls_label, LV_ALIGN_TOP_RIGHT, -20, 24);

    price_label = lv_label_create(scr);
    lv_obj_set_style_text_font(price_label, &lv_font_montserrat_40, 0);
    lv_label_set_text(price_label, g_fetch_price_enabled ? "00.00" : "--");
    lv_obj_align(price_label, LV_ALIGN_CENTER, 0, 0);

    // mining_url_scr_urls_label = lv_label_create(scr);
    // lv_obj_set_width(mining_url_scr_urls_label, LV_HOR_RES);
    // lv_label_set_long_mode(mining_url_scr_urls_label, LV_LABEL_LONG_SCROLL_CIRCULAR);

    lv_obj_t *label3 = lv_label_create(scr);
    lv_label_set_text(label3, g_fetch_price_enabled ? "BTC-USD" : "PRICE DISABLED");
    lv_obj_align(label3, LV_ALIGN_BOTTOM_LEFT, 20, -20);

    // 下方涨幅
    percent_label = lv_label_create(scr);
    lv_label_set_text(percent_label, g_fetch_price_enabled ? "0.00%" : "--");
    lv_obj_align(percent_label, LV_ALIGN_BOTTOM_RIGHT, -20, -20);
    
    //ip_addr_scr_urls_label = lv_label_create(scr);

    return scr;
}

static lv_obj_t * create_scr_stats() {
    lv_obj_t * scr = lv_obj_create(NULL);

    // 创建背景样式
    static lv_style_t bg_style;
    lv_style_init(&bg_style);
    lv_style_set_bg_img_src(&bg_style, &bg1); // 设置背景图
    lv_style_set_bg_opa(&bg_style, LV_OPA_COVER);
    
    // 应用背景样式
    lv_obj_add_style(scr, &bg_style, 0);

    //lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
    //lv_obj_set_flex_align(scr, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *hashrate_label_static = lv_label_create(scr);
    lv_label_set_text(hashrate_label_static, "Hash(Gh/s):");
    lv_obj_set_style_text_color(hashrate_label_static, lv_color_hex(0xe8e9ea), 0); 
    lv_obj_align(hashrate_label_static, LV_ALIGN_TOP_LEFT, 61, 60);

    hashrate_label = lv_label_create(scr);
    lv_label_set_text(hashrate_label, "--");
    lv_obj_add_style(hashrate_label, &style_value, 0);
    lv_obj_align_to(hashrate_label, hashrate_label_static, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 3); // 靠下面对齐

    ip_label = lv_label_create(scr);
    lv_label_set_text(ip_label, "IP: --");
    lv_obj_align(ip_label, LV_ALIGN_TOP_RIGHT, -20, 24);

    lv_obj_t *efficiency_label_static = lv_label_create(scr);
    lv_label_set_text(efficiency_label_static, "Fan(RPM):");
    lv_obj_set_style_text_color(efficiency_label_static, lv_color_hex(0xe8e9ea), 0); 
    lv_obj_align(efficiency_label_static, LV_ALIGN_TOP_LEFT, 210, 60);

    efficiency_label = lv_label_create(scr);
    lv_label_set_text(efficiency_label, "--");
    lv_obj_add_style(efficiency_label, &style_value, 0);
    lv_obj_align_to(efficiency_label, efficiency_label_static, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 3);

    lv_obj_t *chip_temp_label_static = lv_label_create(scr);
    lv_label_set_text(chip_temp_label_static, "Temp(C):");
    lv_obj_set_style_text_color(chip_temp_label_static, lv_color_hex(0xe8e9ea), 0); 
    lv_obj_align(chip_temp_label_static, LV_ALIGN_TOP_LEFT, 61, 114);

    chip_temp_label = lv_label_create(scr);
    lv_label_set_text(chip_temp_label, "--");
    lv_obj_add_style(chip_temp_label, &style_value, 0);
    lv_obj_align_to(chip_temp_label, chip_temp_label_static, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 3);

    lv_obj_t *difficulty_label_static = lv_label_create(scr);
    lv_label_set_text(difficulty_label_static, "Power(W):");
    lv_obj_set_style_text_color(difficulty_label_static, lv_color_hex(0xe8e9ea), 0); 
    lv_obj_align(difficulty_label_static, LV_ALIGN_TOP_LEFT, 210, 114);

    difficulty_label = lv_label_create(scr);
    lv_label_set_text(difficulty_label, "--");
    lv_obj_add_style(difficulty_label, &style_value, 0);
    lv_obj_align_to(difficulty_label, difficulty_label_static, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 3);

    return scr;
}

static void screen_show(screen_t screen)
{
    if (SCR_CAROUSEL_START > screen) {
        lv_display_trigger_activity(NULL);
    }

    if (current_screen != screen) {
        lv_obj_t * scr = screens[screen];

        if (scr && lvgl_port_lock(0)) {
            lv_screen_load_anim(scr, LV_SCR_LOAD_ANIM_MOVE_LEFT, LV_DEF_REFR_PERIOD * 128 / 8, 0, false);
            lvgl_port_unlock();
        }

        current_screen = screen;
        current_screen_time_ms = 0;
        current_screen_delay_ms = delays_ms[screen];
    }
}

static void screen_update_cb(lv_timer_t * timer)
{
    // int32_t display_timeout_config = nvs_config_get_i32(NVS_CONFIG_DISPLAY_TIMEOUT, -1);

    // if (0 > display_timeout_config) {
    //     // display always on
    //     display_on(true);
    // } else if (0 == display_timeout_config) {
    //     // display off
    //     // display_on(false);
    // } else {
    //     // display timeout
    //     const uint32_t display_timeout = display_timeout_config * 60 * 1000;

    //     if ((lv_display_get_inactive_time(NULL) > display_timeout) && (SCR_CAROUSEL_START <= current_screen)) {
    //         display_on(false);
    //     } else {
    //         display_on(true);
    //     }
    // }

    // if (GLOBAL_STATE->SELF_TEST_MODULE.active) {

    //     screen_show(SCR_SELF_TEST);

    //     SelfTestModule * self_test = &GLOBAL_STATE->SELF_TEST_MODULE;

    //     lv_label_set_text(self_test_message_label, self_test->message);

    //     if (self_test->finished) {
    //         if (self_test->result) {
    //             lv_label_set_text(self_test_result_label, "TESTS PASS!");
    //             lv_label_set_text(self_test_finished_label, "Press RESET button to start Magic.");
    //         } else {
    //             lv_label_set_text(self_test_result_label, "TESTS FAIL!");
    //             lv_label_set_text(self_test_finished_label, "Hold BOOT button for 2 seconds to cancel self test, or press RESET to run again.");
    //         }
    //     }

    //     return;
    // }

    // if (GLOBAL_STATE->SYSTEM_MODULE.is_firmware_update) {
    //     if (strcmp(GLOBAL_STATE->SYSTEM_MODULE.firmware_update_filename, lv_label_get_text(firmware_update_scr_filename_label)) != 0) {
    //         lv_label_set_text(firmware_update_scr_filename_label, GLOBAL_STATE->SYSTEM_MODULE.firmware_update_filename);
    //     }
    //     if (strcmp(GLOBAL_STATE->SYSTEM_MODULE.firmware_update_status, lv_label_get_text(firmware_update_scr_status_label)) != 0) {
    //         lv_label_set_text(firmware_update_scr_status_label, GLOBAL_STATE->SYSTEM_MODULE.firmware_update_status);
    //     }
    //     screen_show(SCR_FIRMWARE_UPDATE);
    //     return;
    // }

    SystemModule * module = &GLOBAL_STATE->SYSTEM_MODULE;

    // if (module->asic_status) {
    //     lv_label_set_text(asic_status_label, module->asic_status);
    //     screen_show(SCR_ASIC_STATUS);
    //     return;
    // }

    if (module->overheat_mode == 1) {
        if (strcmp(module->ip_addr_str, lv_label_get_text(ip_addr_scr_overheat_label)) != 0) {
            lv_label_set_text(ip_addr_scr_overheat_label, module->ip_addr_str);
        }
        screen_show(SCR_OVERHEAT);
        return;
    }

    if (!module->eth_enabled && !module->ap_enabled && !module->network_enabled) {
        screen_show(SCR_CONFIGURE);
        return;
    }

    if (module->ap_enabled) {
        if (strcmp(module->network_status, lv_label_get_text(wifi_status_label)) != 0) {
            lv_label_set_text(wifi_status_label, module->network_status);
        }
        if (strcmp(module->ap_ssid, lv_label_get_text(wifi_ap_ssid_label)) != 0) {
            lv_label_set_text(wifi_ap_ssid_label, module->ap_ssid);
        }
        screen_show(SCR_CONNECTION);
        current_screen_time_ms = 0;
        return;
    }

    // Carousel

    current_screen_time_ms += SCREEN_UPDATE_MS;

    PowerManagementModule * power_management = &GLOBAL_STATE->POWER_MANAGEMENT_MODULE;

    // char *pool_url = module->is_using_fallback ? module->fallback_pool_url : module->pool_url;
    // if (strcmp(lv_label_get_text(mining_url_scr_urls_label), pool_url) != 0) {
    //     lv_label_set_text(mining_url_scr_urls_label, pool_url);
    // }

    if (strcmp(lv_label_get_text(ip_addr_scr_urls_label), module->ip_addr_str) != 0) {
        lv_label_set_text(ip_addr_scr_urls_label, module->ip_addr_str);
    }

    if (current_hashrate != module->current_hashrate) {
        lv_label_set_text_fmt(hashrate_label, "%.2f", module->current_hashrate);
    }

    if (strcmp(lv_label_get_text(ip_label), module->ip_addr_str) != 0) {
        lv_label_set_text(ip_label, module->ip_addr_str);
    }

    // if (current_power != power_management->power || current_hashrate != module->current_hashrate) {
    //     if (power_management->power > 0 && module->current_hashrate > 0) {
    //         float efficiency = power_management->power / (module->current_hashrate / 1000.0);
    //         lv_label_set_text_fmt(efficiency_label, "%.2f", efficiency);
    //     }
    // }

    if (current_fan_rpm != power_management->fan_rpm) {
        lv_label_set_text_fmt(efficiency_label, "%d", current_fan_rpm);
    }

    if (current_power != power_management->power) {
        lv_label_set_text_fmt(difficulty_label, "%.2f", current_power);
    }

    if (g_fetch_price_enabled) {
        if (current_btc_price != g_btc_price) {
            lv_label_set_text_fmt(price_label, "%.2f", g_btc_price);
        }

        if (current_btc_price_change != g_btc_price_change) {
            char percent_text[32];
            snprintf(percent_text, sizeof(percent_text), "%.2f%%", g_btc_price_change);
            lv_label_set_text(percent_label, percent_text);
        }
    }

   
    // if (module->FOUND_BLOCK && !found_block) {
    //     found_block = true;

    //     lv_obj_set_width(difficulty_label, LV_HOR_RES);
    //     lv_label_set_long_mode(difficulty_label, LV_LABEL_LONG_SCROLL_CIRCULAR);
    //     lv_label_set_text_fmt(difficulty_label, "Best: %s   !!! BLOCK FOUND !!!", module->best_session_diff_string);

    //     screen_show(SCR_STATS);
    //     lv_display_trigger_activity(NULL);
    // } else {
    //     if (current_difficulty != module->best_session_nonce_diff) {
    //         lv_label_set_text_fmt(difficulty_label, "%s/%s", module->best_session_diff_string, module->best_diff_string);
    //     }
    // }

    if (current_chip_temp != power_management->chip_temp_avg && power_management->chip_temp_avg > 0) {
        lv_label_set_text_fmt(chip_temp_label, "%.1f C", power_management->chip_temp_avg);
    }

    current_hashrate = module->current_hashrate;
    current_fan_rpm = power_management->fan_rpm;
    current_power = power_management->power;
    current_difficulty = module->best_session_nonce_diff;
    current_chip_temp = power_management->chip_temp_avg;

    current_btc_price = g_btc_price;
    current_btc_price_change = g_btc_price_change;

    if (current_screen_time_ms <= current_screen_delay_ms || found_block) {
        return;
    }

    screen_next();
}

void screen_next()
{
    screen_show(current_screen == SCR_CAROUSEL_END ? SCR_CAROUSEL_START : current_screen + 1);
}

void format_currency(float amount, char *output) {
    int int_part = (int)amount;
    int decimal_part = (int)((amount - int_part) * 100);
    
    // 用于存储结果的临时缓冲区
    char temp[50];
    sprintf(temp, "%d.%02d", int_part, decimal_part);

    int len = strlen(temp);
    int count = 0;
    
    // 从右往左添加逗号，只针对整数部分
    for (int i = len - 1; i >= 0; i--) {
        // 保证千分位逗号不会出现在小数点后面
        if (temp[i] == '.') {
            output[count++] = temp[i];
            continue;
        }
        
        output[count++] = temp[i];
        if ((len - i) % 3 == 0 && i != 0 && temp[i - 1] != '.') {
            output[count++] = ','; // 添加千分位逗号
        }
    }
    output[count] = '\0';

    // 反转字符串
    for (int i = 0; i < count / 2; i++) {
        char temp_char = output[i];
        output[i] = output[count - i - 1];
        output[count - i - 1] = temp_char;
    }
}

void update_price_label(const char *new_price, const char *percent_change) {
    if(current_screen != SCR_CAROUSEL_END){
        return;
    }
    // 刷新 LVGL 标签内容
    if (price_label != NULL) {
        char price_buffer[50];
        float new_price_f = atof(new_price); 
        format_currency(new_price_f, price_buffer);
        lv_label_set_text(price_label, new_price);

    }

    if (percent_label != NULL) {
        char percent_text[32];  // 定义一个缓冲区来存储拼接后的文本
        snprintf(percent_text, sizeof(percent_text), "%s%%", percent_change);  // 拼接字符串
        lv_label_set_text(percent_label, percent_text);  // 设置 percent_label 的文本

        // 转换 percent_change 为浮点数或整数
        // float percent_value = atof(percent_change); // 或者用 `atoi` 处理整数
        lv_obj_set_style_text_color(percent_label, lv_color_white(), 0);  // 设置为白色
        // 根据涨幅动态设置颜色
        // if (percent_value > 0) {
        //     lv_obj_set_style_text_color(percent_label, lv_palette_main(LV_PALETTE_GREEN), 0);  // 设置为绿色
        // } else if (percent_value < 0) {
        //     lv_obj_set_style_text_color(percent_label, lv_palette_main(LV_PALETTE_RED), 0);  // 设置为红色
        // } else {
        //     lv_obj_set_style_text_color(percent_label, lv_color_white(), 0);  // 设置为白色
        // }
    }
}

esp_err_t screen_start(void * pvParameters)
{
    GLOBAL_STATE = (GlobalState *) pvParameters;

    g_fetch_price_enabled = nvs_config_get_u16(NVS_CONFIG_FETCH_PRICE, 0);

    if (GLOBAL_STATE->SYSTEM_MODULE.is_screen_active) {
        SystemModule * module = &GLOBAL_STATE->SYSTEM_MODULE;

        lv_style_init(&style_value);
        lv_style_set_text_font(&style_value, &lv_font_montserrat_20); 

        //screens[SCR_SELF_TEST] = create_scr_self_test();
        screens[SCR_OVERHEAT] = create_scr_overheat(module);
        //screens[SCR_ASIC_STATUS] = create_scr_asic_status(module);
        screens[SCR_CONFIGURE] = create_scr_configure(module);
        //screens[SCR_FIRMWARE_UPDATE] = create_scr_ota(module);
        screens[SCR_CONNECTION] = create_scr_connection(module);
        //screens[SCR_BITAXE_LOGO] = create_scr_logo(&logo_wb);
        screens[SCR_STATS] = create_scr_stats();
        screens[SCR_URLS] = create_scr_urls(module);

        lv_timer_create(screen_update_cb, SCREEN_UPDATE_MS, NULL);
    }

    return ESP_OK;
}
