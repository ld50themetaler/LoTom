if(CONFIG_SHIELD_LOTOM_L OR CONFIG_SHIELD_LOTOM_R)
  target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_sources(app PRIVATE
    src/lotom_tb_cpi_relay.c
    src/xiao_qspi_dpd.c
  )
  if(CONFIG_SHIELD_LOTOM_L)
    target_sources(app PRIVATE
      src/input_processor_trackball_accel.c
      src/studio_ble_prospector_bridge.c
    )
    if(CONFIG_SHIELD_DONGLE_DISPLAY AND CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM)
      target_include_directories(app PRIVATE
        ${ZEPHYR_ZMK_DONGLE_DISPLAY_MODULE_DIR}/boards/shields/dongle_display
      )
      target_sources(app PRIVATE
        src/lotom_dongle_status_screen.c
      )
      zephyr_ld_options(
        -Wl,--wrap=zmk_widget_bongo_cat_init
        -Wl,--wrap=zmk_widget_layer_status_init
        -Wl,--wrap=zmk_widget_dongle_battery_status_init
      )
    endif()
  endif()
endif()
