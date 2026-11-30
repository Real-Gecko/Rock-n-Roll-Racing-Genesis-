cmake_minimum_required(VERSION 3.20)
project(rnrr_port C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(SDL3 REQUIRED CONFIG)
# RecompLauncher's achievements (does nothing when not started by it).
add_subdirectory(src/rl_achievements)

file(GLOB RNRR_GAME_SOURCES CONFIGURE_DEPENDS src/game/*.cpp)
add_executable(rrr
  src/main.cpp
  src/host.cpp
  src/assets.cpp
  src/display.cpp
  src/md/mem.cpp
  src/audio.cpp
  src/snd.cpp
  src/psg.cpp
  src/ymfm/ymfm_opn.cpp
  src/ymfm/ymfm_adpcm.cpp
  src/ymfm/ymfm_ssg.cpp
  ${RNRR_GAME_SOURCES}
)
target_compile_options(rrr PRIVATE -Wall -Wextra)
set_source_files_properties(src/audio.cpp src/ymfm/ymfm_opn.cpp src/ymfm/ymfm_adpcm.cpp src/ymfm/ymfm_ssg.cpp
  PROPERTIES COMPILE_OPTIONS -Wno-unused-parameter)
target_link_libraries(rrr PRIVATE SDL3::SDL3 rl_achievements)
if(WIN32)
  set_target_properties(rrr PROPERTIES WIN32_EXECUTABLE TRUE)
  target_link_options(rrr PRIVATE -static -s)
endif()
set_target_properties(rrr PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tools)
# The translated routines for tools/difftest.py (cmake --build build --target rnrr_test).
add_library(rnrr_test SHARED EXCLUDE_FROM_ALL tools/difftest/native.cpp src/md/mem.cpp src/display.cpp
  ${RNRR_GAME_SOURCES})
target_compile_options(rnrr_test PRIVATE -Wall -Wextra)
target_compile_definitions(rnrr_test PRIVATE RNRR_PROBES)
target_link_libraries(rnrr_test PRIVATE rl_achievements)

# The sound driver for tools/sndtest.py (cmake --build build --target snd_test).
add_library(snd_test SHARED EXCLUDE_FROM_ALL tools/sndtest/native.cpp src/snd.cpp)

# Prototype: the music on a SoundFont (cmake --build build --target sfplay).
add_executable(sfplay EXCLUDE_FROM_ALL tools/sfplay/main.cpp src/snd.cpp src/ymfm/ymfm_opn.cpp
  src/ymfm/ymfm_adpcm.cpp src/ymfm/ymfm_ssg.cpp)
target_link_libraries(sfplay PRIVATE SDL3::SDL3)
set_target_properties(sfplay PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
endif()
