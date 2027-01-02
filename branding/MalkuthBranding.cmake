# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Required Notice: Copyright (c) 2026 Joshuah Rainstar
# The branding every GUI.Forms tools program carries (src/malkuth_branding.hpp):
# the vendor title and the licence line. A tool finds GUIForms (COMPONENTS
# Application) first, then includes this file by path; including it twice
# defines nothing more.
if(TARGET malkuth_branding)
  return()
endif()
add_library(malkuth_branding STATIC "${CMAKE_CURRENT_LIST_DIR}/src/malkuth_branding.cpp")
target_include_directories(malkuth_branding PUBLIC "${CMAKE_CURRENT_LIST_DIR}/src")
target_compile_features(malkuth_branding PUBLIC cxx_std_20)
target_link_libraries(malkuth_branding PUBLIC GUIForms::Application)
