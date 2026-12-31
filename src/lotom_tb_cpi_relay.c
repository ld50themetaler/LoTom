/*
 * Copyright (c) 2026 ld50themetaler
 *
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>
#include <string.h>

#include <zmk/event_manager.h>
#include "lotom_tb_cpi.h"

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zmk/split/central.h>
#if IS_ENABLED(CONFIG_ZMK_CUSTOM_SETTINGS)
#include <cormoran/zmk/custom_settings.h>
#if IS_ENABLED(CONFIG_ZMK_STUDIO_RPC)
#include <zmk/studio/custom.h>
#endif
#endif
#endif

#if !IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) && IS_ENABLED(CONFIG_PMW3610_ALT)
#include <zephyr/drivers/sensor.h>
#include <zmk/events/split_peripheral_status_changed.h>
#endif

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

static atomic_t lotom_active_cpi = ATOMIC_INIT(CONFIG_LOTOM_TB_DEFAULT_CPI);

uint32_t lotom_get_active_cpi(void) {
    return (uint32_t)atomic_get(&lotom_active_cpi);
}

#if IS_ENABLED(CONFIG_ZMK_SPLIT_RELAY_EVENT)

struct lotom_tb_cpi_changed {
    uint32_t cpi;
    uint8_t source;
} __packed;

struct lotom_tb_cpi_req {
    uint8_t seq;
    uint8_t source;
} __packed;

ZMK_EVENT_DECLARE(lotom_tb_cpi_changed);
ZMK_EVENT_DECLARE(lotom_tb_cpi_req);
ZMK_EVENT_IMPL(lotom_tb_cpi_changed);
ZMK_EVENT_IMPL(lotom_tb_cpi_req);

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)

ZMK_RELAY_EVENT_CENTRAL_TO_PERIPHERAL(lotom_tb_cpi_changed, cpi, source);
ZMK_RELAY_EVENT_HANDLE(lotom_tb_cpi_req, cpr, source);

static void lotom_tb_cpi_send_work_handler(struct k_work *work) {
    ARG_UNUSED(work);

    uint32_t cpi = (uint32_t)CLAMP((int32_t)atomic_get(&lotom_active_cpi),
                                   LOTOM_TB_MIN_CPI, LOTOM_TB_MAX_CPI);
    LOG_INF("LoTom relaying TB CPI to peripheral: %u", cpi);
    raise_lotom_tb_cpi_changed((struct lotom_tb_cpi_changed){
        .cpi = cpi,
        .source = ZMK_RELAY_EVENT_SOURCE_SELF,
    });
}

static K_WORK_DELAYABLE_DEFINE(lotom_tb_cpi_send_work, lotom_tb_cpi_send_work_handler);

static int lotom_tb_cpi_req_listener(const zmk_event_t *eh) {
    const struct lotom_tb_cpi_req *ev = as_lotom_tb_cpi_req(eh);
    if (ev != NULL && ev->source != ZMK_RELAY_EVENT_SOURCE_SELF) {
        LOG_INF("LoTom received TB CPI sync request (seq=%u) from peripheral", ev->seq);
        k_work_reschedule(&lotom_tb_cpi_send_work, K_MSEC(300));
        return ZMK_EV_EVENT_HANDLED;
    }

    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(lotom_tb_cpi_req_rx, lotom_tb_cpi_req_listener);
ZMK_SUBSCRIPTION(lotom_tb_cpi_req_rx, lotom_tb_cpi_req);

#if IS_ENABLED(CONFIG_ZMK_CUSTOM_SETTINGS)
static const struct zmk_custom_setting_value tb_sensor_cpi_option_values[] = {
    {.type = ZMK_CUSTOM_SETTING_VALUE_TYPE_INT32, .int32_value = 400},
    {.type = ZMK_CUSTOM_SETTING_VALUE_TYPE_INT32, .int32_value = 600},
    {.type = ZMK_CUSTOM_SETTING_VALUE_TYPE_INT32, .int32_value = 800},
    {.type = ZMK_CUSTOM_SETTING_VALUE_TYPE_INT32, .int32_value = 1000},
    {.type = ZMK_CUSTOM_SETTING_VALUE_TYPE_INT32, .int32_value = 1200},
    {.type = ZMK_CUSTOM_SETTING_VALUE_TYPE_INT32, .int32_value = 1600},
};

static const char *const tb_sensor_cpi_option_labels[] = {
    "400 DPI",
    "600 DPI",
    "800 DPI",
    "1000 DPI",
    "1200 DPI",
    "1600 DPI",
};

#define TB_SENSOR_CPI_OPTIONS_CONSTRAINT                                                           \
    {                                                                                              \
        .type = ZMK_CUSTOM_SETTING_CONSTRAINT_OPTIONS,                                             \
        .options = {                                                                               \
            .values = tb_sensor_cpi_option_values,                                                 \
            .labels = tb_sensor_cpi_option_labels,                                                 \
            .count = ARRAY_SIZE(tb_sensor_cpi_option_values),                                      \
        },                                                                                         \
    }

#if IS_ENABLED(CONFIG_ZMK_STUDIO_RPC)
static struct zmk_rpc_custom_subsystem_meta tb_sensor_custom_settings_meta = {
    ZMK_RPC_CUSTOM_SUBSYSTEM_UI_URLS(),
    .security = ZMK_STUDIO_RPC_HANDLER_UNSECURED,
};

static bool tb_sensor_handle_request(const zmk_custom_CallRequest *req, pb_callback_t *res) {
    ARG_UNUSED(req);
    ARG_UNUSED(res);

    return false;
}

ZMK_RPC_CUSTOM_SUBSYSTEM(tb_sensor, &tb_sensor_custom_settings_meta, tb_sensor_handle_request);
#endif /* IS_ENABLED(CONFIG_ZMK_STUDIO_RPC) */

