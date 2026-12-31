// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#include "sheet_compiler.hpp"
#include "code_editor/theme_bridge.hpp"
#include <array>

namespace theme_editor {
namespace gf = gui_forms;

namespace {

// A path inside the manifest's JSON string: the file name, refused
// characters replaced so the manifest stays well formed.
std::string json_safe_path(std::string_view path) {
    std::string result{};
    result.reserve(path.size());
    for (const char character : path) {
        const unsigned char byte = static_cast<unsigned char>(character);
        const bool refused = character == '"' || character == '\\' || byte < 0x20U;
        result.push_back(refused ? '_' : character);
    }
    return result;
}

} // namespace

std::string package_sheet_path(std::string_view file_name) {
    const std::size_t separator = file_name.find_last_of("/\\");
    const std::string_view name = separator == std::string_view::npos ? file_name : file_name.substr(separator + 1U);
    const std::string result = name.empty() ? std::string("sheet.theme.css") : json_safe_path(name);
    return result;
}

std::string preview_manifest(std::string_view sheet_path, std::string_view sheet_bytes) {
    std::string manifest = "{\n  \"format\": \"gui-forms-theme/2\",\n  \"name\": \"";
    manifest += preview_package_name;
    manifest += "\",\n  \"version\": \"1.0.0\",\n  \"engine\": \">=0.3\",\n  \"sheet\": {\"path\": \"";
    manifest += json_safe_path(sheet_path);
    manifest += "\", \"sha256\": \"";
    // GUI.Forms' own SHA-256, the one its package compiler checks the manifest with.
    manifest += gf::sha256_hex(gf::sha256_of_text(sheet_bytes));
    manifest += "\"}\n}\n";
    return manifest;
}

gf::ThemePackage preview_package(std::string_view sheet_path, std::string_view sheet_bytes) {
    gf::ThemePackage package{};
    package.manifest = preview_manifest(sheet_path, sheet_bytes);
    gf::ThemePackageFile sheet{};
    sheet.path = json_safe_path(sheet_path);
    sheet.bytes = std::string(sheet_bytes);
    package.files.push_back(std::move(sheet));
    return package;
}

std::string SheetVerdict::summary() const {
    std::string line = legal ? "Legal" : "Refused";
    if (errors == 0U && warnings == 0U)
        return legal ? line + ": the sheet compiles cleanly." : line + ".";
    line += ": " + std::to_string(errors) + (errors == 1U ? " error, " : " errors, ");
    line += std::to_string(warnings) + (warnings == 1U ? " warning" : " warnings");
    line += " (F8 steps through them).";
    return line;
}

SheetVerdict compile_sheet(gf::ApplicationResources &resources, std::string_view sheet_path,
                           std::string_view sheet_bytes, const ThemeBaseChoice &base) {
    const gf::ThemePackage package = preview_package(sheet_path, sheet_bytes);
    SheetVerdict verdict = compile_package(resources, package, sheet_path, base);
    verdict.compiled_text = std::string(sheet_bytes);
    return verdict;
}

SheetVerdict compile_package(gf::ApplicationResources &resources, const gf::ThemePackage &package,
                             std::string_view sheet_path, const ThemeBaseChoice &base) {
    SheetVerdict verdict{};
    for (const gf::ThemePackageFile &file : package.files) {
        if (file.path == sheet_path)
            verdict.compiled_text = file.bytes;
    }
    const std::array<gf::ThemePackage, 1U> packages{package};
    const gf::ThemeLibrary library{};
    gf::ThemeCompileOptions options{};
    options.controls = gf::stock_control_anatomies();
    options.effects = &gf::built_in_effect_registry();
    apply_base(base, options);
    const gf::ThemeCompileResult result = resources.compile_theme_packages(packages, library, options);
    verdict.legal = result.succeeded();
    if (verdict.legal)
        verdict.theme = result.theme();
    verdict.findings.assign(result.diagnostics().begin(), result.diagnostics().end());
    for (const gf::ThemeCompileDiagnostic &finding : verdict.findings) {
        if (finding.severity == gf::ThemeDiagnosticSeverity::error)
            ++verdict.errors;
        else
            ++verdict.warnings;
    }
    swiftedit::append_code_diagnostics(verdict.findings, sheet_path, verdict.diagnostics);
    return verdict;
}

} // namespace theme_editor
