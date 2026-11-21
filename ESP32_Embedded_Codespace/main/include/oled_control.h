#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <stdio.h>
#include <string.h>
#include <ssd1306.h>
#include "driver/i2c_master.h"
#include "driver/gpio.h"

void display_ssd1306_text(ssd1306_handle_t *h, const char *msg);

void display_OLED1(ssd1306_handle_t *h, const char *msg);

void display_OLED2(ssd1306_handle_t *h, const char *msg);

void two_oled_display_i2c_task(void *pvParameter);
