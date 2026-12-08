# west build -b nrf52840dk/nrf52840 firmware/app -d firmware/build
# (sysbuild: builds MCUboot too, see sysbuild.conf)
cmake_minimum_required(VERSION 3.20.0)

if(NOT HAL_CHIP)
  set(HAL_CHIP nrf52)
endif()
if(NOT BSP_BOARD)
  set(BSP_BOARD nrf52840dk)
endif()

# Must be named before find_package(Zephyr).
set(DTC_OVERLAY_FILE ${CMAKE_CURRENT_LIST_DIR}/../bsp/${BSP_BOARD}/board.overlay)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(ssmtron)

# The panel's controller, one per build: gc9a01 (the default, 240 x 240) or
# st77916 (360 x 360), as
# `west build ... -- -DDISPLAY_DRIVER=st77916`. It is read with zephyr_get
# because sysbuild does not hand -D values to the app as plain variables.
zephyr_get(DISPLAY_DRIVER)
if(NOT DISPLAY_DRIVER)
  set(DISPLAY_DRIVER gc9a01)
endif()
if(NOT DISPLAY_DRIVER MATCHES "^(gc9a01|st77916)$")
  message(FATAL_ERROR "DISPLAY_DRIVER must be gc9a01 or st77916")
endif()
# Everything above the driver follows the panel's size (see display.h).
if(DISPLAY_DRIVER STREQUAL "st77916")
  zephyr_compile_definitions(DISPLAY_WIDTH=360u DISPLAY_HEIGHT=360u)
endif()

# Headers are included by their path from firmware/, for example
# "lib/ui/text.h". The per-directory include paths below still serve the
# files that have not moved to that form yet.
zephyr_include_directories(${CMAKE_CURRENT_LIST_DIR}/..)

add_subdirectory(../hal hal)
add_subdirectory(../bsp bsp)
add_subdirectory(../lib/ecu ecu)
add_subdirectory(../lib/ssm1 ssm1)
add_subdirectory(../lib/fmt fmt)
add_subdirectory(../lib/textfit textfit)
add_subdirectory(../lib/display display)
add_subdirectory(../lib/display/${DISPLAY_DRIVER} ${DISPLAY_DRIVER})
add_subdirectory(../lib/ui ui)

target_sources(app PRIVATE main.c ecu_io.c ble_log.c fw_info.c gauge.c gauge_flags.c gauge_info.c gauge_input.c gauge_number.c gauge_settings.c gauge_sweep.c gauge_update.c)
target_link_libraries(app PRIVATE bsp fmt ${DISPLAY_DRIVER} hal ssm1 textfit ui)

# See firmware/hil/: this file is absent from every normal build, not just
# inert, so a production image cannot contain the hang hook by accident.
if(CONFIG_APP_HIL_TEST)
  target_sources(app PRIVATE hil_test.c)
endif()
