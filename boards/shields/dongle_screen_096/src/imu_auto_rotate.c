#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/display.h>
#include <lvgl.h>

#if IS_ENABLED(CONFIG_LSM6DSL) && DT_HAS_COMPAT_STATUS_OKAY(st_lsm6dsl) && IS_ENABLED(CONFIG_DONGLE_SCREEN_HORIZONTAL)

static int current_flipped = -1;

static void imu_rotate_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(imu_rotate_work, imu_rotate_work_handler);

static void imu_rotate_work_handler(struct k_work *work) {
    const struct device *imu_dev = DEVICE_DT_GET_ONE(st_lsm6dsl);
    const struct device *disp_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
    struct sensor_value accel[3];

    if (device_is_ready(imu_dev) && device_is_ready(disp_dev)) {
        if (sensor_sample_fetch(imu_dev) == 0 &&
            sensor_channel_get(imu_dev, SENSOR_CHAN_ACCEL_XYZ, accel) == 0) {
            
            /* X軸の加速度を取得 */
            double ax = sensor_value_to_double(&accel[0]);

            int next_flipped = current_flipped;
            if (ax > 1.5) {
                next_flipped = 1;
            } else if (ax < -1.5) {
                next_flipped = 0;
            }

            if (next_flipped != -1 && next_flipped != current_flipped) {
                current_flipped = next_flipped;
                /* screen_rotate_init.c と同じ定義に合わせる */
                enum display_orientation ori = current_flipped
                    ? DISPLAY_ORIENTATION_ROTATED_90
                    : DISPLAY_ORIENTATION_ROTATED_270;

                if (display_set_orientation(disp_dev, ori) == 0) {
                    lv_obj_invalidate(lv_scr_act());
                    lv_refr_now(NULL);
                }
            }
        }
    }

    k_work_schedule(&imu_rotate_work, K_SECONDS(1));
}

static int imu_auto_rotate_init(void) {
    k_work_schedule(&imu_rotate_work, K_SECONDS(1));
    return 0;
}

SYS_INIT(imu_auto_rotate_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

#endif
