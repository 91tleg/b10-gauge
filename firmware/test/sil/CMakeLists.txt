# Software in the loop: the real gauge, input, ECU glue and SSM1 session
# against a simulated ECU on a fake serial line, in simulated time. Each test
# is its own program, linked with the fakes in harness.c.
set(SIL_COMMON_SOURCES
  harness.c ../fake_popup.c ../fake_qdec.c
  ../../app/ecu_io.c ../../app/gauge.c ../../app/gauge_flags.c
  ../../app/gauge_info.c ../../app/gauge_input.c ../../app/gauge_number.c
  ../../app/gauge_settings.c ../../app/gauge_sweep.c)

foreach(t boot pages clear sweep persist knob stale line firstrun)
  add_executable(test_sil_${t} test_sil_${t}.c ${SIL_COMMON_SOURCES})
  target_include_directories(test_sil_${t} PRIVATE ../../app ../../hal
                             ../../lib/display ../../lib/ui)
  target_link_libraries(test_sil_${t} PRIVATE ssm1 encoder fmt textfit)
endforeach()

foreach(t boot pages clear knob stale line)
  add_test(NAME sil_${t} COMMAND test_sil_${t})
  set_tests_properties(sil_${t} PROPERTIES LABELS sil)
endforeach()

add_test(NAME sil_line_ident COMMAND test_sil_line ident)
set_tests_properties(sil_line_ident PROPERTIES LABELS sil)

# The same clear with an ECU that goes quiet while it writes its memory: one
# that speaks again late, and one that never does. Each is its own start.
add_test(NAME sil_clear_busy COMMAND test_sil_clear busy)
add_test(NAME sil_clear_gone COMMAND test_sil_clear gone)
set_tests_properties(sil_clear_busy sil_clear_gone PROPERTIES LABELS sil)

# First run, a different ECU and the remembered ECU, each its own start.
add_test(NAME sil_firstrun_fresh COMMAND test_sil_firstrun fresh)
add_test(NAME sil_firstrun_different COMMAND test_sil_firstrun different)
add_test(NAME sil_firstrun_profileonly COMMAND test_sil_firstrun profileonly)
add_test(NAME sil_firstrun_unknown COMMAND test_sil_firstrun unknown)
add_test(NAME sil_firstrun_unknownfirst COMMAND test_sil_firstrun unknownfirst)
add_test(NAME sil_firstrun_same COMMAND test_sil_firstrun same)
add_test(NAME sil_firstrun_holdinfo COMMAND test_sil_firstrun holdinfo)
add_test(NAME sil_firstrun_holddial COMMAND test_sil_firstrun holddial)
set_tests_properties(
  sil_firstrun_fresh sil_firstrun_different sil_firstrun_profileonly
  sil_firstrun_unknown sil_firstrun_unknownfirst sil_firstrun_same
  sil_firstrun_holdinfo sil_firstrun_holddial
  PROPERTIES LABELS sil)

# The sweep's state lasts for the whole run, like a power-up, so its two cases
# are two starts.
add_test(NAME sil_sweep COMMAND test_sil_sweep)
add_test(NAME sil_sweep_theme COMMAND test_sil_sweep theme)
set_tests_properties(sil_sweep sil_sweep_theme PROPERTIES LABELS sil)

# The restart needs two starts of the program. The save is setup for the
# restore, so running the restore alone runs it first, and the restore always
# reads a file the save just wrote.
add_test(NAME sil_persist_save COMMAND test_sil_persist save)
add_test(NAME sil_persist_restore COMMAND test_sil_persist restore)
set_tests_properties(sil_persist_save PROPERTIES FIXTURES_SETUP sil_flash
                     LABELS sil)
set_tests_properties(sil_persist_restore PROPERTIES FIXTURES_REQUIRED sil_flash
                     LABELS sil)

# The real main.c, compiled under another name so the test can call it. The
# fake delay in its loop jumps out after a set time. Each mode is its own start.
set_source_files_properties(../../app/main.c PROPERTIES COMPILE_DEFINITIONS
                            main=app_main)
add_executable(test_sil_main test_sil_main.c ../../app/main.c ${SIL_COMMON_SOURCES})
target_include_directories(test_sil_main PRIVATE ../../app ../../hal
                           ../../lib/display ../../lib/ui
                           ../../boards/nrf52840dk)
target_link_libraries(test_sil_main PRIVATE ssm1 encoder fmt textfit)
add_test(NAME sil_main COMMAND test_sil_main)
add_test(NAME sil_main_nodisplay COMMAND test_sil_main nodisplay)
add_test(NAME sil_main_nouart COMMAND test_sil_main nouart)
set_tests_properties(sil_main sil_main_nodisplay sil_main_nouart
                     PROPERTIES LABELS sil)
