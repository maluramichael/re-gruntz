# Gruntz-Engine für Windows XP, macOS (Apple Silicon, nativ) und Linux. Bauen: uv run --no-project python -I tools/build.py (Windows),
# sh tools/build-mac.sh (macOS, docs/macos.md), sh tools/build-linux.sh (Linux, docs/linux.md).
# Windows: Visual Studio 2022 mit Toolset v141_xp (C++17, Windows SDK 7.1A, XP SP3 als Mindestversion), Aufbau wie re-nfsu.
# macOS und Linux: clang und SDL2 über anvil::sdl, ohne Setup.
cmake_minimum_required(VERSION 3.20)
project(gruntz VERSION 0.11.0 LANGUAGES CXX)  # tools/release.py tags v<this>

# RE_CHECK: Prüf-Builds von tools/check.py (Ninja, v143), siehe cmake/ReCheck.cmake.
if(WIN32 AND NOT RE_CHECK AND (NOT CMAKE_GENERATOR_TOOLSET STREQUAL "v141_xp" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4))
  message(FATAL_ERROR "Nur mit -A Win32 -T v141_xp konfigurieren (tools/build.py)")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(WIN32)
  # Statische Runtime: auf XP liegt keine passende VC-Runtime bereit.
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

  # /W4 /WX stehen weiter unten, nach anvil: sie gelten nur für den eigenen Code, anvil setzt seine Warnungen selbst.
  add_compile_options(/utf-8 /EHsc /Zc:threadSafeInit- /Zc:__cplusplus)
  add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0501 WINVER=0x0501 _CRT_SECURE_NO_WARNINGS)
  # XP verlangt Subsystem-Version 5.01 im PE-Kopf, gesetzt je Ziel (app/, tests/).
  include(cmake/ReCheck.cmake)
else()
  # Keine Verschmelzung zu Fused-Multiply-Add: die Gleitkommarechnung bleibt wie bei MSVC x86 (Routen, Gleichlauf).
  add_compile_options(-ffp-contract=off)
endif()

# Gemeinsamer Code der Nachbauten: anvil (https://github.com/maluramichael/anvil), immer auf einem festen Tag, nie auf
# master. Tag anheben: uv run --no-project python -I tools/anvil_bump.py --to latest --cmd "uv run --no-project python -I tools/build.py"
# (das Spiel hat kein ctest). Lokal live gegen einen Checkout: -DFETCHCONTENT_SOURCE_DIR_ANVIL=<pfad>.
# lobby_server/Dockerfile liest den Tag aus der FetchContent_Declare-Zeile.
include(FetchContent)
FetchContent_Declare(anvil GIT_REPOSITORY https://github.com/maluramichael/anvil.git GIT_TAG v0.55.1)
set(ANVIL_BUILD_TESTS OFF)
if(NOT WIN32)
  set(ANVIL_SDL ON)  # Fenster, Ton und Tasten über SDL2 (engine/platform/window_sdl.cpp, engine/audio/audio_device_sdl.cpp)
endif()
FetchContent_MakeAvailable(anvil)

# Warnungen nur für den eigenen Code (add_compile_options gilt für alles, was danach angelegt wird).
if(WIN32)
  add_compile_options(/W4 /WX)
else()
  add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()

if(UNIX AND NOT APPLE)
  include(cmake/LinuxMusic.cmake)
endif()

# Errors of MSVC that clang reports only on request.
include(cmake/ReWarnings.cmake)

# GRUNTZ_VERSION in setup, apps entry, launcher and match report: -DGRUNTZ_VERSION=x.y.z (tools/build.py --version), else
# the tag of HEAD, else dev-<commit>.
include(cmake/Version.cmake)
re_version(gruntz)

add_subdirectory(engine)
add_subdirectory(app)
add_subdirectory(setup)  # outside Windows only the check of the game folder
add_subdirectory(launcher)
add_subdirectory(lobby_server)  # Lobby-Server (Container auf dem Game-Master-Server, docs/module-netz.md)
add_subdirectory(tests)
