# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Required Notice: Copyright (c) 2026 Joshuah Rainstar

# The prebuilt GUI.Forms SDK every tool links, for the repository build and
# for a tool built alone. devkit.toml pins GUI.Forms (major and floors); the
# devkit harness (harness.lock, checked out at .devkit/) resolves the pin to
# one green build and unpacks its SDK at .sdk/gui-forms-sdk, and nothing of
# GUI.Forms is compiled here. The harness's DevkitBuildGuard.cmake puts that
# SDK first on the package path, compiles through ccache with the
# environment the SDK was built in, and stops a configure or build that
# would compile GUI.Forms from source or miss the SDK, saying why;
# -DGUI_FORMS_DEVKIT_ALLOW_FULL_BUILD=ON builds anyway.
#
# Included after project() and before the first target. Sets
# GUI_FORMS_TOOLS_MINIMUM, the version find_package(GUIForms) asks for.
include_guard(GLOBAL)

get_filename_component(GUI_FORMS_TOOLS_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
file(READ "${GUI_FORMS_TOOLS_ROOT}/devkit.toml" gui_forms_tools_pin)
if(NOT gui_forms_tools_pin MATCHES "minimum = \"([0-9]+\\.[0-9]+\\.[0-9]+)\"")
  message(FATAL_ERROR "devkit.toml names no [gui_forms] minimum")
endif()
set(GUI_FORMS_TOOLS_MINIMUM "${CMAKE_MATCH_1}")

set(GUI_FORMS_DEVKIT_HARNESS_ROOT "" CACHE PATH
    "The devkit's harness directory, holding harness/cmake/DevkitBuildGuard.cmake")
if(NOT GUI_FORMS_DEVKIT_HARNESS_ROOT)
  foreach(candidate IN ITEMS "${GUI_FORMS_TOOLS_ROOT}/.devkit/harness"
                             "${GUI_FORMS_TOOLS_ROOT}/../gui_forms_devkit/harness")
    if(EXISTS "${candidate}/harness/cmake/DevkitBuildGuard.cmake")
      set(GUI_FORMS_DEVKIT_HARNESS_ROOT "${candidate}" CACHE PATH
          "The devkit's harness directory, holding harness/cmake/DevkitBuildGuard.cmake" FORCE)
      break()
    endif()
  endforeach()
endif()
if(NOT EXISTS "${GUI_FORMS_DEVKIT_HARNESS_ROOT}/harness/cmake/DevkitBuildGuard.cmake")
  message(FATAL_ERROR "No devkit harness: check gui_forms_devkit out at .devkit/ at the commit harness.lock "
                      "pins, or set GUI_FORMS_DEVKIT_HARNESS_ROOT to a gui_forms_devkit's harness/")
endif()
# The repository root is the workspace, whichever directory is configured.
set(GUI_FORMS_DEVKIT_WORKSPACE "${GUI_FORMS_TOOLS_ROOT}" CACHE PATH
    "The workspace root: it holds .sdk/gui-forms-sdk, .ccache and .ci")
include("${GUI_FORMS_DEVKIT_HARNESS_ROOT}/harness/cmake/DevkitBuildGuard.cmake")
gui_forms_devkit_use_sdk()
gui_forms_devkit_cache_launcher()
# The guard runs once every target exists, and again before every build.
gui_forms_devkit_build_guard()
