/*
 * Copyright (c) 2026 ld50themetaler
 *
 * SPDX-License-Identifier: MIT
 *
 * Re-aligns englmaxi/zmk-dongle-display's Bongo Cat and layer widgets to match
 * te9no's 128x32 OLED layout after custom_status_screen.c creates all widgets.
 * Wrapping the widget init functions (external calls from custom_status_screen.c)
 * avoids the weak-definition same-TU bypass on zmk_display_status_screen().
 */

#include <zephyr/kernel.h>
#include <lvgl.h>

#if IS_ENABLED(CONFIG_SHIELD_DONGLE_DISPLAY) && IS_ENABLED(CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM)

#include "widgets/bongo_cat.h"
#include "widgets/layer_status.h"
#include "widgets/battery_status.h"

#if IS_ENABLED(CONFIG_ZMK_DONGLE_DISPLAY_BONGO_CAT)
static lv_obj_t *lotom_bongo_cat_obj;
extern int __real_zmk_widget_bongo_cat_init(struct zmk_widget_bongo_cat *widget, lv_obj_t *parent);

int __wrap_zmk_widget_bongo_cat_init(struct zmk_widget_bongo_cat *widget, lv_obj_t *parent) {
    int ret = __real_zmk_widget_bongo_cat_init(widget, parent);
    if (ret == 0) {
        lotom_bongo_cat_obj = zmk_widget_bongo_cat_obj(widget);
    }
    return ret;
}
#endif

#if IS_ENABLED(CONFIG_ZMK_DONGLE_DISPLAY_LAYER)
static lv_obj_t *lotom_layer_status_obj;
extern int __real_zmk_widget_layer_status_init(struct zmk_widget_layer_status *widget,
                                               lv_obj_t *parent);

int __wrap_zmk_widget_layer_status_init(struct zmk_widget_layer_status *widget, lv_obj_t *parent) {
    int ret = __real_zmk_widget_layer_status_init(widget, parent);
    if (ret == 0) {
        lotom_layer_status_obj = zmk_widget_layer_status_obj(widget);
    }
    return ret;
}
#endif

#if IS_ENABLED(CONFIG_ZMK_BATTERY)
extern int __real_zmk_widget_dongle_battery_status_init(
    struct zmk_widget_dongle_battery_status *widget, lv_obj_t *parent);

int __wrap_zmk_widget_dongle_battery_status_init(struct zmk_widget_dongle_battery_status *widget,
                                                  lv_obj_t *parent) {
    int ret = __real_zmk_widget_dongle_battery_status_init(widget, parent);

#if IS_ENABLED(CONFIG_ZMK_DONGLE_DISPLAY_BONGO_CAT)
    if (lotom_bongo_cat_obj != NULL) {
        lv_obj_align(lotom_bongo_cat_obj, LV_ALIGN_CENTER, 0, -7);
    }
#endif

#if IS_ENABLED(CONFIG_ZMK_DONGLE_DISPLAY_LAYER)
    if (lotom_layer_status_obj != NULL) {
        lv_obj_align(lotom_layer_status_obj, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
    }
#endif

    return ret;
}
#endif

#endif /* CONFIG_SHIELD_DONGLE_DISPLAY && CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM */
