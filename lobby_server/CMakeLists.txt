# gruntz-lobby: Lobby-Server (docs/module-netz.md). Zwei Wege:
#   - im Projekt (Windows, tools/build.py): add_subdirectory(lobby_server) aus der obersten CMakeLists.txt, Toolset
#     v141_xp, läuft wie die Engine ab XP.
#   - allein (Linux, Container): make -C lobby_server (Dockerfile), braucht nur g++ mit C++17 und BSD-Sockets.
# Server frame (anvil::lobby) and packets (re/lobby_protocol.h) come from anvil, the adapter of the game is engine/net/lobby.*.
add_executable(gruntz-lobby main.cpp
  ${CMAKE_SOURCE_DIR}/engine/net/lobby.cpp)
target_include_directories(gruntz-lobby PRIVATE ${CMAKE_SOURCE_DIR}/engine)
target_link_libraries(gruntz-lobby PRIVATE anvil::lobby)
if(WIN32)
  set_target_properties(gruntz-lobby PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
endif()
