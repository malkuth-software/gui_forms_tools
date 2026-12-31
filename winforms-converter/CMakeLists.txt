# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Required Notice: Copyright (c) 2026 Joshuah Rainstar

# The WinForms converter: a Windows Forms project's forms read and written
# as GUI.Forms form documents, theme sheets and C# bindings, as a library,
# a program and the model tools a model drives a conversion with. Built
# against the prebuilt GUI.Forms SDK the repository's devkit.toml pins.
cmake_minimum_required(VERSION 3.25)
project(WinFormsConverter VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_NO_SYSTEM_FROM_IMPORTED ON)
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/GuiFormsToolsSdk.cmake")
find_package(GUIForms ${GUI_FORMS_TOOLS_MINIMUM} CONFIG REQUIRED COMPONENTS Application)

# Everything but the window loader and the tools' registration: what
# converts, validates and compares. The member table it maps through is
# generated from GUI.Forms' installed ledgers (tools/emit_member_table.py)
# and committed.
add_library(winforms_converter_core STATIC
  src/conversion_diagnostics.cpp
  src/converter_tools.cpp
  src/csharp_classes.cpp
  src/csharp_lexer.cpp
  src/designer_reader.cpp
  src/form_document_diff.cpp
  src/form_documents.cpp
  src/resx_reader.cpp
  src/tool_arguments.cpp
  src/winforms_conversion.cpp
  src/winforms_mapping.cpp
  src/winforms_project.cpp)
target_include_directories(winforms_converter_core PUBLIC src)
# stx_json reads the tool calls' arguments (tool_arguments.hpp); the SDK
# ships it and GUIForms' config finds it.
target_link_libraries(winforms_converter_core PUBLIC GUIForms::Application stx_json::stx_json)

# The headless preview and the tools' registration with GUI.Forms' model
# tools (served when the program runs with --mcp).
add_library(winforms_converter_tools STATIC
  src/form_documents_window.cpp
  src/form_preview.cpp
  src/winforms_preview_registration.cpp
  src/winforms_tool_registration.cpp)
target_link_libraries(winforms_converter_tools PUBLIC winforms_converter_core)

add_executable(winforms-converter src/main.cpp)
target_link_libraries(winforms-converter PRIVATE winforms_converter_tools)

include(CTest)
if(BUILD_TESTING)
  add_executable(winforms-converter-tests tests/converter_tests.cpp)
  target_link_libraries(winforms-converter-tests PRIVATE winforms_converter_core)
  add_test(NAME converter COMMAND winforms-converter-tests)
  # The committed member table matches the SDK's ledgers.
  find_package(Python3 3.12 COMPONENTS Interpreter)
  if(Python3_FOUND AND EXISTS "${GUIForms_DIR}/../../../share/GUIForms/ledgers/members.json")
    add_test(NAME member_table
             COMMAND Python3::Interpreter -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/emit_member_table.py" --check
                     --ledgers "${GUIForms_DIR}/../../../share/GUIForms/ledgers")
  endif()
endif()
