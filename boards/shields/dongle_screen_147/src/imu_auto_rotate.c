#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/mipi_dbi.h>
#include <lvgl.h>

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

static void imu_rotate_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(imu_rotate_work, imu_rotate_work_handler);

/* MIPI DBI 経由で ST7789V の MADCTL (0x36) レジスタを直接書き換える */
static void st7789_set_hw_flip(bool flipped) {
    if (!device_is_ready(mipi_dev)) {
        return;
    }

    /* 横長（MV=0x20）を維持したまま、通常(0x60) と 180度反転(0xA0) を切り替え */
    uint8_t val = flipped ? 0xA0 : 0x60;
    mipi_dbi_command_write(mipi_dev, &dbi_cfg, 0x36, &val, 1);
}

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
                current_flipped = next_flipped;
                st7789_set_hw_flip(current_flipped == 1);
                lv_obj_invalidate(lv_scr_act());
            }
        }
    }

    k_work_schedule(&imu_rotate_work, K_SECONDS(1));
}

static int imu_auto_rotate_init(void) {
    /* 起動時の screen_rotate_init の完了後に監視を開始 */
    k_work_schedule(&imu_rotate_work, K_SECONDS(1));
    return 0;
}

SYS_INIT(imu_auto_rotate_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

#endif
