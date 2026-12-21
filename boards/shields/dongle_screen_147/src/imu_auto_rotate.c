#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/mipi_dbi.h>
#include <zephyr/drivers/i2c.h>
#include <lvgl.h>

#if IS_ENABLED(CONFIG_LSM6DSL) && DT_HAS_COMPAT_STATUS_OKAY(st_lsm6dsl) && IS_ENABLED(CONFIG_DONGLE_SCREEN_HORIZONTAL)

#define ST7789_NODE DT_CHOSEN(zephyr_display)
#define MIPI_DBI_NODE DT_PARENT(ST7789_NODE)
#define IMU_NODE DT_INST(0, st_lsm6dsl)

static const struct device *mipi_dev = DEVICE_DT_GET(MIPI_DBI_NODE);
static const struct mipi_dbi_config dbi_cfg = MIPI_DBI_CONFIG_DT(
    ST7789_NODE,
    SPI_WORD_SET(8) | SPI_OP_MODE_MASTER,
    0
);
static const struct i2c_dt_spec imu_i2c = I2C_DT_SPEC_GET(IMU_NODE);

static int current_flipped = -1;

static void imu_rotate_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(imu_rotate_work, imu_rotate_work_handler);

/* LSM6DS3TR-C のハードウェア振動検知（Wake-up）を INT1 ピンへ出力する設定 */
static void imu_enable_wakeup_interrupt(void) {
    if (!i2c_is_ready_dt(&imu_i2c)) {
        return;
    }

    /* 1. TAP_CFG (0x58): 基本割り込み機能を有効化 (INTERRUPTS_ENABLE = 0x80) */
    i2c_reg_write_byte_dt(&imu_i2c, 0x58, 0x80);

    /* 2. WAKE_UP_THS (0x5B): 振動の感度しきい値 (0x02 = 約62.5mgの軽い振動で反応) */
    /*    ※敏感すぎる場合は 0x03 や 0x04 に上げると鈍感になります */
    i2c_reg_write_byte_dt(&imu_i2c, 0x5B, 0x02);

    /* 3. WAKE_UP_DUR (0x5C): 継続時間 0 (即座に反応) */
    i2c_reg_write_byte_dt(&imu_i2c, 0x5C, 0x00);

    /* 4. MD1_CFG (0x5E): Wake-up イベントを INT1 ピン (D14 = P1.14) にルーティング (0x20) */
    i2c_reg_write_byte_dt(&imu_i2c, 0x5E, 0x20);
}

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

    k_work_schedule(&imu_rotate_work, K_SECONDS(1));
}

static int imu_auto_rotate_init(void) {
    imu_enable_wakeup_interrupt();
    k_work_schedule(&imu_rotate_work, K_SECONDS(1));
    return 0;
}

SYS_INIT(imu_auto_rotate_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

#endif
