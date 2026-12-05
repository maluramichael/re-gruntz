# Setup für re-gruntz (docs/installer.md, Karte 3353). Bisher nur die Prüfung der Spielfassung, auch für gruntz_test
# (tests/test_setup.cpp); re-gruntz-setup.exe selbst folgt nach re-sacredgold setup/.
add_library(gruntz_setup_check STATIC game_check.cpp game_check.h)
target_include_directories(gruntz_setup_check PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gruntz_setup_check PUBLIC advapi32)
