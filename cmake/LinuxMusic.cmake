# Linux has no synthesizer of the system (Windows: midiOut, macOS: the DLS synthesizer of Apple). The build fetches one
# and its sounds, both pinned by checksum, so the player installs nothing and looks for nothing:
#   TinySoundFont (MIT), one header: https://github.com/schellingb/TinySoundFont
#   TimGM6mb.sf2 (GPL-2), a General MIDI SoundFont of 6 MB by Tim Brechbill, as Debian and Ubuntu ship it
# Licences: THIRD_PARTY.md. Neither file is in this repository.
set(GRUNTZ_TSF_DIR ${PROJECT_BINARY_DIR}/tinysoundfont)
file(DOWNLOAD
     https://raw.githubusercontent.com/schellingb/TinySoundFont/a3621a19c6504885cd9583e6e26c35bc954fc8ec/tsf.h
     ${GRUNTZ_TSF_DIR}/tsf.h
     EXPECTED_HASH SHA256=70d55963c98f60ebb81518eaa1f25d46888d5180eb5f5289fd6b74ffc177d197)

if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
set(timgm6mb_file timgm6mb-soundfont/timgm6mb-soundfont_1.3.orig.tar.gz)
FetchContent_Declare(timgm6mb
  URL https://deb.debian.org/debian/pool/main/t/${timgm6mb_file}
      http://archive.ubuntu.com/ubuntu/pool/universe/t/${timgm6mb_file}
  URL_HASH SHA256=af8f3a00e416dfb262bcaa904a1c84df04a51b72bbc1313aed012bc754bdf99b)
FetchContent_MakeAvailable(timgm6mb)

# The game and its tests look for the sounds next to themselves (engine/audio/sf2_synth_linux.cpp). tools/check.sh puts
# all programs into one folder of its own.
if(CMAKE_RUNTIME_OUTPUT_DIRECTORY)
  set(program_folders ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
else()
  set(program_folders ${PROJECT_BINARY_DIR}/app ${PROJECT_BINARY_DIR}/tests)
endif()
foreach(folder IN LISTS program_folders)
  file(COPY ${timgm6mb_SOURCE_DIR}/TimGM6mb.sf2 DESTINATION ${folder})
endforeach()