ZMK_CUSTOM_SETTING_DEFINE(tb_sensor_cpi_setting, "tb_sensor", "cpi",
                          ZMK_CUSTOM_SETTING_VALUE_TYPE_INT32,
                          ZMK_CUSTOM_SETTING_VALUE_INT32(CONFIG_LOTOM_TB_DEFAULT_CPI),
                          ZMK_CUSTOM_SETTING_CONFIDENTIALITY_RPC_PUBLIC,
                          ZMK_CUSTOM_SETTING_PERMISSION_UNSECURE,
                          ZMK_CUSTOM_SETTING_PERMISSION_UNSECURE,
                          TB_SENSOR_CPI_OPTIONS_CONSTRAINT);

static void tb_sensor_sync_cpi(void) {
    int32_t val = CONFIG_LOTOM_TB_DEFAULT_CPI;
    int ret = zmk_custom_setting_get_int32(&tb_sensor_cpi_setting, &val);
    if (ret == 0) {
        val = CLAMP(val, LOTOM_TB_MIN_CPI, LOTOM_TB_MAX_CPI);
        atomic_set(&lotom_active_cpi, val);
        LOG_INF("LoTom TB cpi updated to %u", lotom_get_active_cpi());
        k_work_reschedule(&lotom_tb_cpi_send_work, K_MSEC(300));
    }
}

