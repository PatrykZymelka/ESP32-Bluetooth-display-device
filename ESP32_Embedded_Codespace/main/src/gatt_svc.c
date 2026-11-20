/*
 * SPDX-FileCopyrightText: 2024-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */
/* Includes */
#include "gatt_svc.h"
#include "common.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#define DISP_STR_MAX 20

/* Queue the display task reads from. Created in gatt_svc_init().*/
QueueHandle_t oled_queue = NULL;
QueueHandle_t seg_queue = NULL;

/* Private function declarations */

static int display_chr_access(uint16_t conn_handle, uint16_t attr_handle,
                              struct ble_gatt_access_ctxt *ctxt, void *arg);

/* Private variables */

/* Display Data service (custom 128-bit UUIDs, NimBLE wants little-endian)
 *   Service:         7d1c0000-8f3a-4b1e-9c52-3a6f0d2e5b10
 *   Clock 1:         7d1c0001-8f3a-4b1e-9c52-3a6f0d2e5b10
 *   Clock 2:         7d1c0002-8f3a-4b1e-9c52-3a6f0d2e5b10
 *   OLED line 1:     7d1c0003-8f3a-4b1e-9c52-3a6f0d2e5b10
 *   OLED line 2:     7d1c0004-8f3a-4b1e-9c52-3a6f0d2e5b10
 */
#define DISP_UUID(n)                                                       \
    BLE_UUID128_INIT(0x10, 0x5b, 0x2e, 0x0d, 0x6f, 0x3a, 0x52, 0x9c, 0x1e, \
                     0x4b, 0x3a, 0x8f, (n), 0x00, 0x1c, 0x7d)

static const ble_uuid128_t display_svc_uuid = DISP_UUID(0x00);
static const ble_uuid128_t display_clock1_uuid = DISP_UUID(0x01);
static const ble_uuid128_t display_clock2_uuid = DISP_UUID(0x02);
static const ble_uuid128_t display_oled1_uuid = DISP_UUID(0x03);
static const ble_uuid128_t display_oled2_uuid = DISP_UUID(0x04);

static uint16_t display_val_handle[DISP_FIELD_COUNT];

#define DISP_CHR_FLAGS (BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP)

/* GATT services table */
static const struct ble_gatt_svc_def gatt_svr_svcs[] = {
    /* Display data service: 2 x segment clock + 2 x OLED string */
    {.type = BLE_GATT_SVC_TYPE_PRIMARY,
     .uuid = &display_svc_uuid.u,
     .characteristics =
         (struct ble_gatt_chr_def[]){
             {/* Clock 1 */
              .uuid = &display_clock1_uuid.u,
              .access_cb = display_chr_access,
              .arg = (void *)(uintptr_t)DISP_CLOCK1,
              .flags = DISP_CHR_FLAGS,
              .val_handle = &display_val_handle[DISP_CLOCK1]},
             {/* Clock 2 */
              .uuid = &display_clock2_uuid.u,
              .access_cb = display_chr_access,
              .arg = (void *)(uintptr_t)DISP_CLOCK2,
              .flags = DISP_CHR_FLAGS,
              .val_handle = &display_val_handle[DISP_CLOCK2]},
             {/* OLED line 1 */
              .uuid = &display_oled1_uuid.u,
              .access_cb = display_chr_access,
              .arg = (void *)(uintptr_t)DISP_OLED1,
              .flags = DISP_CHR_FLAGS,
              .val_handle = &display_val_handle[DISP_OLED1]},
             {/* OLED line 2 */
              .uuid = &display_oled2_uuid.u,
              .access_cb = display_chr_access,
              .arg = (void *)(uintptr_t)DISP_OLED2,
              .flags = DISP_CHR_FLAGS,
              .val_handle = &display_val_handle[DISP_OLED2]},
             {
                 0, /* No more characteristics in this service. */
             }}},
    {
        0, /* No more services. */
    },
};

/* Private functions */

/* Clock text may contain up to 4 digits plus '.', '-' and ' ' (so decimal points, minus signs and blanks can be sent too). Examples: "1234", "12.34", "-5.0", "  7 ". */
static bool clock_text_valid(const char *s)
{
    int digits = 0;
    for (; *s; s++)
    {
        if ((*s >= '0' && *s <= '9') || *s == '-' || *s == ' ')
        {
            digits++;
        }
        else if (*s != '.')
        {
            return false;
        }
    }
    return digits <= 4;
}

