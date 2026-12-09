# gruntz-lobby: Lobby-Server (docs/module-netz.md). Zwei Wege:
#   - im Projekt (Windows, tools/build.ps1): add_subdirectory(lobby_server) aus der obersten CMakeLists.txt, Toolset
#     v141_xp, läuft wie die Engine ab XP.
#   - allein (Linux, Container): make -C lobby_server (Dockerfile), braucht nur g++ mit C++17 und BSD-Sockets.
# Nur engine/net, keine Fremdbibliotheken, keine Windows-Header außer Winsock.
add_executable(gruntz-lobby main.cpp
  ${CMAKE_SOURCE_DIR}/engine/net/lobby.cpp
  ${CMAKE_SOURCE_DIR}/engine/net/lobby_protocol.cpp)
target_include_directories(gruntz-lobby PRIVATE ${CMAKE_SOURCE_DIR}/engine)
if(WIN32)
  target_link_libraries(gruntz-lobby PRIVATE ws2_32)
  set_target_properties(gruntz-lobby PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
endif()
