#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/display.h>
#include <lvgl.h>
#include <stdio.h>

#if IS_ENABLED(CONFIG_LSM6DSL) && DT_HAS_COMPAT_STATUS_OKAY(st_lsm6dsl)

static lv_obj_t *debug_label = NULL;

static void imu_rotate_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(imu_rotate_work, imu_rotate_work_handler);

static void imu_rotate_work_handler(struct k_work *work) {
    const struct device *imu_dev = DEVICE_DT_GET_ONE(st_lsm6dsl);
    struct sensor_value accel[3];
    char buf[64];

    if (debug_label == NULL && lv_scr_act() != NULL) {
        debug_label = lv_label_create(lv_scr_act());
        lv_obj_set_style_text_color(debug_label, lv_color_hex(0x00FF00), 0);
        lv_obj_set_style_bg_color(debug_label, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(debug_label, LV_OPA_COVER, 0);
        lv_obj_align(debug_label, LV_ALIGN_CENTER, 0, 0);
    }

    if (!device_is_ready(imu_dev)) {
        if (debug_label) lv_label_set_text(debug_label, "IMU NOT READY");
    } else if (sensor_sample_fetch(imu_dev) != 0 ||
               sensor_channel_get(imu_dev, SENSOR_CHAN_ACCEL_XYZ, accel) != 0) {
        if (debug_label) lv_label_set_text(debug_label, "IMU FETCH ERR");
    } else {
        snprintf(buf, sizeof(buf), "X:%d.%01d Y:%d.%01d Z:%d.%01d",
                 accel[0].val1, abs(accel[0].val2) / 100000,
                 accel[1].val1, abs(accel[1].val2) / 100000,
                 accel[2].val1, abs(accel[2].val2) / 100000);
        if (debug_label) lv_label_set_text(debug_label, buf);
    }

    k_work_schedule(&imu_rotate_work, K_MSEC(500));
}

static int imu_auto_rotate_init(void) {
    k_work_schedule(&imu_rotate_work, K_SECONDS(2));
    return 0;
}

SYS_INIT(imu_auto_rotate_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

#endif
