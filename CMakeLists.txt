zephyr_include_directories(include)
zephyr_library()

if(CONFIG_SHIELD_DONGLE_SCREEN OR CONFIG_SHIELD_DONGLE_SCREEN_147 OR CONFIG_SHIELD_DONGLE_SCREEN_096)

        add_subdirectory(${ZEPHYR_CURRENT_MODULE_DIR}/drivers/display)

endif()