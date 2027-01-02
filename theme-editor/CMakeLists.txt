# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Required Notice: Copyright (c) 2026 Joshuah Rainstar
cmake_minimum_required(VERSION 3.25)
project(ThemeEditor VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_NO_SYSTEM_FROM_IMPORTED ON)
# The prebuilt GUI.Forms SDK devkit.toml pins (GUI_FORMS_TOOLS_MINIMUM).
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/GuiFormsToolsSdk.cmake")
find_package(Threads REQUIRED)
find_package(GUIForms ${GUI_FORMS_TOOLS_MINIMUM} CONFIG REQUIRED COMPONENTS Application)
# The PNG encoder every GUI.Forms host uses; the GUI.Forms SDK installs it.
find_package(stx_png CONFIG REQUIRED)

# gfedit's code editor, consumed from a pinned gfedit checkout (the
# revision in dependencies.json), never copied. GFEDIT_SOURCE_DIR names a
# local checkout instead of fetching; a checkout at another revision is
# accepted with a warning, for working on both at once.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/dependencies.json" THEME_EDITOR_DEPENDENCIES)
string(JSON THEME_EDITOR_GFEDIT_REPOSITORY GET "${THEME_EDITOR_DEPENDENCIES}" gfedit repository)
string(JSON THEME_EDITOR_GFEDIT_REVISION GET "${THEME_EDITOR_DEPENDENCIES}" gfedit revision)
string(JSON THEME_EDITOR_GFEDIT_MODULE GET "${THEME_EDITOR_DEPENDENCIES}" gfedit module)
set(GFEDIT_SOURCE_DIR "" CACHE PATH "A local gfedit checkout to use instead of the pinned fetch")
if(GFEDIT_SOURCE_DIR)
  set(THEME_EDITOR_GFEDIT_ROOT "${GFEDIT_SOURCE_DIR}")
  find_package(Git QUIET)
  if(GIT_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${GFEDIT_SOURCE_DIR}" rev-parse HEAD
                    OUTPUT_VARIABLE THEME_EDITOR_GFEDIT_HEAD OUTPUT_STRIP_TRAILING_WHITESPACE
                    RESULT_VARIABLE THEME_EDITOR_GFEDIT_HEAD_RESULT ERROR_QUIET)
    if(THEME_EDITOR_GFEDIT_HEAD_RESULT EQUAL 0 AND
       NOT THEME_EDITOR_GFEDIT_HEAD STREQUAL THEME_EDITOR_GFEDIT_REVISION)
      message(WARNING "GFEDIT_SOURCE_DIR is at ${THEME_EDITOR_GFEDIT_HEAD}, not the pinned "
                      "${THEME_EDITOR_GFEDIT_REVISION} (dependencies.json).")
    endif()
  endif()
else()
  include(FetchContent)
  # SOURCE_SUBDIR names a directory the checkout does not have, so the fetch
  # adds no gfedit project here; only its code editor module is included.
  FetchContent_Declare(gfedit
    GIT_REPOSITORY "${THEME_EDITOR_GFEDIT_REPOSITORY}"
    GIT_TAG "${THEME_EDITOR_GFEDIT_REVISION}"
    SOURCE_SUBDIR theme-editor-does-not-build-gfedit)
  FetchContent_MakeAvailable(gfedit)
  set(THEME_EDITOR_GFEDIT_ROOT "${gfedit_SOURCE_DIR}")
endif()
include("${THEME_EDITOR_GFEDIT_ROOT}/${THEME_EDITOR_GFEDIT_MODULE}")
# The vendor title and licence line every GUI.Forms tools program carries.
include("${CMAKE_CURRENT_SOURCE_DIR}/../branding/MalkuthBranding.cmake")

# Everything but main, for the program and its tests. The specimen pages are
# compiled forms (control roots), so the stage makes them with make().
add_library(theme_editor_core STATIC
  src/png_writer.cpp
  src/capture_sheet.cpp
  src/sheet_compiler.cpp
  src/theme_base.cpp
  src/sheet_manifest.cpp
  src/specimen_stage.cpp
  src/screencap.cpp
  src/editor_panes.cpp
  src/theme_editor_view.cpp
  src/palette.cpp)
target_include_directories(theme_editor_core PUBLIC src)
target_link_libraries(theme_editor_core PUBLIC swiftedit_code_editor malkuth_branding GUIForms::Application
                      stx_png::stx_png stx_json::stx_json Threads::Threads)
gui_forms_add_form(theme_editor_core forms/specimen_choices.form CLASS ChoicesPage NAMESPACE theme_editor DERIVED)
gui_forms_add_form(theme_editor_core forms/specimen_values.form CLASS ValuesPage NAMESPACE theme_editor DERIVED)

add_executable(theme-editor src/main.cpp)
target_link_libraries(theme-editor PRIVATE theme_editor_core)
gui_forms_add_form(theme-editor forms/theme_editor.form CLASS EditorWindow NAMESPACE theme_editor DERIVED
                   TYPES "theme_editor_view,theme_editor::ThemeEditorView,user_control,theme_editor_view.hpp")
gui_forms_add_theme(theme-editor themes/theme_editor FUNCTION theme_editor_theme NAMESPACE theme_editor
                    FORMS forms/theme_editor.form)

include(CTest)
if(BUILD_TESTING)
  add_executable(theme-editor-core-tests tests/core_tests.cpp)
  target_link_libraries(theme-editor-core-tests PRIVATE theme_editor_core)
  add_test(NAME core COMMAND theme-editor-core-tests)
  add_executable(theme-editor-view-tests tests/view_tests.cpp)
  target_link_libraries(theme-editor-view-tests PRIVATE theme_editor_core)
  # The tests compile the shipped theme package as main does.
  gui_forms_add_theme(theme-editor-view-tests themes/theme_editor FUNCTION theme_editor_theme
                      NAMESPACE theme_editor FORMS forms/theme_editor.form)
  add_test(NAME view COMMAND theme-editor-view-tests)
  # The palette's arguments and its completeness: every stock control of the
  # registry in every declared state, drawn with no window. The faces come
  # from GUI.Forms' embedded font pack (font pack stage 4); the SDK installs
  # no face files.
  add_executable(theme-editor-palette-tests tests/palette_tests.cpp)
  target_link_libraries(theme-editor-palette-tests PRIVATE theme_editor_core)
  add_test(NAME palette COMMAND theme-editor-palette-tests)
endif()
