#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_timer.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_check.h"
#include "lvgl.h"
#include "lvgl__lvgl/src/themes/lv_theme_private.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lvgl_port.h"
#include "global_state.h"
#include "nvs_config.h"
#include "page.h"

/* LCD size */
#define LCD_H_RES   (170)
#define LCD_V_RES   (320)

/* LCD settings */
#define LCD_SPI_NUM         (SPI2_HOST)
#define LCD_PIXEL_CLK_HZ    (40 * 1000 * 1000)
#define LCD_CMD_BITS        (8)
#define LCD_PARAM_BITS      (8)
#define LCD_COLOR_SPACE     (ESP_LCD_COLOR_SPACE_RGB)
#define LCD_BITS_PER_PIXEL  (16)
#define LCD_DRAW_BUFF_DOUBLE (1)
#define LCD_DRAW_BUFF_HEIGHT (20)
#define LCD_BL_ON_LEVEL     (0)   //板子需要为0，开发板调试为1

/* LCD pins */
#define LCD_GPIO_SCLK       (GPIO_NUM_12)
#define LCD_GPIO_MOSI       (GPIO_NUM_13)
#define LCD_GPIO_RST        (GPIO_NUM_9)
#define LCD_GPIO_DC         (GPIO_NUM_10)
#define LCD_GPIO_CS         (GPIO_NUM_11)
#define LCD_GPIO_BL         (GPIO_NUM_8)

/* Touch settings */
// #define TOUCH_I2C_NUM       (0)
// #define TOUCH_I2C_CLK_HZ    (400000)

/* LCD touch pins */
// #define TOUCH_I2C_SCL       (GPIO_NUM_18)
// #define TOUCH_I2C_SDA       (GPIO_NUM_8)
// #define TOUCH_GPIO_INT      (GPIO_NUM_3)

static const char * TAG = "display";

static esp_lcd_panel_io_handle_t lcd_io = NULL;
static esp_lcd_panel_handle_t panel_handle = NULL;
static bool display_state_on = false;

static lv_theme_t theme;
static lv_style_t scr_style;

static TaskHandle_t page_main_handle = NULL;  // 全局任务句柄

//extern const lv_font_t lv_font_portfolio_6x8;

esp_err_t display_on(bool display_on);

static void theme_apply(lv_theme_t *theme, lv_obj_t *obj) {
    if (lv_obj_get_parent(obj) == NULL) {
        lv_obj_add_style(obj, &scr_style, LV_PART_MAIN);
    }
}

