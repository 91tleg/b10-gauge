# The drawing code is shared by every panel driver (see ../panel_spi.h).
set(ST77916_SOURCES st77916.c ../panel_spi.c)

if(COMMAND zephyr_library_named)
  zephyr_library_named(st77916)
  zephyr_library_sources(${ST77916_SOURCES})
  # Every pixel of every frame passes through its byte-swapping loop, so it
  # is built for speed and not for size.
  zephyr_library_compile_options(-O2)
  # See firmware/hal/nrf52/CMakeLists.txt: add_subdirectory from the app
  # runs in Zephyr CMake application mode, so this library misses the
  # automatic dependency on generated headers a real Zephyr module gets.
  if(TARGET zephyr_generated_headers)
    add_dependencies(st77916 zephyr_generated_headers)
  endif()
else()
  add_library(st77916 STATIC ${ST77916_SOURCES})
endif()

target_include_directories(st77916 PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(st77916 PUBLIC display hal)
