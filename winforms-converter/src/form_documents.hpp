// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar

#pragma once

// The converter's one seam onto GUI.Forms' form language: the schema a form
// document may name, a document's compiler diagnostics, and (form_preview,
// apart) a window loaded from a document. Every other file of the converter
// reads GUI.Forms' public headers only, so this file and its .cpp are all
// that follows GUI.Forms' form document API when it changes.
//
// The types are the converter's own copies, made once from GUI.Forms'
// registry schema, so the converter's tables do not borrow from GUI.Forms.

#include "gui_forms/binding/value/binding_value.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace gui_forms {
class Window;
class FormDocumentSchema;
} // namespace gui_forms

namespace winforms_converter {

// One type a document may name, as the registry describes it.
struct SchemaType final {
    // The registered name: `check_box`.
    std::string name{};
    // Whether objects of the type may hold objects: controls do, other
    // components do not.
    bool holds_children{};
    std::vector<gui_forms::PropertyDescriptor> properties{};
    // The properties the type provides to its direct children.
    std::vector<gui_forms::PropertyDescriptor> child_properties{};
    // The interactions' registered names: `checked_changed`.
    std::vector<std::string> interactions{};
};

struct FormsSchema final {
    std::vector<SchemaType> types{};
    // The GUI.Forms schema the copies were made from, which checks and
    // loads read; static storage.
    const gui_forms::FormDocumentSchema* source{};
};

// GUI.Forms' registry schema: every stock type a document may name. Made
// on the first call, which must be on the UI thread (the registry
// describes each type from a prototype); never destroyed.
[[nodiscard]] const FormsSchema& registry_schema();

// One diagnostic of the form compiler, in its spelling.
struct DocumentDiagnostic final {
    std::string file{};
    std::size_t line{};
    std::size_t column{};
    bool error{};
    // `E812`, and its name: `form_generation_refused`.
    std::string label{};
    std::string name{};
    std::string rule{};
    std::string property{};
    std::string detail{};
};

// A check's diagnostics, in the order found.
struct DocumentDiagnostics final {
    std::vector<DocumentDiagnostic> records{};

    [[nodiscard]] std::size_t error_count() const noexcept;
    [[nodiscard]] std::size_t warning_count() const noexcept;
};

// The form compiler's diagnostics of `document` (cited as `file`) against
// `schema`, appended to `diagnostics`; true when the document compiles.
[[nodiscard]] bool check_form_document(std::string_view file, std::string_view document, const FormsSchema& schema,
                                       DocumentDiagnostics& diagnostics);

// The window `document` describes, loaded with no model (a `<bind>` is
// refused; form_preview blanks them), or null with the reasons appended to
// `diagnostics`. UI thread, inside an Application. Linked from
// form_documents_window.cpp, which needs the Application library.
[[nodiscard]] std::unique_ptr<gui_forms::Window> load_document_window(std::string_view file,
                                                                      std::string_view document,
                                                                      const FormsSchema& schema,
                                                                      DocumentDiagnostics& diagnostics);

// The form language's fixed names: the root's type and the document
// namespace.
inline constexpr std::string_view form_root_type_name = "form";
inline constexpr std::string_view form_namespace = "urn:gui-forms:form:1";

// `text` as a form document string that reads back as `text`.
[[nodiscard]] std::string quote_form_string(std::string_view text);

} // namespace winforms_converter
