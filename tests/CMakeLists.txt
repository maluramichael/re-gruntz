# Ein Testprogramm aus allen tests/test_*.cpp. Jede Datei registriert ihre Fälle mit GRUNTZ_TEST (check.h).
file(GLOB GRUNTZ_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
if(WIN32)
  list(FILTER GRUNTZ_TEST_SOURCES EXCLUDE REGEX "(_linux|_sdl)\\.cpp$")
  # Parser der Engine und das Modell des Launchers für test_launcher.cpp.
  add_executable(gruntz_test ${GRUNTZ_TEST_SOURCES} ../app/options.cpp)
  target_include_directories(gruntz_test PRIVATE ../app)
  target_link_libraries(gruntz_test PRIVATE gruntz_engine gruntz_setup_check gruntz_launcher_model anvil::lobby
                                            anvil::setup)
  # Konsolenprogramm, Subsystem-Version 5.01 für XP.
  set_target_properties(gruntz_test PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
else()
  # macOS and Linux: without the cases that check Win32 (window messages, setup) and the comparison with the recordings
  # of the original, which only the Windows machine has. All others run here as they do there.
  list(FILTER GRUNTZ_TEST_SOURCES EXCLUDE REGEX "/(test_display|test_hotkeys|test_setup|test_showcase|test_original|test_original_walk)\\.cpp$")
  if(APPLE)
    list(FILTER GRUNTZ_TEST_SOURCES EXCLUDE REGEX "_linux\\.cpp$")
  endif()
  add_executable(gruntz_test ${GRUNTZ_TEST_SOURCES} ../app/options.cpp)
  target_include_directories(gruntz_test PRIVATE ../app)
  target_link_libraries(gruntz_test PRIVATE gruntz_engine gruntz_setup_check gruntz_launcher_model anvil::lobby)
  # tests/test_launcher_program.cpp starts both. They are looked for beside the test: CMAKE_RUNTIME_OUTPUT_DIRECTORY.
  add_dependencies(gruntz_test re_gruntz_launcher gruntz)
endif()
re_reserve_windows_names(gruntz_test)
