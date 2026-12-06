# re-gruntz-launcher.exe: Startfenster (HANDBUCH.md Abschnitt 11, docs/launcher.md): Gruntz-Ordner, Einstellungen, Play.
# Nach setup/ eingebunden (GRUNTZ_VERSION, gruntz_setup_check).
add_executable(re_gruntz_launcher WIN32 launcher.cpp launcher_logic.cpp launcher_logic.h launcher_resource.h launcher.rc launcher.manifest)
# launcher.rc bettet das Manifest ein; Ninja (tools/check.ps1) nähme die Quelle sonst ein zweites Mal (CVT1100).
set_source_files_properties(launcher.manifest PROPERTIES HEADER_FILE_ONLY ON)
set_target_properties(re_gruntz_launcher PROPERTIES OUTPUT_NAME re-gruntz-launcher
                      LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01 /MANIFEST:NO /ENTRY:wWinMainCRTStartup")
target_compile_definitions(re_gruntz_launcher PRIVATE UNICODE _UNICODE REGRUNTZ_VERSION="${GRUNTZ_VERSION}")
target_link_libraries(re_gruntz_launcher PRIVATE gruntz_engine gruntz_setup_check comctl32 shell32 ole32)
