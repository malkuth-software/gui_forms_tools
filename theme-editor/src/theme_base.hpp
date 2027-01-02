// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#pragma once
// The base a sheet compiles onto, which the editor's base picker and the
// palette's --base choose. GUI.Theme is the house theme, but a sheet by
// someone else need not stand on it, so the choices are:
// - none: the sheet stands alone, over the engine's defaults
//   (ThemeCompileOptions::bare_base);
// - GUI.Theme Depth and GUI.Theme Color;
// - every other theme the registry lists (built_in_themes()), by its id
//   (ThemeCompileOptions::base_theme).
// No list of themes is kept here. A new sheet starts on Depth. A sheet
// opened from a file takes the base its manifest names (sheet_manifest.hpp)
// and stands alone without one.
#include <gui_forms/gui_forms.hpp>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace theme_editor {

enum class BaseKind : std::uint8_t { none, depth, color, registered };

struct ThemeBaseChoice final {
    BaseKind kind{BaseKind::depth};
    // The registered theme's id (registry storage, valid for the process);
    // for Depth and Color, GUI.Theme's. Empty for none.
    std::string_view id{};
    // What the picker shows.
    std::string title{};
    friend bool operator==(const ThemeBaseChoice &left, const ThemeBaseChoice &right) noexcept {
        return left.kind == right.kind && left.id == right.id;
    }
};

// None, Depth, Color, then every theme built_in_themes() lists other than
// GUI.Theme, in the registry's order.
[[nodiscard]] std::vector<ThemeBaseChoice> theme_base_choices();
// A new sheet's base: GUI.Theme Depth.
[[nodiscard]] ThemeBaseChoice new_sheet_base();
// The base of an opened sheet whose manifest names none: the sheet
// standing alone.
[[nodiscard]] ThemeBaseChoice standing_alone();
// The choice a word names: `none`, `depth`, `color`, or a registered id
// (built_in_theme_named, so a deprecated id too); none when it names none.
[[nodiscard]] std::optional<ThemeBaseChoice> base_named(std::string_view word);
// Writes `base` into `options`; `options` borrows the registry's id.
void apply_base(const ThemeBaseChoice &base, gui_forms::ThemeCompileOptions &options);

} // namespace theme_editor
