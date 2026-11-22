// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar

#pragma once

// Shared by form_documents.cpp and form_documents_window.cpp. Internal.

#include "form_documents.hpp"

#include "gui_forms/forms/form_documents.hpp"

#include <string_view>

namespace winforms_converter {

// Appends `check`'s diagnostics, cited as `file`.
void append_document_check(const gui_forms::FormDocumentCheck& check, std::string_view file,
                           DocumentDiagnostics& diagnostics);

} // namespace winforms_converter
