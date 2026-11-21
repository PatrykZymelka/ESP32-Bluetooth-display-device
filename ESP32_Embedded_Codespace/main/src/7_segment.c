#include <stdio.h>
#include <string.h>
#include <esp_idf_version.h>
#include <esp_log.h>
#include <max7219.h>
#include <esp_idf_lib_helpers.h>
#include "7_segment.h"
#include "common.h"

char output_register[9] = {' ', ' ', ' ', '1', ' ', ' ', ' ', '2', '\0'};

max7219_t spi_init()
{
    spi_host_device_t host_id = 1;

    spi_bus_config_t cfg = {
        .mosi_io_num = CONFIG_EXAMPLE_PIN_NUM_MOSI,
        .miso_io_num = -1,
        .sclk_io_num = CONFIG_EXAMPLE_PIN_NUM_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 0,
        .flags = 0};

    ESP_ERROR_CHECK(spi_bus_initialize(host_id, &cfg, SPI_DMA_CH_AUTO));

    max7219_t dev = {
        .cascade_size = 1,
        .digits = 8,
        .mirrored = true};

    ESP_ERROR_CHECK(max7219_init_desc(&dev, host_id, MAX7219_MAX_CLOCK_SPEED_HZ, CONFIG_EXAMPLE_PIN_NUM_CS));
    ESP_ERROR_CHECK(max7219_init(&dev));
    return dev;
}

void set_7seg_output(char *msg_text, int side)
{
    int msg_text_len = 0;
    while (msg_text[msg_text_len] != '\0')
    {
        msg_text_len++;
    }
    int k = 0;
    if (side == 0) // Left side operations
    {
        for (int j = 0; j < 4 - msg_text_len; j++)
        {
            output_register[j] = ' ';
        }
        for (int i = 4 - msg_text_len; i < 4; i++)
        {
            output_register[i] = msg_text[k];
            k++;
        }
    }
    else if (side == 1) // Right side operations
    {
        int k = 0;
        for (int j = 4; j < 8 - msg_text_len; j++)
        {
            output_register[j] = ' ';
        }
        for (int i = 8 - msg_text_len; i < 8; i++)
        {
            output_register[i] = msg_text[k];
            k++;
        }
    }
}

void max7219_7_segment_display_task(void *pvParameter)
{
    max7219_t dev = spi_init();
    int side = 0;
    disp_msg_t msg;

    while (seg_queue == NULL)
    {
        vTaskDelay(pdMS_TO_TICKS(50));
    }

    max7219_clear(&dev);
    max7219_draw_text_7seg(&dev, 0, output_register);

    while (1)
    {
        if (xQueueReceive(seg_queue, &msg, portMAX_DELAY) != pdTRUE)
        {
            continue;
        }

        if (msg.field == DISP_CLOCK1)
        {
            side = 0; // Left side
        }
        else if (msg.field == DISP_CLOCK2)
        {
            side = 1; // Rigth side
        }
        set_7seg_output(msg.text, side);
        max7219_clear(&dev);
        max7219_draw_text_7seg(&dev, 0, output_register);
    }
}
