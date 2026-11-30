add_executable(gruntz WIN32 main.cpp)
target_link_libraries(gruntz PRIVATE gruntz_engine)
set_target_properties(gruntz PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01")
