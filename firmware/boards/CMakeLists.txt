# The board's devicetree overlay (boards/<board>/board.overlay) has to be named
# before find_package(Zephyr), so the app sets DTC_OVERLAY_FILE itself.
if(NOT APP_BOARD OR NOT EXISTS ${CMAKE_CURRENT_LIST_DIR}/${APP_BOARD}/board.h)
  message(FATAL_ERROR "APP_BOARD='${APP_BOARD}' has no boards/${APP_BOARD}/board.h")
endif()

add_library(board INTERFACE)
target_include_directories(board INTERFACE ${CMAKE_CURRENT_LIST_DIR}/${APP_BOARD})
target_link_libraries(board INTERFACE hal)
