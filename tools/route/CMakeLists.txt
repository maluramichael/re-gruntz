# Eigenes Werkzeug zum Finden der Wege (Karte 3544), nicht Teil des normalen Builds:
#   cmake -S tools/route -B .local/build-route -A Win32
#   cmake --build .local/build-route --config Release
cmake_minimum_required(VERSION 3.20)
project(gruntz_route LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(/W4 /utf-8 /EHsc)
add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
# anvil auf demselben Tag wie das Spiel (Wurzel-CMakeLists).
file(STRINGS ../../CMakeLists.txt anvil_line REGEX "^FetchContent_Declare.anvil")
string(REGEX MATCH "GIT_TAG +([^ )]+)" anvil_match "${anvil_line}")
include(FetchContent)
FetchContent_Declare(anvil GIT_REPOSITORY https://github.com/maluramichael/anvil.git GIT_TAG ${CMAKE_MATCH_1})
set(ANVIL_BUILD_TESTS OFF)
FetchContent_MakeAvailable(anvil)
add_subdirectory(../../engine engine)
add_executable(route_dump dump.cpp)
target_link_libraries(route_dump PRIVATE gruntz_engine)
add_executable(route_search search.cpp)
target_link_libraries(route_search PRIVATE gruntz_engine)
