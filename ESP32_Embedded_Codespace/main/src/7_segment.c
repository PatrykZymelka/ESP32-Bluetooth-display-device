#include <stdio.h>
#include <string.h>
#include <esp_idf_version.h>
#include <esp_log.h>
#include <max7219.h>
#include <esp_idf_lib_helpers.h>
#include "7_segment.h"
#include "common.h"

int get_int_len(int input)
{
    int result = 0;

    while (input != 0)
    {
        input = input / 10;
        result++;
    }

    return result;
}

void shift_char_array_left(char *c)
{
    int temp = *c;
    for (int i = 0; i < 7; i++)
    {
        *(c + i) = *(c + i + 1);
    }
    *(c + 7) = temp;
}

void seven_segment_allign_left_and_right_part(int val_left, int val_right, char *output)
{
    output[8] = '\0';

    val_left = val_left % 10000;
    val_right = val_right % 10000;

    int len_left = get_int_len(val_left);
    int len_right = get_int_len(val_right);

    for (int i = 0; i < len_left; i++)
    {
        int val = val_left % 10;
        output[3 - i] = val + '0';
        val_left = val_left / 10;
    }
    for (int j = 0; j < 4 - len_left; j++)
    {
        output[j] = '0';
    }

    for (int i = 0; i < len_right; i++)
    {
        int val = val_right % 10;
        output[7 - i] = val + '0';
        val_right = val_right / 10;
    }
    for (int j = 0; j < 4 - len_right; j++)
    {
        output[4 + j] = '0';
    }
}

void max7219_7_segment_display_task(void *pvParameter)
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

    int left = 0;
    int right = 0;
    char output_register[9] = {'0', '0', '0', '0', '0', '0', '0', '0', '\0'};
    while (1)
    {
        left += 2;
        right += 25;

        seven_segment_allign_left_and_right_part(left, right, output_register);
        printf("Reg = %s\n", output_register);
        max7219_clear(&dev);
        max7219_draw_text_7seg(&dev, 0, output_register);
        vTaskDelay(pdMS_TO_TICKS(CONFIG_EXAMPLE_DELAY));
    }
}