/* One callback serves all four display characteristics; the field is passed through the characteristic's .arg. Write only. */
static int display_chr_access(uint16_t conn_handle, uint16_t attr_handle, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR)
    {
        ESP_LOGE(TAG,
                 "unexpected access operation to display characteristic, opcode: %d",
                 ctxt->op);
        return BLE_ATT_ERR_UNLIKELY;
    }

    disp_msg_t msg = {.field = (disp_field_t)(uintptr_t)arg};

    /* Total length of the (possibly chained) mbuf */
    uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
    if (len == 0 || len > DISP_STR_MAX)
    {
        ESP_LOGW(TAG, "display write rejected, bad length: %u", len);
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }

    uint16_t out_len = 0;
    if (ble_hs_mbuf_to_flat(ctxt->om, msg.text, DISP_STR_MAX, &out_len) != 0)
    {
        return BLE_ATT_ERR_UNLIKELY;
    }
    msg.text[out_len] = '\0';

    /* Segment clocks only accept digits, '.', '-' and ' ' */
    if (msg.field <= DISP_CLOCK2 && !clock_text_valid(msg.text))
    {
        ESP_LOGW(TAG, "clock write rejected, bad text: \"%s\"", msg.text);
        return BLE_ATT_ERR_VALUE_NOT_ALLOWED;
    }

    ESP_LOGI(TAG, "display field %d (conn=%d attr=%d) = \"%s\"", msg.field,
             conn_handle, attr_handle, msg.text);

    /* Don't draw in the BLE host task: hand the value to the display task */
    if (msg.field == DISP_CLOCK1 || msg.field == DISP_CLOCK2)
    {
        if (seg_queue == NULL || xQueueSend(seg_queue, &msg, 0) != pdTRUE)
        {
            ESP_LOGW(TAG, "7 segment queue full or missing, value dropped");
            return BLE_ATT_ERR_INSUFFICIENT_RES;
        }
    }
    else if (msg.field == DISP_OLED1 || msg.field == DISP_OLED2)
    {
        if (oled_queue == NULL || xQueueSend(oled_queue, &msg, 0) != pdTRUE)
        {
            ESP_LOGW(TAG, "oled queue full or missing, value dropped");
            return BLE_ATT_ERR_INSUFFICIENT_RES;
        }
    }

    return 0;
}

/* Public functions */

/*
 *  Handle GATT attribute register events
 *      - Service register event
 *      - Characteristic register event
 *      - Descriptor register event
 */
void gatt_svr_register_cb(struct ble_gatt_register_ctxt *ctxt, void *arg)
{
    /* Local variables */
    char buf[BLE_UUID_STR_LEN];

    /* Handle GATT attributes register events */
    switch (ctxt->op)
    {

    /* Service register event */
    case BLE_GATT_REGISTER_OP_SVC:
        ESP_LOGD(TAG, "registered service %s with handle=%d",
                 ble_uuid_to_str(ctxt->svc.svc_def->uuid, buf),
                 ctxt->svc.handle);
        break;

    /* Characteristic register event */
    case BLE_GATT_REGISTER_OP_CHR:
        ESP_LOGD(TAG,
                 "registering characteristic %s with "
                 "def_handle=%d val_handle=%d",
                 ble_uuid_to_str(ctxt->chr.chr_def->uuid, buf),
                 ctxt->chr.def_handle, ctxt->chr.val_handle);
        break;

    /* Descriptor register event */
    case BLE_GATT_REGISTER_OP_DSC:
        ESP_LOGD(TAG, "registering descriptor %s with handle=%d",
                 ble_uuid_to_str(ctxt->dsc.dsc_def->uuid, buf),
                 ctxt->dsc.handle);
        break;

    /* Unknown event */
    default:
        assert(0);
        break;
    }
}

/*
 *  GATT server subscribe event callback
 *      1. Update heart rate subscription status
 */

void gatt_svr_subscribe_cb(struct ble_gap_event *event)
{
    /* Check connection handle */
    if (event->subscribe.conn_handle != BLE_HS_CONN_HANDLE_NONE)
    {
        ESP_LOGI(TAG, "subscribe event; conn_handle=%d attr_handle=%d",
                 event->subscribe.conn_handle, event->subscribe.attr_handle);
    }
    else
    {
        ESP_LOGI(TAG, "subscribe by nimble stack; attr_handle=%d",
                 event->subscribe.attr_handle);
    }
}

/*
 *  GATT server initialization
 *      1. Create the display queue (before any BLE write can arrive)
 *      2. Initialize GATT service
 *      3. Update NimBLE host GATT services counter
 *      4. Add GATT services to server
 */
int gatt_svc_init(void)
{
    /* Local variables */
    int rc = 0;

    /* 1. Display queue, so a write can never hit a NULL handle */
    if (oled_queue == NULL)
    {
        oled_queue = xQueueCreate(8, sizeof(disp_msg_t));
        if (oled_queue == NULL)
        {
            ESP_LOGE(TAG, "failed to create display queue");
            return BLE_HS_ENOMEM;
        }
    }

    if (seg_queue == NULL)
    {
        seg_queue = xQueueCreate(8, sizeof(disp_msg_t));
        if (seg_queue == NULL)
        {
            ESP_LOGE(TAG, "failed to create display queue");
            return BLE_HS_ENOMEM;
        }
    }
    /* 2. GATT service initialization */
    ble_svc_gatt_init();

    /* 3. Update GATT services counter */
    rc = ble_gatts_count_cfg(gatt_svr_svcs);
    if (rc != 0)
    {
        return rc;
    }

    /* 4. Add GATT services */
    rc = ble_gatts_add_svcs(gatt_svr_svcs);
    if (rc != 0)
    {
        return rc;
    }

    return 0;
}