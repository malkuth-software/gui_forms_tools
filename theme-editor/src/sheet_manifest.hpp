// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#pragma once
// The manifest the editor keeps beside a saved sheet: theme.json in the
// sheet's folder, a gui-forms-theme/2 package naming the sheet (with its
// SHA-256) and the base it compiles onto (`"base"`, and `"base-variant"`
// for GUI.Theme Color), so the folder loads as a package on that base and
// the editor opens the sheet on it again.
//
// Saving writes theme.json when the folder has none or the editor wrote
// the one there (its `"provenance"` is the editor's); a package's own
// manifest is never replaced, nor is one that is not a JSON object, and
// the base is then not recorded. Opening reads the base from theme.json
// when it names the opened sheet; a sheet without one stands alone. The
// manifest is read and written with stx_json, the SDK's JSON package.
#include "theme_base.hpp"
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace theme_editor {

// The manifest's `"provenance"` when the editor wrote it.
inline constexpr std::string_view editor_manifest_provenance = "theme-editor";

// The manifest for `sheet_bytes` saved as `sheet_file` (a file name) on
// `base`.
[[nodiscard]] std::string sheet_manifest(std::string_view sheet_file, std::string_view sheet_bytes,
                                         const ThemeBaseChoice &base);

// What theme.json in `sheet`'s folder says of the sheet's base.
struct ManifestBase final {
    // Whether theme.json exists there, and whether it is one JSON object.
    bool present{};
    bool malformed{};
    // Whether it names `sheet` as its sheet.
    bool names_sheet{};
    // Whether the editor wrote it.
    bool written_by_editor{};
    // The base it names; none when it names none, or one the registry
    // does not hold (then `unknown` holds the id).
    std::optional<ThemeBaseChoice> base{};
    std::string unknown{};
};
[[nodiscard]] ManifestBase read_manifest_base(const std::filesystem::path &sheet);

// Writes theme.json beside `sheet` for `sheet_bytes` on `base`, as the
// rules above allow; returns whether it wrote it. Throws
// std::runtime_error when the write fails.
bool write_manifest_base(const std::filesystem::path &sheet, std::string_view sheet_bytes, const ThemeBaseChoice &base);

} // namespace theme_editor
