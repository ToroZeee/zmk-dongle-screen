#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <hal/nrf_power.h>

static int screen_rotate_init(void) {
    const struct device *display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
    if (!device_is_ready(display)) {
        return -EIO;
    }

    bool flipped = IS_ENABLED(CONFIG_DONGLE_SCREEN_FLIPPED);
    /* IMU による反転状態 (0xA1) が保存されている場合は向きを逆転させる */
    if (nrf_power_gpregret_get(NRF_POWER, 0) == 0xA1) {
        flipped = !flipped;
    }

    int ret;
#ifdef CONFIG_DONGLE_SCREEN_HORIZONTAL
    ret = display_set_orientation(display, flipped ? DISPLAY_ORIENTATION_ROTATED_90 : DISPLAY_ORIENTATION_ROTATED_270);
#else
    ret = display_set_orientation(display, flipped ? DISPLAY_ORIENTATION_NORMAL : DISPLAY_ORIENTATION_ROTATED_180);
#endif

    return (ret < 0) ? ret : 0;
}

SYS_INIT(screen_rotate_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
