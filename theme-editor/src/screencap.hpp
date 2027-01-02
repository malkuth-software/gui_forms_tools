// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#pragma once
// The screencap utensil: captures the specimen as the window last laid it
// out, through GUI.Forms' control snapshots (the host's own CPU raster, at
// the window's scale; a page is captured whole, beyond the window's edge),
// and writes PNG files for reference work. The palette
// (palette.hpp) draws every stock control without a window; this utensil
// captures the editor's own specimen pages in its window.
//
// - capture_pages writes one PNG per chosen page, "<page>.png".
// - capture_sheet captures every control of the chosen pages one by one and
//   arranges them on a contact sheet (capture_sheet.hpp), writing
//   "controls.png" and "controls.json".
//
// Both show each page in turn and return to the page that was shown. A
// headless window has no framebuffer painter unless an
// gui_forms::OffscreenAttachment gives it one; without one it captures
// nothing and says so. Files are replaced; the directory must exist.
#include "specimen_stage.hpp"
#include <filesystem>
#include <gui_forms/gui_forms.hpp>
#include <span>
#include <string>
#include <vector>

namespace theme_editor {

struct CaptureReport final {
    std::vector<std::filesystem::path> written{};
    // One line for the status bar.
    std::string message{};
};

// Writes `control` as the window last laid it out to `file` (a PNG).
[[nodiscard]] CaptureReport capture_control(gui_forms::Window &window, const gui_forms::Control::Ptr &control,
                                            const std::filesystem::path &file);
[[nodiscard]] CaptureReport capture_pages(gui_forms::Window &window, SpecimenStage &stage,
                                          std::span<const std::size_t> pages, const std::filesystem::path &directory);
[[nodiscard]] CaptureReport capture_sheet(gui_forms::Window &window, SpecimenStage &stage,
                                          std::span<const std::size_t> pages, const std::filesystem::path &directory);

} // namespace theme_editor
