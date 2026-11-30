/*
 * SPDX-FileCopyrightText: 2024 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */
#ifndef GATT_SVR_H
#define GATT_SVR_H

#define DISP_STR_MAX 20
/* Includes */
/* NimBLE GATT APIs */
#include "host/ble_gatt.h"
#include "services/gatt/ble_svc_gatt.h"

/* NimBLE GAP APIs */
#include "host/ble_gap.h"

/* Public function declarations */
void send_heart_rate_indication(void);
void gatt_svr_register_cb(struct ble_gatt_register_ctxt *ctxt, void *arg);
void gatt_svr_subscribe_cb(struct ble_gap_event *event);
void gatt_svr_reset_heart_rate_subscription(void);
int gatt_svc_init(void);

extern QueueHandle_t oled_queue;
extern QueueHandle_t seg_queue;

typedef enum
{
    DISP_CLOCK1 = 0, /* 4-digit 8-segment display #1 */
    DISP_CLOCK2,     /* 4-digit 8-segment display #2 */
    DISP_OLED1,      /* OLED string 1 */
    DISP_OLED2,      /* OLED string 2 */
    DISP_INCREMENT1,
    DISP_INCREMENT2,
    DISP_DECREMENT1,
    DISP_DECREMENT2,
    DISP_FIELD_COUNT
} disp_field_t;

typedef struct
{
    disp_field_t field;
    char text[DISP_STR_MAX + 1];
} disp_msg_t;
#endif // GATT_SVR_H
