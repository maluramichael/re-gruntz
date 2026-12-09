# Gruntz-Engine für Windows XP. Bauen: pwsh -File tools/build.ps1
# Visual Studio 2022 mit Toolset v141_xp (C++17, Windows SDK 7.1A, XP SP3 als Mindestversion), Aufbau wie re-nfsu.
cmake_minimum_required(VERSION 3.20)
project(gruntz LANGUAGES CXX)

# RE_CHECK: Prüf-Builds von tools/check.ps1 (Ninja, v143), siehe cmake/ReCheck.cmake.
if(NOT RE_CHECK AND (NOT CMAKE_GENERATOR_TOOLSET STREQUAL "v141_xp" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4))
  message(FATAL_ERROR "Nur mit -A Win32 -T v141_xp konfigurieren (tools/build.ps1)")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Statische Runtime: auf XP liegt keine passende VC-Runtime bereit.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_compile_options(/W4 /WX /utf-8 /EHsc /Zc:threadSafeInit- /Zc:__cplusplus)
add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0501 WINVER=0x0501 _CRT_SECURE_NO_WARNINGS)
# XP verlangt Subsystem-Version 5.01 im PE-Kopf, gesetzt je Ziel (app/, tests/).
include(cmake/ReCheck.cmake)

add_subdirectory(engine)
add_subdirectory(app)
add_subdirectory(setup)
add_subdirectory(launcher)
add_subdirectory(common)  # gemeinsamer Code der re-Projekte (nur re_lobby wird gebaut, der Rest bei Bedarf)
add_subdirectory(lobby_server)  # Lobby-Server (Container auf dem Game-Master-Server, docs/module-netz.md)
add_subdirectory(tests)
