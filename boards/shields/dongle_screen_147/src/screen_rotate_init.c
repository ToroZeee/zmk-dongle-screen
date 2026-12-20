#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <hal/nrf_power.h>

static int screen_rotate_init(void) {
    const struct device *display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
    if (!device_is_ready(display)) {
        return -EIO;
    }

    uint32_t reg = nrf_power_gpregret_get(NRF_POWER, 0);
    enum display_orientation ori;

#ifdef CONFIG_DONGLE_SCREEN_HORIZONTAL
    if (reg == 0xA1) {
        ori = DISPLAY_ORIENTATION_ROTATED_90;  /* 180度反転 */
    } else if (reg == 0xA0) {
        ori = DISPLAY_ORIENTATION_ROTATED_270; /* 通常向き */
    } else {
        /* 初回起動時（GPREGRET未設定時）のデフォルト */
#ifdef CONFIG_DONGLE_SCREEN_FLIPPED
        ori = DISPLAY_ORIENTATION_ROTATED_90;
#else
        ori = DISPLAY_ORIENTATION_ROTATED_270;
#endif
    }
#else
    ori = DISPLAY_ORIENTATION_NORMAL;
#endif

    return display_set_orientation(display, ori);
}

SYS_INIT(screen_rotate_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
