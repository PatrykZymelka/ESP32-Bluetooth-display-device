#include "driver/i2c_master.h"
#include "driver/gpio.h"
#include "esp_nimble_hci.h"

#include "common.h"
#include "7_segment.h"
#include "oled_control.h"
#include "ble.h"
#include "gatt_svc.h"

#define DEBOUNCE_DELAY 300000
int64_t last_update = 0;

i2c_master_bus_handle_t i2c0_bus_hdl;

void ble_store_config_init(void);

/* Private function declarations */
static void on_stack_reset(int reason);
static void on_stack_sync(void);
static void nimble_host_config_init(void);
static void nimble_host_task(void *param);

static void IRAM_ATTR Button_ISR_Incr_L(void *param)
{
    int64_t now = esp_timer_get_time();
    if (now - last_update < DEBOUNCE_DELAY)
    {
        return;
    }
    last_update = now;
    disp_msg_t msg;
    msg.field = DISP_INCREMENT_L;
    xQueueSend(seg_queue, &msg, 0);
}
static void IRAM_ATTR Button_ISR_Incr_R(void *param)
{
    int64_t now = esp_timer_get_time();
    if (now - last_update < DEBOUNCE_DELAY)
    {
        return;
    }
    last_update = now;
    disp_msg_t msg;
    msg.field = DISP_INCREMENT_R;
    xQueueSend(seg_queue, &msg, 0);
}
static void IRAM_ATTR Button_ISR_Decr_R(void *param)
{
    int64_t now = esp_timer_get_time();
    if (now - last_update < DEBOUNCE_DELAY)
    {
        return;
    }
    last_update = now;
    disp_msg_t msg;
    msg.field = DISP_DECREMENT_R;
    xQueueSend(seg_queue, &msg, 0);
}
static void IRAM_ATTR Button_ISR_Decr_L(void *param)
{
    int64_t now = esp_timer_get_time();
    if (now - last_update < DEBOUNCE_DELAY)
    {
        return;
    }
    last_update = now;
    disp_msg_t msg;
    msg.field = DISP_DECREMENT_L;
    xQueueSend(seg_queue, &msg, 0);
}

static void on_stack_reset(int reason)
{
    /* On reset, print reset reason to console */
    ESP_LOGI(TAG, "nimble stack reset, reset reason: %d", reason);
}

static void on_stack_sync(void)
{
    /* On stack sync, do advertising initialization */
    adv_init();
}

static void nimble_host_task(void *param)
{
    /* Task entry log */
    ESP_LOGI(TAG, "nimble host task has been started!");

    /* This function won't return until nimble_port_stop() is executed */
    nimble_port_run();

    /* Clean up at exit */
    vTaskDelete(NULL);
}

static void nimble_host_config_init(void)
{
    /* Set host callbacks */
    ble_hs_cfg.reset_cb = on_stack_reset;
    ble_hs_cfg.sync_cb = on_stack_sync;
    ble_hs_cfg.gatts_register_cb = gatt_svr_register_cb;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;

    /* Store host configuration */
    ble_store_config_init();
}

void app_main(void)
{
    // ------------------------------------- I2C config -----------------------------------------------

    i2c_master_bus_config_t i2c_mst_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C_NUM_0,
        .scl_io_num = GPIO_NUM_22,
        .sda_io_num = GPIO_NUM_21,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    // ------------------------------------- GPIO Config -----------------------------------------------

    // Transistor GPIOS
    gpio_config_t TransistorGPIOS = {
        .pin_bit_mask = ((1ULL << GPIO_NUM_32) + (1ULL << GPIO_NUM_33)),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&TransistorGPIOS);

    gpio_set_level(GPIO_NUM_33, 1);
    gpio_set_level(GPIO_NUM_32, 1);

    // Button inputs GPIO

    gpio_config_t BUTTON_GPIOS = {
        .pin_bit_mask = ((1ULL << GPIO_NUM_5) + (1ULL << GPIO_NUM_4) + (1ULL << GPIO_NUM_16) + (1ULL << GPIO_NUM_17)),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_POSEDGE,
    };
    gpio_config(&BUTTON_GPIOS);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(GPIO_NUM_5, Button_ISR_Decr_L, NULL);
    gpio_isr_handler_add(GPIO_NUM_4, Button_ISR_Decr_R, NULL);
    gpio_isr_handler_add(GPIO_NUM_16, Button_ISR_Incr_R, NULL);
    gpio_isr_handler_add(GPIO_NUM_17, Button_ISR_Incr_L, NULL);

    // ------------------------------------- I2C SSD1306 OLED Display Init -----------------------------------------------
    ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_mst_config, &i2c0_bus_hdl));

    vTaskDelay(pdMS_TO_TICKS(100));

    ssd1306_config_t dev_cfg = I2C_SSD1306_128x32_CONFIG_DEFAULT;
    ssd1306_handle_t dev_hdl = NULL;

    ESP_LOGI("MAIN_APP", "Inicjalizacja panelu SSD1306...");
    esp_err_t err = ssd1306_init(i2c0_bus_hdl, &dev_cfg, &dev_hdl);

    if (err != ESP_OK || dev_hdl == NULL)
    {
        ESP_LOGE("MAIN_APP", "ssd1306 handle init failed z kodem: 0x%x", err);
        vTaskDelete(NULL);
    }

    // ------------------------------------ Nimble BLE ----------------------------------------------
    BaseType_t rc = 0;
    esp_err_t ret;
    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "failed to initialize nvs flash, error code: %d ", ret);
        return;
    }

    /* NimBLE stack initialization */
    ret = nimble_port_init();
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "failed to initialize nimble stack, error code: %d ",
                 ret);
        return;
    }

#if CONFIG_BT_NIMBLE_GAP_SERVICE
    /* GAP service initialization */
    rc = gap_init();
    if (rc != 0)
    {
        ESP_LOGE(TAG, "failed to initialize GAP service, error code: %d", rc);
        return;
    }
#endif

    /* GATT server initialization */
    rc = gatt_svc_init();
    if (rc != 0)
    {
        ESP_LOGE(TAG, "failed to initialize GATT server, error code: %d", rc);
        return;
    }

    /* NimBLE host configuration initialization */
    nimble_host_config_init();

    // ------------------------------------- Pinning Freertos tasks -----------------------------------------------

    rc = xTaskCreate(nimble_host_task, "NimBLE Host", 4 * 1024, NULL, 5, NULL);
    if (rc != pdPASS)
    {
        ESP_LOGE(TAG, "failed to create NimBLE host task");
        return;
    }

    xTaskCreatePinnedToCore(max7219_7_segment_display_task, "max7219_task", 4096, NULL, 5, NULL, APP_CPU_NUM);
    xTaskCreatePinnedToCore(two_oled_display_i2c_task, "ssd1306_task", 4096, (void *)dev_hdl, 5, NULL, APP_CPU_NUM);
}
