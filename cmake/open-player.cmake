# SPDX-License-Identifier: GPL-2.0-or-later
# The Win32 user interface uses the same logical game loop as the native reference.
enable_language(RC)
set(player_revision "88de04775ff7b1a3cd67fb97c960c22fa1ca13b8")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/dc-engine-source.txt" CONTENT "@player_revision@")
set_property(SOURCE src/UAFWin/Dungeon.rc APPEND PROPERTY OBJECT_DEPENDS
  "${CMAKE_CURRENT_BINARY_DIR}/dc-engine-source.txt")
add_library(dc-engine-model OBJECT
  src/Shared/ASL.cpp
  src/Shared/MessageMap.cpp
  src/Shared/ramfile.cpp
  src/foss/archive/design_identity.cpp
  src/foss/display/SDLPresenter.cpp
  src/Shared/Char.cpp
  src/UAFWin/CharStatsForm.cpp
  src/Shared/class.cpp
  src/UAFWin/Combatant.cpp
  src/UAFWin/Combatants.cpp
  src/Shared/ConfigFile.cpp
  src/UAFWin/CProcinp.cpp
  src/UAFWin/Dgngame.cpp
  src/UAFWin/SaveSlot.cpp
  src/UAFWin/Disptext.cpp
  src/UAFWin/Drawtile.cpp
  src/UAFWin/Dungeon.cpp
  src/Shared/FileParse.cpp
  src/UAFWin/FormattedText.cpp
  src/Shared/GameEvent.cpp
  src/UAFWin/Forth.cpp
  src/UAFWin/GameMenu.cpp
  src/Shared/GameRules.cpp
  src/UAFWin/Getinput.cpp
  src/Shared/GlobalData.cpp
  src/Shared/Globals.cpp
  src/Shared/GPDLcomp.cpp
  src/Shared/GPDLexec.cpp
  src/Shared/Graphics.cpp
  src/UAFWinEd/ImportWarning.cpp
  src/Shared/Items.cpp
  src/UAFWin/ItemsForm.cpp
  src/Shared/DesignRecovery.cpp
  src/Shared/Level.cpp
  src/UAFWin/Mainfrm.cpp
  src/Shared/Money.cpp
  src/Shared/Monster.cpp
  src/UAFWin/MouseThread.cpp
  src/UAFWin/ObjectScripts.cpp
  src/Shared/Party.cpp
  src/UAFWin/path.cpp
  src/Shared/PicData.cpp
  src/Shared/PicSlot.cpp
  src/Shared/Property.cpp
  src/Shared/regexp.cpp
  src/UAFWin/RestTimeForm.cpp
  src/UAFWin/RunEvent.cpp
  src/Shared/RunTimeIF.cpp
  src/UAFWin/Screen.cpp
  src/Shared/SoundMgr.cpp
  src/Shared/Specab.cpp
  src/Shared/Spell.cpp
  src/UAFWin/SpellForm.cpp
  src/Shared/CrashDiagnostics.cpp
  src/Shared/taglist.cpp
  src/UAFWin/TextForm.cpp
  src/Shared/Timer.cpp
  src/Shared/traits.cpp
  src/UAFWin/Treas.cpp
  src/Shared/Viewport.cpp
  src/foss/compat/CompatArchive.cpp
  src/foss/compat/CompatWindow.cpp
)
target_include_directories(dc-engine-model PUBLIC src/foss/compat src/Shared src/UAFWin src/UAFWinEd "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(dc-engine-model PUBLIC DC_OPEN_PLAYER DC_FOSS_GRAPHICS DC_NO_MOVIES DC_STAMPED_ENGINE
  UAFEngine SpellInitiationScript SIMPLE_STRUCTURE WIN32_LEAN_AND_MEAN NOMINMAX _WINDOWS _MBCS
  WINVER=0x0A00 _WIN32_WINNT=0x0A00)
target_compile_options(dc-engine-model PUBLIC
  $<$<COMPILE_LANGUAGE:CXX>:-fms-extensions;-fdelayed-template-parsing;-mms-bitfields;-Wno-everything;-Werror=non-pod-varargs;-ferror-limit=100>)
