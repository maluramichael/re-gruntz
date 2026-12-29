# re-gruntz-setup.exe: Setup für Tester ohne Build (docs/installer.md, Karte 3353). Bringt gruntz.exe als re-gruntz.exe
# und den Launcher mit (RCDATA), keine Spieldateien. Gleiche XP-Bauweise wie die Engine (v141_xp, statische Runtime). Nach re-sacredgold setup/.
set(GRUNTZ_VERSION "dev" CACHE STRING "Versionsnummer in Setup und Apps-Eintrag (tools/build.py --version)")

# Prüfung der Spielfassung, auch für gruntz_test (tests/test_setup.cpp).
add_library(gruntz_setup_check STATIC game_check.cpp game_check.h)
target_include_directories(gruntz_setup_check PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(NOT WIN32)
  target_sources(gruntz_setup_check PRIVATE sha256.cpp sha256.h)
  target_link_libraries(gruntz_setup_check PRIVATE anvil::launcher_ui)  # UTF-8
  return()  # macOS and Linux need only the check of the game folder, for the launcher
endif()
target_link_libraries(gruntz_setup_check PUBLIC advapi32)

# 2000: Engine (re-gruntz.exe), 2001: Launcher (re-gruntz-launcher.exe, launcher/, docs/launcher.md),
# 2002 bis 2005: Lizenztexte, die neben dem Programm installiert werden (2005: Archivo, die Schrift im Launcher).
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/payload-$<CONFIG>.rc"
     CONTENT "2000 RCDATA \"$<TARGET_FILE:gruntz>\"\n2001 RCDATA \"$<TARGET_FILE:re_gruntz_launcher>\"\n2002 RCDATA \"${PROJECT_SOURCE_DIR}/LICENSE\"\n2003 RCDATA \"${PROJECT_SOURCE_DIR}/NOTICE\"\n2004 RCDATA \"${PROJECT_SOURCE_DIR}/THIRD_PARTY.md\"\n2005 RCDATA \"${anvil_SOURCE_DIR}/third_party/archivo/OFL.txt\"\n")
add_executable(re_gruntz_setup WIN32 setup.cpp setup.rc resource.h setup.manifest
               "${CMAKE_CURRENT_BINARY_DIR}/payload-$<CONFIG>.rc")
add_dependencies(re_gruntz_setup gruntz re_gruntz_launcher)
# setup.rc bettet das Manifest ein; Ninja (tools/check.py) nähme die Quelle sonst ein zweites Mal (CVT1100).
set_source_files_properties(setup.manifest PROPERTIES HEADER_FILE_ONLY ON)
set_target_properties(re_gruntz_setup PROPERTIES OUTPUT_NAME re-gruntz-setup
                      LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01 /MANIFEST:NO /ENTRY:wWinMainCRTStartup")
target_compile_definitions(re_gruntz_setup PRIVATE UNICODE _UNICODE REGRUNTZ_VERSION="${GRUNTZ_VERSION}")
target_link_libraries(re_gruntz_setup PRIVATE gruntz_setup_check shell32 ole32 user32)
