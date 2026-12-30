# Alle Quellen unter engine/ per Glob: parallele Arbeit an Modulen braucht keine gemeinsame Dateiliste.
# Plattformcode steht in Dateien mit festem Namensende, je Plattform bleibt genau eine Umsetzung im Ziel:
#   Windows: window.cpp, music_player_win32.cpp
#   macOS:   window_sdl.cpp, music_player_mac.cpp
#   Linux:   as macOS, plus sf2_synth_linux.cpp
file(GLOB_RECURSE GRUNTZ_ENGINE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
if(WIN32)
  list(FILTER GRUNTZ_ENGINE_SOURCES EXCLUDE REGEX "(_sdl|_mac|_posix|_linux)\\.cpp$")
else()
  list(FILTER GRUNTZ_ENGINE_SOURCES EXCLUDE REGEX "_win32\\.cpp$|/platform/window\\.cpp$")
  if(APPLE)
    list(FILTER GRUNTZ_ENGINE_SOURCES EXCLUDE REGEX "_linux\\.cpp$")
  endif()
endif()
add_library(gruntz_engine STATIC ${GRUNTZ_ENGINE_SOURCES})
target_include_directories(gruntz_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# anvil::core: gemeinsamer Code der Nachbauten (Zeitleiste, Hintergrundmodus, Menü; FetchContent im Wurzel-CMakeLists).
target_link_libraries(gruntz_engine PUBLIC anvil::core)
# anvil::audio: WAV files and the mixer (audio/audio_device.h).
target_link_libraries(gruntz_engine PUBLIC anvil::audio)
# anvil::video: the Smacker films (flow/movie_play.h).
target_link_libraries(gruntz_engine PUBLIC anvil::video)
# anvil::lobby: the sender of the anonymous match report (flow/match_reporter.h).
target_link_libraries(gruntz_engine PUBLIC anvil::lobby)
# anvil::lua: the scripts of the mods (scripting/mod_scripts.h). Lua itself: THIRD_PARTY.md.
target_link_libraries(gruntz_engine PUBLIC anvil::lua)
target_compile_definitions(gruntz_engine PRIVATE REGRUNTZ_VERSION="${GRUNTZ_VERSION}")
if(WIN32)
  # gdi32: Bildausgabe per StretchDIBits (engine/platform/window.cpp), auf jedem XP vorhanden.
  target_link_libraries(gruntz_engine PUBLIC gdi32 user32)
  # anvil::win32: the sound output on DirectSound 8 (re/audio_output.h), there on XP SP3.
  target_link_libraries(gruntz_engine PUBLIC anvil::win32)
  # winmm: MIDI-Ausgabe und timeBeginPeriod (engine/audio/music_player_win32.cpp).
  target_link_libraries(gruntz_engine PUBLIC winmm)
  # ws2_32: Winsock 2 für das Netzspiel (engine/net/tcp.cpp), auf jedem XP vorhanden.
  target_link_libraries(gruntz_engine PUBLIC ws2_32)
else()
  # anvil::sdl: Fenster, Ton, Tasten (engine/platform/window_sdl.cpp, re/audio_output.h).
  # AudioToolbox: Musik über den DLS-Synthesizer des Systems (engine/audio/music_player_mac.cpp).
  target_link_libraries(gruntz_engine PUBLIC anvil::sdl)
  # The icon of the game window (Dock on macOS), the same picture as the launcher's. launcher_ui decodes the PNG.
  target_link_libraries(gruntz_engine PRIVATE anvil::launcher_ui)
  anvil_embed(gruntz_engine gruntz_window_icon ${PROJECT_SOURCE_DIR}/launcher/art/icon.png)
  if(APPLE)
    target_link_libraries(gruntz_engine PUBLIC "-framework AudioToolbox" "-framework CoreAudio")
  else()
    # TinySoundFont (cmake/LinuxMusic.cmake), third-party code: SYSTEM keeps our warnings off it.
    target_include_directories(gruntz_engine SYSTEM PRIVATE ${GRUNTZ_TSF_DIR})
  endif()
endif()
