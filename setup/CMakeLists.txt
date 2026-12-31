# The check of the game folder, for the setup, the launcher on every system and gruntz_test.
add_library(gruntz_setup_check STATIC game_check.cpp game_check.h)
target_include_directories(gruntz_setup_check PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gruntz_setup_check PRIVATE anvil::core)
if(NOT WIN32)
  return()
endif()

# re-gruntz-setup.exe on anvil::setup (docs/installer.md): our two programs and the licence texts, no game data. NAME is
# also the Apps entry that engine and launcher read. tools/build_setup.py lists the same files for the portable zip.
anvil_add_setup(re_gruntz_setup NAME re-gruntz VERSION ${GRUNTZ_VERSION}
  ENGINE gruntz ENGINE_NAME re-gruntz.exe
  LAUNCHER re_gruntz_launcher LAUNCHER_NAME re-gruntz-launcher.exe
  FILES "${PROJECT_SOURCE_DIR}/LICENSE=LICENSE.txt" "${PROJECT_SOURCE_DIR}/NOTICE=NOTICE.txt"
    "${PROJECT_SOURCE_DIR}/THIRD_PARTY.md=THIRD_PARTY.txt"
    "${anvil_SOURCE_DIR}/third_party/archivo/OFL.txt=OFL-Archivo.txt"
  ICON "${PROJECT_SOURCE_DIR}/app/gruntz.ico" SOURCES setup.cpp)
target_include_directories(re_gruntz_setup PRIVATE ${PROJECT_SOURCE_DIR}/engine)  # core/wide_win32.h, only the header
target_link_libraries(re_gruntz_setup PRIVATE gruntz_setup_check)
