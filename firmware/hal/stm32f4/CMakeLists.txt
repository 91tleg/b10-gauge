zephyr_library_named(hal_stm32f4)
zephyr_library_sources(hal_gpio.c hal_log.c hal_nvm.c hal_qdec.c hal_spi.c hal_time.c hal_uart.c hal_wdt.c)
target_include_directories(hal_stm32f4 PUBLIC ${CMAKE_CURRENT_LIST_DIR}/..)

# See firmware/hal/nrf52/CMakeLists.txt: without this a parallel build can
# compile these before Zephyr's generated headers exist.
if(TARGET zephyr_generated_headers)
  add_dependencies(hal_stm32f4 zephyr_generated_headers)
endif()
