#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/mipi_dbi.h>
#include <lvgl.h>
#include <math.h>
#include <zmk/activity.h>
#include <zmk/events/activity_state_changed.h>

#if IS_ENABLED(CONFIG_LSM6DSL) && DT_HAS_COMPAT_STATUS_OKAY(st_lsm6dsl) && IS_ENABLED(CONFIG_DONGLE_SCREEN_HORIZONTAL)

#define ST7789_NODE DT_CHOSEN(zephyr_display)
#define MIPI_DBI_NODE DT_PARENT(ST7789_NODE)

static const struct device *mipi_dev = DEVICE_DT_GET(MIPI_DBI_NODE);
static const struct mipi_dbi_config dbi_cfg = MIPI_DBI_CONFIG_DT(
    ST7789_NODE,
    SPI_WORD_SET(8) | SPI_OP_MODE_MASTER,
    0
);

static int current_flipped = -1;
static double prev_ax = 0.0, prev_ay = 0.0, prev_az = 0.0;
static bool has_prev = false;

static void imu_rotate_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(imu_rotate_work, imu_rotate_work_handler);

/* MIPI DBI 経由で液晶コントローラの MADCTL (0x36) レジスタを直接書き換える */
static void st7789_set_hw_flip(bool flipped) {
    if (!device_is_ready(mipi_dev)) {
        return;
    }

    uint8_t val = flipped ? 0xE0 : 0x20;
    mipi_dbi_command_write(mipi_dev, &dbi_cfg, 0x36, &val, 1);
}

static void imu_rotate_work_handler(struct k_work *work) {
    const struct device *imu_dev = DEVICE_DT_GET_ONE(st_lsm6dsl);
    struct sensor_value accel[3];

    if (device_is_ready(imu_dev)) {
        if (sensor_sample_fetch(imu_dev) == 0 &&
            sensor_channel_get(imu_dev, SENSOR_CHAN_ACCEL_XYZ, accel) == 0) {
            
            double ax = sensor_value_to_double(&accel[0]);
            double ay = sensor_value_to_double(&accel[1]);
            double az = sensor_value_to_double(&accel[2]);

            /* 1. 振動検知（前回値との加速度変化量で判定し、スリープ中なら復帰イベントを発行） */
            if (has_prev) {
                double diff = fabs(ax - prev_ax) + fabs(ay - prev_ay) + fabs(az - prev_az);
                if (diff > 2.0) {
                    if (zmk_activity_get_state() != ZMK_ACTIVITY_ACTIVE) {
                        raise_zmk_activity_state_changed((struct zmk_activity_state_changed){
                            .state = ZMK_ACTIVITY_ACTIVE
                        });
                    }
                }
            }
            prev_ax = ax;
            prev_ay = ay;
            prev_az = az;
            has_prev = true;

            /* 2. 画面の 180度自動回転判定 */
            int next_flipped = current_flipped;
            if (ax > 3.0) {
                next_flipped = 1;
            } else if (ax < -3.0) {
                next_flipped = 0;
            }

            if (next_flipped != -1 && next_flipped != current_flipped) {
                current_flipped = next_flipped;
                st7789_set_hw_flip(current_flipped == 1);
                lv_obj_invalidate(lv_scr_act());
            }
        }
    }

    k_work_schedule(&imu_rotate_work, K_MSEC(250));
}

static int imu_auto_rotate_init(void) {
    k_work_schedule(&imu_rotate_work, K_SECONDS(1));
    return 0;
}

SYS_INIT(imu_auto_rotate_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

#endif
