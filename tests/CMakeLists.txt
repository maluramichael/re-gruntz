# Ein Testprogramm aus allen tests/test_*.cpp. Jede Datei registriert ihre Fälle mit GRUNTZ_TEST (check.h).
file(GLOB GRUNTZ_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
add_executable(gruntz_test ${GRUNTZ_TEST_SOURCES})
target_link_libraries(gruntz_test PRIVATE gruntz_engine gruntz_setup_check)
# Konsolenprogramm, Subsystem-Version 5.01 für XP.
set_target_properties(gruntz_test PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
