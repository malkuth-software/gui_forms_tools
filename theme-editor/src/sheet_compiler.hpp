// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#pragma once
// The Compile button's work: the edited sheet is wrapped in a one-sheet theme
// package (a manifest naming it with its SHA-256), compiled by GUI.Forms'
// theme compiler onto the chosen base (theme_base.hpp: none, GUI.Theme Depth
// or Color, or another registered theme) with the stock control types and
// built-in effects, and the verdict, findings and compiled theme come back.
//
// A legal sheet compiles to a theme the specimen shows at once, so what the
// sheet says is what the controls wear; its rule provenance answers "which
// rules affect this control". Warnings drop single items and still compile;
// any error refuses the sheet.
#include "code_editor/code_editor.hpp"
#include "theme_base.hpp"
#include <gui_forms/gui_forms.hpp>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace theme_editor {

// The package's name and the sheet's path inside it. The compiler names
// findings and rules "<package>/<sheet>".
inline constexpr std::string_view preview_package_name = "theme-editor-preview";

// The manifest for a package holding only `sheet_bytes` at `sheet_path`.
[[nodiscard]] std::string preview_manifest(std::string_view sheet_path, std::string_view sheet_bytes);
// The package itself.
[[nodiscard]] gui_forms::ThemePackage preview_package(std::string_view sheet_path, std::string_view sheet_bytes);

// A sheet path a package may hold: the file name of `file_name` (no
// directory), or "sheet.theme.css" when it has none.
[[nodiscard]] std::string package_sheet_path(std::string_view file_name);

struct SheetVerdict final {
    bool legal{};
    std::size_t errors{};
    std::size_t warnings{};
    // The compiled theme when legal.
    std::shared_ptr<const gui_forms::Theme> theme{};
    // Every finding, as the compiler gave it.
    std::vector<gui_forms::ThemeCompileDiagnostic> findings{};
    // The findings placed in the sheet, for the editor.
    std::vector<swiftedit::CodeDiagnostic> diagnostics{};
    // The sheet text compiled, so rule offsets can be checked against the
    // text being edited.
    std::string compiled_text{};
    // One line for the bar above the text: "Legal" or "Refused", with counts.
    [[nodiscard]] std::string summary() const;
};

// Compiles `sheet_bytes` as `sheet_path` onto `base` into `resources` (the
// application's, so the theme's images belong to its windows). On the UI
// thread. Never throws for a bad sheet: an illegal one is a verdict.
[[nodiscard]] SheetVerdict compile_sheet(gui_forms::ApplicationResources &resources, std::string_view sheet_path,
                                         std::string_view sheet_bytes, const ThemeBaseChoice &base);
// Compiles a whole theme package (a manifest and its files, as a theme
// directory holds them) the same way, its findings placed in `sheet_path`
// (the package's sheet). `compiled_text` is that sheet's bytes when the
// package holds it. A package with its own floor stands on it whatever
// `base` is.
[[nodiscard]] SheetVerdict compile_package(gui_forms::ApplicationResources &resources,
                                           const gui_forms::ThemePackage &package, std::string_view sheet_path,
                                           const ThemeBaseChoice &base);

} // namespace theme_editor
