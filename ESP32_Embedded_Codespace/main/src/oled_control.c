#include <ssd1306.h>
#include "driver/i2c_master.h"
#include "driver/gpio.h"
#include "oled_control.h"
#include "common.h"

#define OLED_MAX_CHARS 5

void display_ssd1306_text(ssd1306_handle_t *h, const char *msg)
{
    ssd1306_clear_display(*h, false);

    ssd1306_set_contrast(*h, 0xff);

    ssd1306_display_text_x3(*h, 0, msg, false);
}

void display_OLED1(ssd1306_handle_t *h, const char *msg)
{
    // Set transistor 1 to high and transistor 2 to low to select the first OLED display
    gpio_set_level(GPIO_NUM_33, 1);
    gpio_set_level(GPIO_NUM_32, 0);
    display_ssd1306_text(h, msg);
}

void display_OLED2(ssd1306_handle_t *h, const char *msg)
{
    // Set transistor 1 to low and transistor 2 to high to select the second OLED display
    gpio_set_level(GPIO_NUM_33, 0);
    gpio_set_level(GPIO_NUM_32, 1);
    display_ssd1306_text(h, msg);
}

void two_oled_display_i2c_task(void *pvParameter)
{
    ssd1306_handle_t dev_hdl = (ssd1306_handle_t)pvParameter;
    disp_msg_t msg;
    char text[OLED_MAX_CHARS + 1];
    char last_oled[2][OLED_MAX_CHARS + 1];

    while (disp_queue == NULL)
    {
        vTaskDelay(pdMS_TO_TICKS(50));
    }

    display_OLED1(&dev_hdl, "BLE1");
    display_OLED2(&dev_hdl, "BLE2");
    strcpy(last_oled[0], "BLE");
    strcpy(last_oled[1], "BLE");

    while (1)
    {
        if (xQueueReceive(disp_queue, &msg, portMAX_DELAY) != pdTRUE)
        {
            continue;
        }

        switch (msg.field)
        {
        case DISP_OLED1:
        case DISP_OLED2:
        {
            int idx = (msg.field == DISP_OLED1) ? 0 : 1;

            /* Skip the redraw (and the flicker) if nothing changed */
            if (strcmp(text, last_oled[idx]) == 0)
            {
                break;
            }

            if (idx == 0)
            {
                display_OLED1(&dev_hdl, msg.text);
            }
            else
            {
                display_OLED2(&dev_hdl, msg.text);
            }
            strcpy(last_oled[idx], msg.text);
            break;
        }

        default:
            break;
        }
    }
}