static int tb_sensor_settings_listener(const zmk_event_t *eh) {
    if (as_zmk_custom_settings_initialized(eh) != NULL) {
        tb_sensor_sync_cpi();
        return ZMK_EV_EVENT_BUBBLE;
    }

    const struct zmk_custom_setting_changed *ev = as_zmk_custom_setting_changed(eh);
    if (ev != NULL && ev->setting == &tb_sensor_cpi_setting) {
        tb_sensor_sync_cpi();
    }

    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(tb_sensor_settings, tb_sensor_settings_listener);
ZMK_SUBSCRIPTION(tb_sensor_settings, zmk_custom_settings_initialized);
ZMK_SUBSCRIPTION(tb_sensor_settings, zmk_custom_setting_changed);
#endif /* IS_ENABLED(CONFIG_ZMK_CUSTOM_SETTINGS) */

#elif IS_ENABLED(CONFIG_PMW3610_ALT) /* Peripheral */

/* Matches enum pmw3610_alt_attribute::PMW3610_ALT_ATTR_CPI in badjeff/zmk-pmw3610-driver. */
#define LOTOM_PMW3610_ALT_ATTR_CPI 0
#define LOTOM_TB_CPI_MAX_RETRIES 5

ZMK_RELAY_EVENT_HANDLE(lotom_tb_cpi_changed, cpi, source);
ZMK_RELAY_EVENT_PERIPHERAL_TO_CENTRAL(lotom_tb_cpi_req, cpr, source);

static uint8_t lotom_tb_cpi_apply_retries;
static uint8_t lotom_tb_cpi_req_seq;

static void lotom_tb_cpi_apply_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(lotom_tb_cpi_apply_work, lotom_tb_cpi_apply_work_handler);

static void lotom_tb_cpi_apply_work_handler(struct k_work *work) {
    ARG_UNUSED(work);

    const struct device *dev = DEVICE_DT_GET(DT_NODELABEL(trackball));
    uint32_t cpi = (uint32_t)CLAMP((int32_t)atomic_get(&lotom_active_cpi),
                                   LOTOM_TB_MIN_CPI, LOTOM_TB_MAX_CPI);

    if (!device_is_ready(dev)) {
        if (lotom_tb_cpi_apply_retries < LOTOM_TB_CPI_MAX_RETRIES) {
            lotom_tb_cpi_apply_retries++;
            k_work_reschedule(&lotom_tb_cpi_apply_work, K_MSEC(500));
        } else {
            LOG_WRN("LoTom TB device not ready for CPI %u", cpi);
        }
        return;
    }

    struct sensor_value sv = {
        .val1 = (int32_t)cpi,
        .val2 = 0,
    };
    int err = sensor_attr_set(dev, SENSOR_CHAN_ALL,
                              (enum sensor_attribute)LOTOM_PMW3610_ALT_ATTR_CPI, &sv);
    if (err != 0) {
        LOG_WRN("LoTom TB sensor_attr_set(CPI=%u) failed (%d)", cpi, err);
        if (lotom_tb_cpi_apply_retries < LOTOM_TB_CPI_MAX_RETRIES) {
            lotom_tb_cpi_apply_retries++;
            k_work_reschedule(&lotom_tb_cpi_apply_work, K_MSEC(500));
        }
        return;
    }

    lotom_tb_cpi_apply_retries = 0;
    LOG_INF("LoTom TB CPI applied on peripheral: %u", cpi);
}

static void lotom_tb_cpi_req_work_handler(struct k_work *work) {
    ARG_UNUSED(work);

    lotom_tb_cpi_req_seq++;
    LOG_INF("LoTom requesting TB CPI sync from central (seq=%u)", lotom_tb_cpi_req_seq);
    raise_lotom_tb_cpi_req((struct lotom_tb_cpi_req){
        .seq = lotom_tb_cpi_req_seq,
        .source = ZMK_RELAY_EVENT_SOURCE_SELF,
    });
}

static K_WORK_DELAYABLE_DEFINE(lotom_tb_cpi_req_work, lotom_tb_cpi_req_work_handler);

static int lotom_tb_cpi_rx_listener(const zmk_event_t *eh) {
    const struct lotom_tb_cpi_changed *ev = as_lotom_tb_cpi_changed(eh);
    if (ev != NULL && ev->source != ZMK_RELAY_EVENT_SOURCE_SELF) {
        uint32_t cpi = (uint32_t)CLAMP((int32_t)ev->cpi, LOTOM_TB_MIN_CPI, LOTOM_TB_MAX_CPI);
        atomic_set(&lotom_active_cpi, (atomic_val_t)cpi);
        lotom_tb_cpi_apply_retries = 0;
        k_work_reschedule(&lotom_tb_cpi_apply_work, K_MSEC(50));
        return ZMK_EV_EVENT_HANDLED;
    }

    const struct zmk_split_peripheral_status_changed *sev =
        as_zmk_split_peripheral_status_changed(eh);
    if (sev != NULL && sev->connected) {
        k_work_reschedule(&lotom_tb_cpi_req_work, K_MSEC(1500));
    }

    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(lotom_tb_cpi_rx, lotom_tb_cpi_rx_listener);
ZMK_SUBSCRIPTION(lotom_tb_cpi_rx, lotom_tb_cpi_changed);
ZMK_SUBSCRIPTION(lotom_tb_cpi_rx, zmk_split_peripheral_status_changed);

#endif /* IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) */

#endif /* IS_ENABLED(CONFIG_ZMK_SPLIT_RELAY_EVENT) */
