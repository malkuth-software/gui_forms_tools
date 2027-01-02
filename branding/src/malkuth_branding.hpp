// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#pragma once
// The branding every GUI.Forms tools program carries: the vendor in the
// title bar and one thin licence line along the top of the window (the
// repository's licence, PolyForm Noncommercial 1.0.0), under the menu where there is one. No splash and no nag.
//
// A tool calls branded_title for its window title and puts the control
// make_licence_line returns at the top of its client area, licence_line_height
// tall. The line's look is the tool's theme's: class `licence-line`.
#include <gui_forms/gui_forms.hpp>
#include <memory>
#include <string>
#include <string_view>

namespace malkuth_branding {

inline constexpr std::string_view vendor_title = "MALKUTH SOFTWARE CONSULTING";
// UTF-8; the separator is U+00B7 MIDDLE DOT.
inline constexpr std::string_view licence_text =
    "PolyForm Noncommercial 1.0.0 \xC2\xB7 Consulting and support: malkuthsoft.com";
inline constexpr std::string_view licence_line_class = "licence-line";
// The line's height in logical pixels.
inline constexpr double licence_line_height = 20.0;

// "<tool name> - MALKUTH SOFTWARE CONSULTING"; the vendor alone for an empty name.
[[nodiscard]] std::string branded_title(std::string_view tool_name);

// The licence line: a label holding licence_text, class licence-line, with
// no mnemonic. The caller adds it to its tree and places it.
[[nodiscard]] std::shared_ptr<gui_forms::Label> make_licence_line(gui_forms::StableId id);

} // namespace malkuth_branding
