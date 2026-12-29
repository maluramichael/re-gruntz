# re-gruntz-launcher, on every system (docs/launcher.md): the launcher of anvil with the controls of this game. Added after setup/
# (GRUNTZ_VERSION, gruntz_setup_check). What the game adds is a library, so that the tests have it.
add_library(gruntz_launcher_model STATIC gruntz.cpp gruntz.h)
target_include_directories(gruntz_launcher_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(gruntz_launcher_model PRIVATE REGRUNTZ_VERSION="${GRUNTZ_VERSION}")
target_link_libraries(gruntz_launcher_model PUBLIC anvil::launcher_ui PRIVATE gruntz_engine gruntz_setup_check)
anvil_embed(gruntz_launcher_model gruntz_title art/title.png)
anvil_embed(gruntz_launcher_model gruntz_lettering art/lettering.png)
anvil_embed(gruntz_launcher_model gruntz_spine art/spine.png)
anvil_embed(gruntz_launcher_model gruntz_icon art/icon.png)

add_executable(re_gruntz_launcher WIN32 main.cpp launcher.rc)
set_target_properties(re_gruntz_launcher PROPERTIES OUTPUT_NAME re-gruntz-launcher)
if(WIN32)
  set_target_properties(re_gruntz_launcher PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01")
endif()
target_link_libraries(re_gruntz_launcher PRIVATE gruntz_launcher_model)
