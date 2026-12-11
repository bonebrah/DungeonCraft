# SPDX-License-Identifier: GPL-2.0-or-later
cmake_minimum_required(VERSION 3.21)
project(DungeonCraftFOSS LANGUAGES CXX)
set(BUILD_TESTING OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# Keep the archive and its test executables independent of the Windows GUI.
add_library(dc_archive src/foss/archive/archive.cpp src/foss/archive/car_codec.cpp)
target_include_directories(dc_archive PUBLIC src/foss/archive)


if(BUILD_TESTING)
  add_executable(dc-gpdl-bytecode tests/foss/gpdl_bytecode.cpp)
  target_include_directories(dc-gpdl-bytecode PRIVATE src/foss/gpdl)
  add_test(NAME gpdl-bytecode COMMAND dc-gpdl-bytecode
    "${CMAKE_SOURCE_DIR}/tests/foss/fixtures/gpdl-talk-mayor.bin")
  add_executable(dc-archive-unit tests/foss/archive_tests.cpp)
  target_link_libraries(dc-archive-unit PRIVATE dc_archive)
  add_test(NAME archive-format COMMAND dc-archive-unit "${CMAKE_SOURCE_DIR}")
endif()

if(BUILD_TESTING)
  add_executable(dc-tag-test tests/foss/tag_compat.cpp src/Shared/taglist.cpp)
  target_include_directories(dc-tag-test PRIVATE src/Shared)
  add_test(NAME tag-storage COMMAND dc-tag-test)
endif()

option(DC_BUILD_SDL_PRESENTER "Build the SDL3 presentation library for the Windows player" ${WIN32})
if(DC_BUILD_SDL_PRESENTER)
  find_package(SDL3 3.4.22 EXACT CONFIG REQUIRED COMPONENTS SDL3-shared)
  if(NOT DC_SDL_RUNTIME_FILE OR NOT EXISTS "${DC_SDL_RUNTIME_FILE}")
    message(FATAL_ERROR "Build the reviewed SDL3.dll with scripts/build-foss.ps1 or pass DC_SDL_RUNTIME_FILE.")
  endif()
  file(SHA256 "${DC_SDL_RUNTIME_FILE}" dc_sdl_runtime_hash)
  if(NOT dc_sdl_runtime_hash STREQUAL "60ca56ab31709c5f764ca5fe722be09300f1c3f592679826566144b479e581de")
    message(FATAL_ERROR "SDL runtime does not match the reviewed release.")
  endif()
  set_target_properties(SDL3::SDL3-shared PROPERTIES IMPORTED_LOCATION_RELEASE "${DC_SDL_RUNTIME_FILE}")
  if(WIN32)
    add_library(dc-player-graphics STATIC
      src/foss/graphics/PlayerGraphics.cpp src/foss/graphics/PlayerImage.cpp
      src/foss/graphics/PlayerFont.cpp)
    target_include_directories(dc-player-graphics PUBLIC src/foss/graphics)
    target_link_libraries(dc-player-graphics PUBLIC SDL3::SDL3-shared
      PRIVATE gdi32 user32 windowscodecs ole32 uuid)
    if(BUILD_TESTING)
      add_executable(dc-font-oracle tests/foss/font_raster_oracle.cpp)
      target_link_libraries(dc-font-oracle PRIVATE dc-player-graphics)
      add_executable(dc-image-probe tests/foss/image_decode_probe.cpp)
      target_link_libraries(dc-image-probe PRIVATE dc-player-graphics)
      add_executable(dc-surface-pixels tests/foss/surface_pixels.cpp)
      target_link_libraries(dc-surface-pixels PRIVATE dc-player-graphics)
      add_custom_command(TARGET dc-surface-pixels POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:dc-surface-pixels>"
        VERBATIM)
      add_test(NAME gameplay-surface-pixels COMMAND ${CMAKE_COMMAND}
        "-DPROBE=$<TARGET_FILE:dc-surface-pixels>"
        "-DGOLDEN=${CMAKE_SOURCE_DIR}/tests/foss/surface-pixels.golden"
        -P "${CMAKE_SOURCE_DIR}/tests/foss/compare_surface_pixels.cmake")
    endif()
  endif()
  add_library(DungeonCraftSDL3Presenter SHARED src/foss/display/SDLPresenter.cpp)
  set_target_properties(DungeonCraftSDL3Presenter PROPERTIES PREFIX "")
  target_include_directories(DungeonCraftSDL3Presenter PUBLIC src/foss/display)
  target_link_libraries(DungeonCraftSDL3Presenter PRIVATE SDL3::SDL3-shared)
  add_custom_command(TARGET DungeonCraftSDL3Presenter POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:DungeonCraftSDL3Presenter>"
    VERBATIM)
  if(BUILD_TESTING)
    add_executable(display_presenter_test tests/foss/display_presenter_test.cpp)
    target_link_libraries(display_presenter_test PRIVATE DungeonCraftSDL3Presenter SDL3::SDL3-shared)
    add_test(NAME sdl-presentation COMMAND display_presenter_test)
  endif()
endif()

if(WIN32)
  add_library(dc-player-window STATIC src/UAFWin/PlayerDisplay.cpp)
  target_include_directories(dc-player-window PUBLIC src/UAFWin)
  target_link_libraries(dc-player-window PUBLIC user32 advapi32)
  if(BUILD_TESTING)
    add_executable(dc-window-geometry tests/foss/window_geometry.cpp)
    target_link_libraries(dc-window-geometry PRIVATE dc-player-window)
    add_test(NAME window-geometry COMMAND dc-window-geometry)
  endif()
  add_library(dc-winaudio STATIC src/Shared/WinAudio.cpp)
  target_include_directories(dc-winaudio PUBLIC src/Shared)
  target_link_libraries(dc-winaudio PUBLIC ole32 oleaut32)
  if(BUILD_TESTING)
    add_executable(dc-design-identity tests/foss/design_identity_test.cpp src/foss/archive/design_identity.cpp)
    target_include_directories(dc-design-identity PRIVATE src/foss/archive)
    add_test(NAME design-identity COMMAND dc-design-identity "${CMAKE_SOURCE_DIR}")
    add_executable(dc-player-instance tests/foss/player_instance.cpp)
    target_include_directories(dc-player-instance PRIVATE src/Shared)
    target_link_libraries(dc-player-instance PRIVATE user32)
    add_test(NAME instance-event COMMAND dc-player-instance)
    add_executable(dc-audio-probe tests/native/windows-audio.cpp src/Shared/WinAudio.cpp)
    target_include_directories(dc-audio-probe PRIVATE src/Shared)
    target_compile_definitions(dc-audio-probe PRIVATE DC_AUDIO_TEST)
    target_link_libraries(dc-audio-probe PRIVATE ole32 oleaut32)
    if(MINGW)
      target_link_options(dc-audio-probe PRIVATE -municode)
    endif()
  endif()
endif()

if(MINGW AND DC_BUILD_SDL_PRESENTER)
  include(cmake/open-player.cmake)
  option(DC_BUILD_OPEN_EDITOR "Build the LLVM-MinGW editor" OFF)
  if(DC_BUILD_OPEN_EDITOR)
    include(cmake/open-editor.cmake)
  endif()
endif()

    add_executable(dc-crash-probe EXCLUDE_FROM_ALL tests/foss/crash_probe.cpp src/Shared/CrashDiagnostics.cpp)
    target_link_libraries(dc-crash-probe PRIVATE dbghelp)