target_link_libraries(dc-engine-model PUBLIC dc-player-graphics dc-player-window dc-winaudio dc_archive
  SDL3::SDL3-shared winmm user32 gdi32 ole32 oleaut32 uuid advapi32 shell32
  shlwapi ws2_32 comctl32 comdlg32 gdiplus msimg32 version dbghelp)
add_executable(DungeonCraftOpen WIN32 src/UAFWin/Dungeon.rc)
target_compile_definitions(DungeonCraftOpen PRIVATE DC_OPEN_PLAYER DC_STAMPED_ENGINE DC_NO_MOVIES)
target_include_directories(DungeonCraftOpen PRIVATE src/UAFWin "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(DungeonCraftOpen PRIVATE dc-engine-model)
option(DC_OPEN_LINK_TRACE "Record LLVM input archives and extracted members" OFF)
if(DC_OPEN_LINK_TRACE)
  target_link_options(DungeonCraftOpen PRIVATE -Wl,--verbose)
endif()
target_link_options(DungeonCraftOpen PRIVATE "-Wl,-Map,$<TARGET_FILE_DIR:DungeonCraftOpen>/DungeonCraftOpen.map")
add_custom_command(TARGET DungeonCraftOpen POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
  "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:DungeonCraftOpen>" VERBATIM)

if(BUILD_TESTING)
  add_executable(dc-shared-core tests/foss/shared_core_oracle.cpp)
  target_include_directories(dc-shared-core PRIVATE src/foss/compat)
  target_link_libraries(dc-shared-core PRIVATE user32)
  add_test(NAME shared-core-contract COMMAND ${CMAKE_COMMAND}
    "-DPROBE=$<TARGET_FILE:dc-shared-core>" "-DGOLDEN=${CMAKE_SOURCE_DIR}/tests/foss/shared-core.golden"
    -P "${CMAKE_SOURCE_DIR}/tests/foss/compare_surface_pixels.cmake")
  add_executable(dc-typed-wire tests/foss/typed_archive_wire.cpp src/foss/compat/CompatArchive.cpp)
  target_include_directories(dc-typed-wire PRIVATE src/foss/compat)
  add_test(NAME typed-archive-wire COMMAND ${CMAKE_COMMAND}
    "-DPROBE=$<TARGET_FILE:dc-typed-wire>" "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/typed-archive-wire.bin"
    -P "${CMAKE_SOURCE_DIR}/tests/foss/typed_archive_fixture.cmake")
  add_executable(dc-interface-frames tests/foss/interface_frames.cpp)
  target_link_libraries(dc-interface-frames PRIVATE dc-engine-model)
  add_test(NAME interface-frame-geometry COMMAND dc-interface-frames
    "${CMAKE_SOURCE_DIR}/demos/HollowCrypt/Adventure.dsn/Resources")
  add_executable(dc-gpdl-literals tests/foss/gpdl_literals.cpp)
  target_link_libraries(dc-gpdl-literals PRIVATE dc-engine-model)
  add_test(NAME gpdl-engine-literals COMMAND dc-gpdl-literals)
  add_executable(dc-actor-values tests/foss/actor_values.cpp)
  target_link_libraries(dc-actor-values PRIVATE dc-engine-model)
  add_test(NAME gpdl-engine-actor-values COMMAND dc-actor-values)
  add_executable(dc-model-exchange EXCLUDE_FROM_ALL tests/foss/model_exchange.cpp)
  target_link_libraries(dc-model-exchange PRIVATE dc-engine-model)
  add_executable(dc-win32-host tests/foss/win32_host.cpp src/foss/compat/CompatWindow.cpp src/UAFWin/Dungeon.rc)
  target_include_directories(dc-win32-host PRIVATE src/foss/compat src/UAFWin)
  target_compile_definitions(dc-win32-host PRIVATE DC_OPEN_PLAYER NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(dc-win32-host PRIVATE user32 gdi32 shell32)
  add_test(NAME win32-player-host COMMAND dc-win32-host "Design With Spaces.dsn" -windowed "-warp 1,2,3,0")
endif()
