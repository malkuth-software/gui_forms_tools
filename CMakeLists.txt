# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Required Notice: Copyright (c) 2026 Joshuah Rainstar
cmake_minimum_required(VERSION 3.25)
project(GUIFormsTools LANGUAGES C CXX)

# The GUI.Forms tools, built beside each other: each lives in its own
# directory with its own CMakeLists.txt and also builds alone
# (cmake -S <tool>). Every tool finds the GUI.Forms SDK through
# CMAKE_PREFIX_PATH.
include(CTest)

option(GUI_FORMS_TOOLS_THEME_EDITOR "Build the theme editor (theme-editor/)" ON)
option(GUI_FORMS_TOOLS_WINFORMS_CONVERTER "Build the WinForms project converter (winforms-converter/)" ON)

if(GUI_FORMS_TOOLS_THEME_EDITOR)
  add_subdirectory(theme-editor)
endif()
# The converter joins as winforms-converter/; until it is there, nothing is
# added.
if(GUI_FORMS_TOOLS_WINFORMS_CONVERTER AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/winforms-converter/CMakeLists.txt")
  add_subdirectory(winforms-converter)
endif()
