# west build -b nrf52840dk/nrf52840 firmware/app -d firmware/build
# The STM32F411 builds need ST's driver module too, and this board needs
# -DBOARD_ROOT=<repo>/firmware for its board definition (see README.md).
cmake_minimum_required(VERSION 3.20.0)

# west's -b picks the chip's HAL folder and the board's pins and settings. The
# files have to be named before the full find_package(Zephyr) below, and
# sysbuild makes BOARD readable only once these two modules have loaded.
find_package(Zephyr REQUIRED COMPONENTS extensions basic_settings
             HINTS $ENV{ZEPHYR_BASE})
zephyr_get(BOARD)
if(BOARD MATCHES "^nrf52840dk")
  set(HAL_CHIP nrf52)
  set(APP_BOARD nrf52840dk)
elseif(BOARD MATCHES "^nucleo_f411re")
  set(HAL_CHIP stm32f4)
  set(APP_BOARD nucleo_f411re)
elseif(BOARD MATCHES "^f411")
  set(HAL_CHIP stm32f4)
  set(APP_BOARD f411)
  set(DISPLAY_DRIVER_DEFAULT st77916)
else()
  message(FATAL_ERROR
          "BOARD='${BOARD}' is not nrf52840dk, nucleo_f411re or f411")
endif()

# board.conf adds what only that board needs to prj.conf.
set(APP_BOARD_DIR ${CMAKE_CURRENT_LIST_DIR}/../boards/${APP_BOARD})
set(DTC_OVERLAY_FILE ${APP_BOARD_DIR}/board.overlay)
set(CONF_FILE ${CMAKE_CURRENT_LIST_DIR}/prj.conf ${APP_BOARD_DIR}/board.conf)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(b10_gauge)

# The panel's controller, one per build: gc9a01 (240 x 240, the default) or
# st77916 (360 x 360, the default on the F411 board), as
# `west build ... -- -DDISPLAY_DRIVER=st77916`. It is read with zephyr_get
# because sysbuild does not hand -D values to the app as plain variables.
zephyr_get(DISPLAY_DRIVER)
if(NOT DISPLAY_DRIVER)
  if(DISPLAY_DRIVER_DEFAULT)
    set(DISPLAY_DRIVER ${DISPLAY_DRIVER_DEFAULT})
  else()
    set(DISPLAY_DRIVER gc9a01)
  endif()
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
add_subdirectory(../boards boards)
add_subdirectory(../lib/ecu ecu)
add_subdirectory(../lib/ecu/ssm1 ssm1)
add_subdirectory(../lib/fmt fmt)
add_subdirectory(../lib/textfit textfit)
add_subdirectory(../lib/display display)
add_subdirectory(../lib/display/${DISPLAY_DRIVER} ${DISPLAY_DRIVER})
add_subdirectory(../lib/ui ui)
add_subdirectory(../lib/encoder encoder)

target_sources(app PRIVATE main.c ecu_io.c fw_info.c gauge.c gauge_flags.c gauge_info.c gauge_input.c gauge_number.c gauge_settings.c gauge_sweep.c)
target_link_libraries(app PRIVATE board encoder fmt ${DISPLAY_DRIVER} hal ssm1 textfit ui)

# See firmware/hil/: this file is absent from every normal build, not just
# inert, so a production image cannot contain the hang hook by accident.
if(CONFIG_APP_HIL_TEST)
  target_sources(app PRIVATE hil_test.c)
endif()
