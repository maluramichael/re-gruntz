# Alle Quellen unter engine/ per Glob: parallele Arbeit an Modulen braucht keine gemeinsame Dateiliste.
file(GLOB_RECURSE GRUNTZ_ENGINE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
add_library(gruntz_engine STATIC ${GRUNTZ_ENGINE_SOURCES})
target_include_directories(gruntz_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# anvil::core: gemeinsamer Code der Nachbauten (Zeitleiste, Hintergrundmodus, Menü; FetchContent im Wurzel-CMakeLists).
target_link_libraries(gruntz_engine PUBLIC anvil::core)
# gdi32: Bildausgabe per StretchDIBits (engine/platform/window.cpp), auf jedem XP vorhanden.
target_link_libraries(gruntz_engine PUBLIC gdi32 user32)
# dsound: Tonausgabe (engine/audio/audio_device.cpp, DirectSound 8 aus dem SDK 7.1A, auf XP SP3 vorhanden),
# winmm: MIDI-Ausgabe und timeBeginPeriod (engine/audio/music_player.cpp).
target_link_libraries(gruntz_engine PUBLIC dsound winmm)
# ws2_32: Winsock 2 für das Netzspiel (engine/net/tcp.cpp), auf jedem XP vorhanden.
target_link_libraries(gruntz_engine PUBLIC ws2_32)
