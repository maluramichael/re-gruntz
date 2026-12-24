# Alle Quellen unter engine/ per Glob: parallele Arbeit an Modulen braucht keine gemeinsame Dateiliste.
# Plattformcode steht in Dateien mit festem Namensende, je Plattform bleibt genau eine Umsetzung im Ziel:
#   Windows: window.cpp, audio_device_dsound.cpp, music_player_win32.cpp, file_win32.cpp
#   macOS:   window_sdl.cpp, audio_device_sdl.cpp, music_player_mac.cpp, file_posix.cpp
file(GLOB_RECURSE GRUNTZ_ENGINE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
if(WIN32)
  list(FILTER GRUNTZ_ENGINE_SOURCES EXCLUDE REGEX "(_sdl|_mac|_posix)\\.cpp$")
else()
  list(FILTER GRUNTZ_ENGINE_SOURCES EXCLUDE REGEX "(_win32|_dsound)\\.cpp$|/platform/window\\.cpp$")
endif()
add_library(gruntz_engine STATIC ${GRUNTZ_ENGINE_SOURCES})
target_include_directories(gruntz_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# anvil::core: gemeinsamer Code der Nachbauten (Zeitleiste, Hintergrundmodus, Menü; FetchContent im Wurzel-CMakeLists).
target_link_libraries(gruntz_engine PUBLIC anvil::core)
if(WIN32)
  # gdi32: Bildausgabe per StretchDIBits (engine/platform/window.cpp), auf jedem XP vorhanden.
  target_link_libraries(gruntz_engine PUBLIC gdi32 user32)
  # dsound: Tonausgabe (engine/audio/audio_device_dsound.cpp, DirectSound 8 aus dem SDK 7.1A, auf XP SP3 vorhanden),
  # winmm: MIDI-Ausgabe und timeBeginPeriod (engine/audio/music_player_win32.cpp).
  target_link_libraries(gruntz_engine PUBLIC dsound winmm)
  # ws2_32: Winsock 2 für das Netzspiel (engine/net/tcp.cpp), auf jedem XP vorhanden.
  target_link_libraries(gruntz_engine PUBLIC ws2_32)
else()
  # anvil::sdl: Fenster, Ton, Tasten (engine/platform/window_sdl.cpp, engine/audio/audio_device_sdl.cpp).
  # AudioToolbox: Musik über den DLS-Synthesizer des Systems (engine/audio/music_player_mac.cpp).
  target_link_libraries(gruntz_engine PUBLIC anvil::sdl)
  if(APPLE)
    target_link_libraries(gruntz_engine PUBLIC "-framework AudioToolbox" "-framework CoreAudio")
  endif()
endif()
