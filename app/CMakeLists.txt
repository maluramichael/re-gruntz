add_executable(gruntz WIN32 main.cpp options.cpp preview.cpp showcase.cpp recorder.cpp audio_sink.cpp app.h audio_sink.h recorder.h gruntz.rc)
target_link_libraries(gruntz PRIVATE gruntz_engine)
set_target_properties(gruntz PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01")
