// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar

#include "form_documents.hpp"
#include "form_documents_internal.hpp"

// Written against GUI.Forms' public form document API (requested of
// GUI.Forms with the converter's move; see README.md, "GUI.Forms seam"):
// the registry's schema with each type's property descriptors and
// interactions, and a document's check with the form compiler's
// diagnostics.
#include "gui_forms/forms/form_documents.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace winforms_converter {

namespace {

[[nodiscard]] std::string text_of(stxlib::View<char> text) {
    std::string copied(text.data(), static_cast<std::size_t>(text.count()));
    return copied;
}

[[nodiscard]] std::vector<gui_forms::PropertyDescriptor> descriptors_of(
    stxlib::View<gui_forms::PropertyDescriptor> descriptors) {
    std::vector<gui_forms::PropertyDescriptor> copied{};
    copied.reserve(static_cast<std::size_t>(descriptors.count()));
    for (stxlib::usize index = 0; index < descriptors.count(); ++index) copied.push_back(descriptors[index]);
    return copied;
}

[[nodiscard]] FormsSchema copied_schema(const gui_forms::FormDocumentSchema& source) {
    FormsSchema schema{};
    schema.source = &source;
    schema.types.reserve(static_cast<std::size_t>(source.type_count()));
    for (stxlib::usize index = 0; index < source.type_count(); ++index) {
        const gui_forms::FormDocumentType& type = source.type(index);
        SchemaType made{};
        made.name = text_of(type.name());
        made.holds_children = type.holds_children();
        made.properties = descriptors_of(type.properties());
        made.child_properties = descriptors_of(type.child_properties());
        for (stxlib::usize interaction = 0; interaction < type.interaction_count(); ++interaction) {
            made.interactions.push_back(text_of(type.interaction(interaction)));
        }
        schema.types.push_back(std::move(made));
    }
    return schema;
}

} // namespace

const FormsSchema& registry_schema() {
    static const FormsSchema* const schema = new FormsSchema(copied_schema(gui_forms::registry_form_document_schema()));
    return *schema;
}

std::size_t DocumentDiagnostics::error_count() const noexcept {
    std::size_t count = 0U;
    for (const DocumentDiagnostic& record : records) count = record.error ? count + 1U : count;
    return count;
}

std::size_t DocumentDiagnostics::warning_count() const noexcept {
    const std::size_t warnings = records.size() - error_count();
    return warnings;
}

void append_document_check(const gui_forms::FormDocumentCheck& check, std::string_view file,
                           DocumentDiagnostics& diagnostics) {
    for (stxlib::usize index = 0; index < check.count(); ++index) {
        const gui_forms::FormDocumentDiagnostic& found = check.diagnostic(index);
        DocumentDiagnostic record{};
        record.file = std::string(file);
        record.line = static_cast<std::size_t>(found.line);
        record.column = static_cast<std::size_t>(found.column);
        record.error = found.error;
        record.label = text_of(found.code_label);
        record.name = text_of(found.code_name);
        record.rule = text_of(found.rule);
        record.property = text_of(found.property);
        record.detail = text_of(found.detail);
        diagnostics.records.push_back(std::move(record));
    }
}

bool check_form_document(std::string_view file, std::string_view document, const FormsSchema& schema,
                         DocumentDiagnostics& diagnostics) {
    const gui_forms::FormDocumentSchema& source =
        schema.source != nullptr ? *schema.source : gui_forms::registry_form_document_schema();
    const gui_forms::FormDocumentCheck check =
        gui_forms::check_form_document(source, file.data(), file.size(), document.data(), document.size());
    append_document_check(check, file, diagnostics);
    return check.compiled();
}

std::string quote_form_string(std::string_view text) {
    static constexpr std::string_view digits = "0123456789ABCDEF";
    std::string quoted{"\""};
    quoted.reserve(text.size() + 2U);
    for (const char character : text) {
        const unsigned char byte = static_cast<unsigned char>(character);
        if (character == '"' || character == '\\') {
            quoted.push_back('\\');
            quoted.push_back(character);
        } else if (character == '\n') {
            quoted += "\\n";
        } else if (character == '\r') {
            quoted += "\\r";
        } else if (character == '\t') {
            quoted += "\\t";
        } else if (byte < 0x20U || byte == 0x7FU) {
            // A NUL has no escape and stays out of a document's string; the
            // other control bytes are one or two hexadecimal digits.
            if (byte == 0U) continue;
            quoted += "\\u{";
            if (byte >= 0x10U) quoted.push_back(digits[byte >> 4U]);
            quoted.push_back(digits[byte & 0x0FU]);
            quoted.push_back('}');
        } else {
            quoted.push_back(character);
        }
    }
    quoted.push_back('"');
    return quoted;
}

} // namespace winforms_converter
