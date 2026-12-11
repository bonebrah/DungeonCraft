# SPDX-License-Identifier: GPL-2.0-or-later
# LLVM windres opens external resource payloads itself after preprocessing.
# Make changes to those payloads invalidate every editor RC object.
set(_editor_rc src/UAFWinEd/UAFWinEd.rc)
set(_editor_notice_rc "${CMAKE_SOURCE_DIR}/src/foss/editor/EditorNotices.rc2")
file(STRINGS "${_editor_notice_rc}" _editor_notices REGEX "^[A-Z0-9_]+ RCDATA")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_editor_notice_rc}")
set(_editor_rc_inputs "${_editor_notice_rc}"
  "${CMAKE_SOURCE_DIR}/src/foss/editor/EditorDpi.manifest"
  "${CMAKE_SOURCE_DIR}/src/foss/editor/EditorResourceIds.h"
  "${CMAKE_SOURCE_DIR}/src/UAFWinEd/resource.h"
  "${CMAKE_SOURCE_DIR}/src/UAFWinEd/res/EditorWorkspace.rc2"
  "${CMAKE_SOURCE_DIR}/src/UAFWin/UAFWin.ico")
foreach(_line IN LISTS _editor_notices)
  string(REGEX REPLACE "^[^\"]*\"([^\"]+)\"$" "\\1" _relative "${_line}")
  list(APPEND _editor_rc_inputs "${CMAKE_SOURCE_DIR}/${_relative}")
endforeach()
set_property(SOURCE "${_editor_rc}" APPEND PROPERTY OBJECT_DEPENDS "${_editor_rc_inputs}")

# This driver calls exactly the editor's compiled GameExport::Publish. It also
# embeds the editor's notice resources, so it can stage release games in bulk.
if(BUILD_TESTING)
  add_executable(dc-editor-export EXCLUDE_FROM_ALL tests/native/game-export.cpp "${_editor_rc}")
  target_include_directories(dc-editor-export PRIVATE "${CMAKE_SOURCE_DIR}")
  target_link_libraries(dc-editor-export PRIVATE dc-editor-model)
endif()
