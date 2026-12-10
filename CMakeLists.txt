cmake_minimum_required(VERSION 3.21)
project(BornoBlazeT LANGUAGES CXX)
# BornoBlazeT - Bangla phonetic IME for Windows (TSF).  Author: Najim Hossain

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(WIN32)
  # Static CRT: the DLL is loaded into every app, so it must not need the VC++ redistributable.
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

  add_library(BornoBlazeT SHARED
      src/ime_core.cpp
      src/tsf/dllmain.cpp
      src/tsf/text_service.cpp
      src/tsf/candidate_window.cpp
      src/tsf/BornoBlazeT.def
      res/BornoBlazeT.rc)
  target_include_directories(BornoBlazeT PRIVATE src res)
  target_compile_definitions(BornoBlazeT PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
  if(MSVC)
    target_compile_options(BornoBlazeT PRIVATE /utf-8 /EHsc /W3)
  endif()
  target_link_libraries(BornoBlazeT PRIVATE ole32 oleaut32 uuid user32 gdi32 advapi32)
  set_target_properties(BornoBlazeT PROPERTIES PREFIX "")
else()
  # Non-Windows: only the engine test (no TSF available here).
  find_package(Threads REQUIRED)
  add_executable(core_test tests/core_test.cpp src/ime_core.cpp)
  target_link_libraries(core_test PRIVATE Threads::Threads)
endif()
