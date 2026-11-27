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

# ---------------------------------------------------------------- the program
option(FILTER_BUILD_APP "Build the Filter program" ON)
if(FILTER_BUILD_APP)
  include(cmake/embed.cmake)
  set(GEN ${CMAKE_BINARY_DIR}/generated)
  file(MAKE_DIRECTORY ${GEN})
  filter_embed_fonts(${GEN})

  add_library(imgui STATIC
    third_party/imgui/imgui.cpp third_party/imgui/imgui_draw.cpp third_party/imgui/imgui_tables.cpp third_party/imgui/imgui_widgets.cpp)
  target_include_directories(imgui PUBLIC third_party/imgui third_party/imgui/backends)

  # everything of the program that is not the window: engine, UI, settings (also used by the preview tool and the tests)
  add_library(filterapp STATIC app/engine.cpp app/ui.cpp app/settings.cpp app/miniaudio_impl.c ${GEN}/fonts_embedded.cpp)
  target_include_directories(filterapp PUBLIC app ${GEN} third_party/miniaudio)
  target_link_libraries(filterapp PUBLIC filterlib imgui)
  if(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(filterapp PUBLIC Threads::Threads ${CMAKE_DL_LIBS} m)
  endif()

  if(WIN32)
    add_executable(Filter WIN32 app/main_win32.cpp app/filter.rc
      third_party/imgui/backends/imgui_impl_win32.cpp third_party/imgui/backends/imgui_impl_dx11.cpp)
    target_link_libraries(Filter PRIVATE filterapp d3d11 dxgi d3dcompiler dwmapi)
    if(MSVC)
      target_compile_options(Filter PRIVATE /utf-8)
      target_compile_options(filterapp PRIVATE /utf-8)
      set_property(TARGET Filter filterapp filterlib imgui rnnoise PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
  else()
    add_executable(filter_preview tools/preview.cpp)
    target_include_directories(filter_preview PRIVATE third_party/stb)
    target_link_libraries(filter_preview PRIVATE filterapp)
  endif()
endif()

# Tests
enable_testing()
file(GLOB FILTER_TESTS CONFIGURE_DEPENDS tests/test_*.cpp)
foreach(t ${FILTER_TESTS})
  get_filename_component(name ${t} NAME_WE)
  if(name STREQUAL "test_engine" AND NOT FILTER_BUILD_APP)
    continue()
  endif()
  add_executable(${name} ${t})
  target_link_libraries(${name} PRIVATE filterlib)
  if(name STREQUAL "test_engine")
    target_link_libraries(${name} PRIVATE filterapp)
  endif()
  add_test(NAME ${name} COMMAND ${name})
endforeach()
