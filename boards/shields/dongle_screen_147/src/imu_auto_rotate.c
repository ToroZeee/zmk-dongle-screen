#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <lvgl.h>

#if IS_ENABLED(CONFIG_LSM6DSL) && DT_HAS_COMPAT_STATUS_OKAY(st_lsm6dsl) && IS_ENABLED(CONFIG_DONGLE_SCREEN_HORIZONTAL)

static int current_flipped = -1;

static void imu_rotate_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(imu_rotate_work, imu_rotate_work_handler);

static void imu_rotate_work_handler(struct k_work *work) {
    const struct device *imu_dev = DEVICE_DT_GET_ONE(st_lsm6dsl);
    struct sensor_value accel[3];

    if (device_is_ready(imu_dev)) {
        if (sensor_sample_fetch(imu_dev) == 0 &&
            sensor_channel_get(imu_dev, SENSOR_CHAN_ACCEL_XYZ, accel) == 0) {
            
            double ax = sensor_value_to_double(&accel[0]);

            int next_flipped = current_flipped;
            if (ax > 3.0) {
                next_flipped = 1; /* 180度反転 */
            } else if (ax < -3.0) {
                next_flipped = 0; /* 通常向き */
            }

            if (next_flipped != -1 && next_flipped != current_flipped) {
                lv_obj_t *scr = lv_scr_act();
                if (scr != NULL) {
                    current_flipped = next_flipped;
                    uint32_t child_cnt = lv_obj_get_child_count(scr);
                    int32_t w = lv_obj_get_width(scr);
                    int32_t h = lv_obj_get_height(scr);

                    for (uint32_t i = 0; i < child_cnt; i++) {
                        lv_obj_t *child = lv_obj_get_child(scr, i);
                        if (child != NULL) {
                            /* 各子要素の現在位置から見た「画面全体の中央」を回転軸に設定 */
                            int32_t cx = (w / 2) - lv_obj_get_x(child);
                            int32_t cy = (h / 2) - lv_obj_get_y(child);
                            lv_obj_set_style_transform_pivot_x(child, cx, 0);
                            lv_obj_set_style_transform_pivot_y(child, cy, 0);
                            lv_obj_set_style_transform_rotation(child, current_flipped ? 1800 : 0, 0);
                        }
                    }
                    lv_obj_invalidate(scr);
                }
            }
        }
    }

    k_work_schedule(&imu_rotate_work, K_SECONDS(1));
}

static int imu_auto_rotate_init(void) {
    k_work_schedule(&imu_rotate_work, K_MSEC(500));
    return 0;
}

SYS_INIT(imu_auto_rotate_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

#endif
