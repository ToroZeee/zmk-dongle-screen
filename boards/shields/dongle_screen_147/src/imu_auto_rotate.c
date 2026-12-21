#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/drivers/gpio.h>
#include <lvgl.h>

#if IS_ENABLED(CONFIG_LSM6DSL) && DT_HAS_COMPAT_STATUS_OKAY(st_lsm6dsl) && IS_ENABLED(CONFIG_DONGLE_SCREEN_HORIZONTAL)

#define ST7789_NODE DT_CHOSEN(zephyr_display)

static const struct spi_dt_spec lcd_spi = SPI_DT_SPEC_GET(ST7789_NODE, SPI_WORD_SET(8), 0);
static const struct gpio_dt_spec lcd_dc = GPIO_DT_SPEC_GET(ST7789_NODE, cmd_data_gpios);

static int current_flipped = -1;

static void imu_rotate_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(imu_rotate_work, imu_rotate_work_handler);

/* ST7789V の MADCTL (0x36) レジスタを直接書き換えてハードウェアで180度反転 */
static void st7789_set_hw_flip(bool flipped) {
    if (!spi_is_ready_dt(&lcd_spi) || !gpio_is_ready_dt(&lcd_dc)) {
        return;
    }

    uint8_t cmd = 0x36; /* MADCTL コマンド */
    /* 横長（MV=0x20）を維持したまま、通常(MX=0x40) と 180度反転(MY=0x80) を切り替え */
    uint8_t val = flipped ? 0xA0 : 0x60;

    struct spi_buf tx_cmd = { .buf = &cmd, .len = 1 };
    struct spi_buf_set tx_cmd_set = { .buffers = &tx_cmd, .count = 1 };

    struct spi_buf tx_val = { .buf = &val, .len = 1 };
    struct spi_buf_set tx_val_set = { .buffers = &tx_val, .count = 1 };

    /* コマンド送信 (DC = 0) */
    gpio_pin_set_dt(&lcd_dc, 0);
    spi_write_dt(&lcd_spi, &tx_cmd_set);

    /* パラメータ送信 (DC = 1) */
    gpio_pin_set_dt(&lcd_dc, 1);
    spi_write_dt(&lcd_spi, &tx_val_set);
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
