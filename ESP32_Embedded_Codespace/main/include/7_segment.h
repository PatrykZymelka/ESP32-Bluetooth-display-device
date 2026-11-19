#include <stdio.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_idf_version.h>
#include <esp_log.h>
#include <max7219.h>
#include <esp_idf_lib_helpers.h>

int get_int_len(int input);

void shift_char_array_left(char *c);

void seven_segment_allign_left_and_right_part(int val_left, int val_right, char *output);

void max7219_7_segment_display_task(void *pvParameter);
