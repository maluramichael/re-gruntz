# Ein Testprogramm aus allen tests/test_*.cpp. Jede Datei registriert ihre Fälle mit GRUNTZ_TEST (check.h).
file(GLOB GRUNTZ_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
if(WIN32)
  list(FILTER GRUNTZ_TEST_SOURCES EXCLUDE REGEX "_linux\\.cpp$")
  # Parser der Engine und das Modell des Launchers für test_launcher.cpp.
  add_executable(gruntz_test ${GRUNTZ_TEST_SOURCES} ../app/options.cpp)
  target_include_directories(gruntz_test PRIVATE ../app)
  target_link_libraries(gruntz_test PRIVATE gruntz_engine gruntz_setup_check gruntz_launcher_model anvil::lobby)
  # Konsolenprogramm, Subsystem-Version 5.01 für XP.
  set_target_properties(gruntz_test PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
else()
  # macOS: ohne die Fälle, die Win32 prüfen (Fenster per Fensternachricht, Launcher, Setup, Vergleich mit den Aufnahmen
  # des Originals, die es nur auf dem Windows-Rechner gibt). Der Rest der Fälle läuft hier wie dort.
  list(FILTER GRUNTZ_TEST_SOURCES EXCLUDE REGEX "/(test_display|test_hotkeys|test_launcher|test_setup|test_showcase|test_original|test_original_walk)\\.cpp$|/mem_limit\\.h$")
  if(APPLE)
    list(FILTER GRUNTZ_TEST_SOURCES EXCLUDE REGEX "_linux\\.cpp$")
  endif()
  add_executable(gruntz_test ${GRUNTZ_TEST_SOURCES} ../app/options.cpp)
  target_include_directories(gruntz_test PRIVATE ../app)
  target_link_libraries(gruntz_test PRIVATE gruntz_engine anvil::lobby)
endif()
re_reserve_windows_names(gruntz_test)
