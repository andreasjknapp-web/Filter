cmake_minimum_required(VERSION 3.20)
project(Filter LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
  add_compile_definitions(_USE_MATH_DEFINES NOMINMAX)
endif()

# RNNoise (BSD-3-Clause, Xiph.Org / Mozilla), vendored as in OnAir
add_library(rnnoise STATIC
  third_party/rnnoise/src/denoise.c third_party/rnnoise/src/rnn.c third_party/rnnoise/src/rnn_data.c
  third_party/rnnoise/src/pitch.c third_party/rnnoise/src/kiss_fft.c third_party/rnnoise/src/celt_lpc.c)
target_include_directories(rnnoise PUBLIC third_party/rnnoise/include PRIVATE third_party/rnnoise/src)
if(NOT MSVC)
  target_link_libraries(rnnoise PUBLIC m)
endif()

# The filter library: everything the program uses
add_library(filterlib STATIC
  lib/src/audio_cleanup.cpp lib/src/audio_control.cpp lib/src/neural_nr.cpp lib/src/am_proc.cpp
  lib/src/tones_proto.cpp lib/src/noise_blanker.cpp lib/src/dsp_compat.cpp)
target_include_directories(filterlib PUBLIC lib/include)
target_link_libraries(filterlib PUBLIC rnnoise)

# Tests
enable_testing()
file(GLOB FILTER_TESTS CONFIGURE_DEPENDS tests/test_*.cpp)
foreach(t ${FILTER_TESTS})
  get_filename_component(name ${t} NAME_WE)
  add_executable(${name} ${t})
  target_link_libraries(${name} PRIVATE filterlib)
  add_test(NAME ${name} COMMAND ${name})
endforeach()
