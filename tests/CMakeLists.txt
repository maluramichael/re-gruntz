# Ein Testprogramm aus allen tests/test_*.cpp. Jede Datei registriert ihre Fälle mit GRUNTZ_TEST (check.h).
file(GLOB GRUNTZ_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
# Parser der Engine und Logik des Launchers für test_launcher.cpp.
add_executable(gruntz_test ${GRUNTZ_TEST_SOURCES} ../app/options.cpp ../launcher/launcher_logic.cpp)
target_include_directories(gruntz_test PRIVATE ../app ../launcher)
target_link_libraries(gruntz_test PRIVATE gruntz_engine gruntz_setup_check)
# Konsolenprogramm, Subsystem-Version 5.01 für XP.
set_target_properties(gruntz_test PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
# ASan (tools/check.ps1) reicht mit Spieldaten nicht in 2 GB Adressraum: Redzones und Schattenspeicher neben den
# eingeblendeten Archiven (REZ 77 MB, VRZ 91 MB), "Datei nicht einblendbar" und dann Abbruch. Nur dieser Prüf-Build.
if(RE_CHECK STREQUAL "asan")
  target_link_options(gruntz_test PRIVATE /LARGEADDRESSAWARE)
endif()
