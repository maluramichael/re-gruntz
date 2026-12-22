# Eigenes Werkzeug zum Finden der Wege (Karte 3544), nicht Teil des normalen Builds:
#   cmake -S tools/route -B .local/build-route -A Win32
#   cmake --build .local/build-route --config Release
# macOS (clang, docs/macos.md):
#   cmake -S tools/route -B .local/build-route -DCMAKE_BUILD_TYPE=Release && cmake --build .local/build-route --parallel
cmake_minimum_required(VERSION 3.20)
project(gruntz_route LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
  add_compile_options(/W4 /utf-8 /EHsc)
  add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
else()
  # Same floating point as the game itself (root CMakeLists), otherwise routes drift.
  add_compile_options(-ffp-contract=off -Wall -Wextra -Wno-unused-parameter)
endif()
# anvil auf demselben Tag wie das Spiel (Wurzel-CMakeLists).
file(STRINGS ../../CMakeLists.txt anvil_line REGEX "^FetchContent_Declare.anvil")
string(REGEX MATCH "GIT_TAG +([^ )]+)" anvil_match "${anvil_line}")
include(FetchContent)
FetchContent_Declare(anvil GIT_REPOSITORY https://github.com/maluramichael/anvil.git GIT_TAG ${CMAKE_MATCH_1})
set(ANVIL_BUILD_TESTS OFF)
if(NOT WIN32)
  set(ANVIL_SDL ON)  # gruntz_engine links anvil::sdl there
endif()
FetchContent_MakeAvailable(anvil)
add_subdirectory(../../engine engine)
add_executable(route_dump dump.cpp)
target_link_libraries(route_dump PRIVATE gruntz_engine)
add_executable(route_search search.cpp)
target_link_libraries(route_search PRIVATE gruntz_engine)

# Checks against the own game data: cmake ... -DGRUNTZ_GAME_DIR=<folder with GRUNTZ.REZ>, then ctest --test-dir <build>
set(GRUNTZ_GAME_DIR "" CACHE PATH "Game data for the checks, empty: no checks")
if(GRUNTZ_GAME_DIR)
  enable_testing()
  foreach(check 25_cross_rests 30_reach_trap)
    string(SUBSTRING ${check} 0 2 level)
    add_test(NAME ${check} COMMAND route_search ${GRUNTZ_GAME_DIR} ${level} -play
             ${CMAKE_CURRENT_SOURCE_DIR}/checks/${check}.txt)
  endforeach()
endif()
