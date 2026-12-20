#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/sys/reboot.h>
#include <hal/nrf_power.h>
#include <lvgl.h>

#if IS_ENABLED(CONFIG_LSM6DSL) && DT_HAS_COMPAT_STATUS_OKAY(st_lsm6dsl) && IS_ENABLED(CONFIG_DONGLE_SCREEN_HORIZONTAL)

static void imu_rotate_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(imu_rotate_work, imu_rotate_work_handler);

static void imu_rotate_work_handler(struct k_work *work) {
    uint32_t current_reg = nrf_power_gpregret_get(NRF_POWER, 0);
    lv_display_t *disp = lv_display_get_default();

    /* 0xA1（反転向き）が記憶されている場合のみ、LVGL側で180度反転を適用 */
    if (disp != NULL) {
        lv_display_rotation_t target_rot = (current_reg == 0xA1)
            ? LV_DISPLAY_ROTATION_180
            : LV_DISPLAY_ROTATION_0;

        if (lv_display_get_rotation(disp) != target_rot) {
            lv_display_set_rotation(disp, target_rot);
            lv_obj_invalidate(lv_scr_act());
        }
    }

    const struct device *imu_dev = DEVICE_DT_GET_ONE(st_lsm6dsl);
    struct sensor_value accel[3];

    if (device_is_ready(imu_dev)) {
        if (sensor_sample_fetch(imu_dev) == 0 &&
            sensor_channel_get(imu_dev, SENSOR_CHAN_ACCEL_XYZ, accel) == 0) {
            
            double ax = sensor_value_to_double(&accel[0]);
            uint32_t target_reg = current_reg;

            if (ax > 3.0) {
                target_reg = 0xA1; /* 180度反転 */
            } else if (ax < -3.0) {
                target_reg = 0xA0; /* 通常向き（screen_rotate_initのまま） */
            }

            /* 向きが変わった場合のみレジスタに保存してクリーン再起動 */
            if (target_reg != current_reg) {
                nrf_power_gpregret_set(NRF_POWER, 0, target_reg);
                k_sleep(K_MSEC(50));
                sys_reboot(SYS_REBOOT_COLD);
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