esp_err_t display_init(void * pvParameters)
{
    GlobalState * GLOBAL_STATE = (GlobalState *) pvParameters;

    esp_err_t ret = ESP_OK;

    /* LCD backlight */
    gpio_config_t bk_gpio_config = {
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = 1ULL << LCD_GPIO_BL
    };
    ESP_ERROR_CHECK(gpio_config(&bk_gpio_config));

    /* LCD initialization */
    ESP_LOGI(TAG, "Initialize SPI bus");
    const spi_bus_config_t buscfg = {
        .sclk_io_num = LCD_GPIO_SCLK,
        .mosi_io_num = LCD_GPIO_MOSI,
        .miso_io_num = GPIO_NUM_NC,
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = LCD_H_RES * LCD_DRAW_BUFF_HEIGHT * sizeof(uint16_t),
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(LCD_SPI_NUM, &buscfg, SPI_DMA_CH_AUTO), TAG, "SPI init failed");

    ESP_LOGI(TAG, "Install panel IO");
    const esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = LCD_GPIO_DC,
        .cs_gpio_num = LCD_GPIO_CS,
        .pclk_hz = LCD_PIXEL_CLK_HZ,
        .lcd_cmd_bits = LCD_CMD_BITS,
        .lcd_param_bits = LCD_PARAM_BITS,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };
    ESP_GOTO_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_SPI_NUM, &io_config, &lcd_io), err, TAG, "New panel IO failed");

    ESP_LOGI(TAG, "Install LCD driver");
    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = LCD_GPIO_RST,
        .color_space = LCD_COLOR_SPACE,
        .bits_per_pixel = LCD_BITS_PER_PIXEL,
    };
    ESP_GOTO_ON_ERROR(esp_lcd_new_panel_st7789(lcd_io, &panel_config, &panel_handle), err, TAG, "New panel failed");

    esp_lcd_panel_reset(panel_handle);
    esp_err_t esp_lcd_panel_init_err = esp_lcd_panel_init(panel_handle);
    esp_lcd_panel_invert_color(panel_handle, true); //反转黑白颜色
    // 添加这行设置偏移
    esp_lcd_panel_set_gap(panel_handle, 0, 35);  // 设置x和y方向的偏移为0
    //esp_lcd_panel_swap_xy(panel_handle, true);         // 交换 X 和 Y 坐标，实现 90 度旋转
    esp_lcd_panel_mirror(panel_handle, true, true);
    esp_lcd_panel_disp_on_off(panel_handle, true);

    /* LCD backlight on */
    ESP_ERROR_CHECK(gpio_set_level(LCD_GPIO_BL, LCD_BL_ON_LEVEL));

    ESP_LOGI(TAG, "Initialize LVGL");

    const lvgl_port_cfg_t lvgl_cfg = {
        .task_priority = 4,         /* LVGL task priority */
        .task_stack = 4096,         /* LVGL task stack size */
        .task_affinity = -1,        /* LVGL task pinned to core (-1 is no affinity) */
        .task_max_sleep_ms = 500,   /* Maximum sleep in LVGL task */
        .timer_period_ms = 25        /* LVGL timer tick period in ms */
    };
    ESP_RETURN_ON_ERROR(lvgl_port_init(&lvgl_cfg), TAG, "LVGL port initialization failed");

    uint8_t flip_screen = nvs_config_get_u16(NVS_CONFIG_FLIP_SCREEN, 1);
    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = lcd_io,
        .panel_handle = panel_handle,
        .buffer_size = LCD_H_RES * LCD_DRAW_BUFF_HEIGHT,
        .double_buffer = true,
        .hres = LCD_H_RES,
        .vres = LCD_V_RES,
        .monochrome = false,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .rotation = {
            .swap_xy = false,
            .mirror_x = !flip_screen,
            .mirror_y = !flip_screen,
        },
        .flags = {
            .buff_dma = true,
            .swap_bytes = true,
        }
    };

    lv_disp_t * disp = lvgl_port_add_disp(&disp_cfg);

    if (esp_lcd_panel_init_err == ESP_OK) {

        if (lvgl_port_lock(0)) {
            lv_disp_set_rotation(disp, LV_DISPLAY_ROTATION_90);  // or other rotation value

            lv_style_init(&scr_style);
            lv_style_set_bg_color(&scr_style, lv_color_black());
            lv_style_set_bg_opa(&scr_style, LV_OPA_COVER);
            lv_style_set_text_color(&scr_style, lv_color_white());
            lv_theme_set_apply_cb(&theme, theme_apply);

            lv_display_set_theme(disp, &theme);
            lvgl_port_unlock();
        }

        // Only turn on the screen when it has been cleared
        esp_err_t esp_err = display_on(true);
        if (ESP_OK != esp_err) {
            return esp_err;
        }

        GLOBAL_STATE->SYSTEM_MODULE.is_screen_active = true;
    } else {
        ESP_LOGW(TAG, "No display found.");
    }

    return ret;
err:
    if (panel_handle) {
        esp_lcd_panel_del(panel_handle);
    }
    if (lcd_io) {
        esp_lcd_panel_io_del(lcd_io);
    }
    spi_bus_free(LCD_SPI_NUM);
    return ret;
}

esp_err_t display_on(bool display_on)
{
    if (panel_handle != NULL) {
        if (display_on && !display_state_on) {
            ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(panel_handle, true),
                                TAG, "Panel display on failed");
            display_state_on = true;

            if (page_main_handle == NULL) {
                bool fetch_price = nvs_config_get_u16(NVS_CONFIG_FETCH_PRICE, 0);
                if (fetch_price) {
                    xTaskCreate(page_main, "page_main", 8192, NULL, 5,
                                &page_main_handle);
                } else {
                    ESP_LOGI(TAG, "Price fetch disabled by config, task not created");
                }
            }
        }
        else if (!display_on && display_state_on) {
            ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(panel_handle, false), TAG, "Panel display off failed");
            display_state_on = false;

            // 如果任务在运行，删除任务
            if (page_main_handle != NULL) {
                vTaskDelete(page_main_handle);
                page_main_handle = NULL;
            }
        }
    }

    return ESP_OK;
}
