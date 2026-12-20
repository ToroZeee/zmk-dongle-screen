#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/display.h>
#include <lvgl.h>

#if IS_ENABLED(CONFIG_LSM6DSL) && DT_HAS_COMPAT_STATUS_OKAY(st_lsm6dsl) && IS_ENABLED(CONFIG_DONGLE_SCREEN_HORIZONTAL)

static int current_flipped = -1;

static void imu_rotate_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(imu_rotate_work, imu_rotate_work_handler);

/* 画面全体を黒で塗りつぶしてVRAMのゴミを完全に消去する関数 */
static void clear_display_vram(const struct device *disp_dev) {
    struct display_capabilities cap;
    display_get_capabilities(disp_dev, &cap);

    /* 1行分の黒ピクセルバッファ（RGB565: 320px * 2byte = 640byte） */
    static uint8_t black_line[320 * 2] = {0};
    struct display_buffer_descriptor desc = {
        .buf_size = cap.x_resolution * 2,
        .width = cap.x_resolution,
        .height = 1,
        .pitch = cap.x_resolution,
    };

    for (uint16_t y = 0; y < cap.y_resolution; y++) {
        display_write(disp_dev, 0, y, &desc, black_line);
    }
}

static void imu_rotate_work_handler(struct k_work *work) {
    const struct device *imu_dev = DEVICE_DT_GET_ONE(st_lsm6dsl);
    const struct device *disp_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
    struct sensor_value accel[3];

    if (device_is_ready(imu_dev) && device_is_ready(disp_dev)) {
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
                enum display_orientation ori = current_flipped
                    ? DISPLAY_ORIENTATION_ROTATED_90
                    : DISPLAY_ORIENTATION_ROTATED_270;

                display_blanking_on(disp_dev);
                display_set_orientation(disp_dev, ori);
                /* 新しい向きでVRAM全体を黒で完全にクリア */
                clear_display_vram(disp_dev);
                lv_obj_invalidate(lv_scr_act());
                lv_refr_now(NULL);
                display_blanking_off(disp_dev);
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

