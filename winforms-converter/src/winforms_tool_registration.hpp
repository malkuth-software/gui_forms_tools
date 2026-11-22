// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar

#pragma once

// The converter's tools registered with GUI.Forms' model tools (the public
// registration, gui_forms/automation/tools/model_tools.hpp), served when
// the converter runs with --mcp: winforms.list_forms, winforms.convert,
// winforms.validate and winforms.diff on any thread, and winforms.preview
// on the UI thread (winforms_preview_registration.cpp, which needs the
// Application library's raster).

#include "form_documents.hpp"

#include <cstddef>

namespace winforms_converter {

// Registers the four any-thread tools, which read against `schema` (made
// on the UI thread before the first call; borrowed, it must outlive the
// registrations). A name already registered is left as it is. Returns how
// many were added.
std::size_t register_winforms_tools(const FormsSchema& schema);

// Registers winforms.preview (UI thread; link GUIForms::Application).
std::size_t register_winforms_preview_tool(const FormsSchema& schema);

} // namespace winforms_converter
