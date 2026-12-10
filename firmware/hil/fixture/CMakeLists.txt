cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(b10_hil_fixture)

# The hash goes into the VERSION reply, so a report says which fixture ran.
execute_process(COMMAND git -C ${CMAKE_CURRENT_LIST_DIR} describe --always --dirty
                OUTPUT_VARIABLE FIXTURE_BUILD
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET)
if(NOT FIXTURE_BUILD)
  set(FIXTURE_BUILD unknown)
endif()

zephyr_include_directories(${CMAKE_CURRENT_LIST_DIR}/../..)
target_sources(app PRIVATE main.c sim_core.c)
target_compile_definitions(app PRIVATE FIXTURE_BUILD="${FIXTURE_BUILD}")
