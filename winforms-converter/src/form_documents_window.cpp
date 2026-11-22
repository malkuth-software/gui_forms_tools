// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar

// The seam's window loader, apart from form_documents.cpp so that only a
// program that previews needs the Application library.

#include "form_documents.hpp"
#include "form_documents_internal.hpp"

#include "gui_forms/forms/form_documents.hpp"
#include "gui_forms/window.hpp"

#include <memory>
#include <string_view>
#include <utility>

namespace winforms_converter {

std::unique_ptr<gui_forms::Window> load_document_window(std::string_view file, std::string_view document,
                                                        const FormsSchema& schema, DocumentDiagnostics& diagnostics) {
    const gui_forms::FormDocumentSchema& source =
        schema.source != nullptr ? *schema.source : gui_forms::registry_form_document_schema();
    gui_forms::LoadedFormDocumentWindow loaded =
        gui_forms::load_form_document_window(source, file.data(), file.size(), document.data(), document.size());
    append_document_check(loaded.check, file, diagnostics);
    std::unique_ptr<gui_forms::Window> window = std::move(loaded.window);
    return window;
}

} // namespace winforms_converter
