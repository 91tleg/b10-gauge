set(ENCODER_SOURCES encoder.c)

if(COMMAND zephyr_library_named)
  zephyr_library_named(encoder)
  zephyr_library_sources(${ENCODER_SOURCES})
  # See firmware/hal/nrf52/CMakeLists.txt: add_subdirectory from the app
  # runs in Zephyr CMake application mode, so this library misses the
  # automatic dependency on generated headers a real Zephyr module gets.
  if(TARGET zephyr_generated_headers)
    add_dependencies(encoder zephyr_generated_headers)
  endif()
else()
  add_library(encoder STATIC ${ENCODER_SOURCES})
endif()

target_include_directories(encoder PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../..)
