# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Required Notice: Copyright (c) 2026 Joshuah Rainstar
cmake_minimum_required(VERSION 3.25)
project(GUIFormsTools LANGUAGES C CXX)

# The GUI.Forms tools, built beside each other: each lives in its own
# directory with its own CMakeLists.txt and also builds alone
# (cmake -S <tool>). Every tool links the prebuilt GUI.Forms SDK that
# devkit.toml pins (cmake/GuiFormsToolsSdk.cmake) and compiles none of
# GUI.Forms.
include(CTest)
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/GuiFormsToolsSdk.cmake")

option(GUI_FORMS_TOOLS_THEME_EDITOR "Build the theme editor (theme-editor/)" ON)
option(GUI_FORMS_TOOLS_WINFORMS_CONVERTER "Build the WinForms project converter (winforms-converter/)" ON)

if(GUI_FORMS_TOOLS_THEME_EDITOR)
  add_subdirectory(theme-editor)
endif()
if(GUI_FORMS_TOOLS_WINFORMS_CONVERTER)
  add_subdirectory(winforms-converter)
endif()
