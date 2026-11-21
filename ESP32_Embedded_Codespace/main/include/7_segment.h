#include <stdio.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_idf_version.h>
#include <esp_log.h>
#include <max7219.h>
#include <esp_idf_lib_helpers.h>

max7219_t spi_init();

void set_7seg_output(char *msg_text, int side);

void max7219_7_segment_display_task(void *pvParameter);
