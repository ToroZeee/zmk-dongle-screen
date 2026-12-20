#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/display.h>
#include <lvgl.h>

#if DT_HAS_COMPAT_STATUS_OKAY(st_lsm6dsl) && IS_ENABLED(CONFIG_DONGLE_SCREEN_HORIZONTAL)

static const struct device *imu_dev = DEVICE_DT_GET_ONE(st_lsm6dsl);
static const struct device *disp_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
static int current_flipped = -1;

static void imu_rotate_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(imu_rotate_work, imu_rotate_work_handler);

static void imu_rotate_work_handler(struct k_work *work) {
    struct sensor_value accel[3];

    if (device_is_ready(imu_dev) && device_is_ready(disp_dev)) {
        if (sensor_sample_fetch(imu_dev) == 0 &&
            sensor_channel_get(imu_dev, SENSOR_CHAN_ACCEL_XYZ, accel) == 0) {
            
            /* USB端子の向き（X軸またはY軸の重力加速度）で上下を判定 */
            /* 基板の実装向きに応じて accel[0] (X) または accel[1] (Y) を使用 */
            double g_axis = sensor_value_to_double(&accel[1]);

            /* ヒステリシス（±2.0 m/s^2）を設けて水平置き時のチャタリングを防止 */
            int next_flipped = current_flipped;
            if (g_axis > 2.0) {
                next_flipped = 1;
            } else if (g_axis < -2.0) {
                next_flipped = 0;
            }

            if (next_flipped != -1 && next_flipped != current_flipped) {
                current_flipped = next_flipped;
                enum display_orientation ori = current_flipped
                    ? DISPLAY_ORIENTATION_ROTATED_270
                    : DISPLAY_ORIENTATION_ROTATED_90;

                display_set_orientation(disp_dev, ori);
                lv_obj_invalidate(lv_scr_act());
            }
        }
    }

    /* 2秒ごとに再チェック（CPU・I2C負荷はほぼゼロ） */
    k_work_schedule(&imu_rotate_work, K_SECONDS(2));
}

static int imu_auto_rotate_init(void) {
    /* 起動 1秒後から判定開始 */
    k_work_schedule(&imu_rotate_work, K_SECONDS(1));
    return 0;
}

SYS_INIT(imu_auto_rotate_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

#endif
