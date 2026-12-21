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
static bool imu_wakeup_configured = false;

static void imu_rotate_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(imu_rotate_work, imu_rotate_work_handler);

/* LSM6DS3TR-C のハードウェア振動検知（Wake-up）を INT1 ピンへ出力する設定 */
static void imu_enable_wakeup_interrupt(void) {
    if (imu_wakeup_configured || !i2c_is_ready_dt(&imu_i2c)) {
        return;
    }

    /* 1. TAP_CFG (0x58): 割り込み有効(0x80) + 重力除去ハイパスフィルタ有効(0x10) = 0x90 */
    i2c_reg_write_byte_dt(&imu_i2c, 0x58, 0x90);

    /* 2. WAKE_UP_THS (0x5B): 振動感度しきい値 (0x02 = 軽い振動 / 鈍感にするなら 0x04) */
    i2c_reg_write_byte_dt(&imu_i2c, 0x5B, 0x02);

    /* 3. WAKE_UP_DUR (0x5C): 継続時間 0 (即座に反応) */
    i2c_reg_write_byte_dt(&imu_i2c, 0x5C, 0x00);

    /* 4. MD1_CFG (0x5E): Wake-up イベントを INT1 ピン (D14 = P1.00) に出力 (0x20) */
    i2c_reg_write_byte_dt(&imu_i2c, 0x5E, 0x20);

    imu_wakeup_configured = true;
}

/* MIPI DBI 経由で液晶コントローラの MADCTL (0x36) レジスタを直接書き換える */
static void st7789_set_hw_flip(bool flipped) {
    if (!device_is_ready(mipi_dev)) {
        return;
    }

    /* 正像（ミラーなし）のまま通常時と180度回転時の向きを一致させる */
    uint8_t val = flipped ? 0xE0 : 0x20;
    mipi_dbi_command_write(mipi_dev, &dbi_cfg, 0x36, &val, 1);
}

static void imu_rotate_work_handler(struct k_work *work) {
    /* Zephyrドライバの初期化完了後に一度だけWake-up割り込みレジスタを書き込む */
    imu_enable_wakeup_interrupt();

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
    /* 起動時の screen_rotate_init とセンサー初期化完了後に監視を開始 */
    k_work_schedule(&imu_rotate_work, K_SECONDS(1));
    return 0;
}

SYS_INIT(imu_auto_rotate_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

#endif
