// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#pragma once
// The two sides of the theme editor's splitter. Each pane lays out its own
// bar and content, so the divider (a SplitContainer the user drags) only
// moves the boundary between them.
//
// PreviewPane, the left side: the Inspect box and the page buttons in its
// bar, the specimen below, and the status line under it.
// EditorPane, the right side: Open, Compile, the base picker and the verdict
// in its bar, the rule text (gfedit's CodeEditor) below.
//
// The panes own their children through the control tree; the view keeps
// shared handles to the same controls to act on them.
#include "specimen_stage.hpp"
#include "code_editor/code_editor.hpp"
#include <gui_forms/gui_forms.hpp>
#include <memory>
#include <vector>

namespace theme_editor {

// The height of a pane's bar and of the preview's status line.
inline constexpr double pane_bar_height = 36.0;
inline constexpr double pane_info_height = 24.0;
// The narrowest each side may be dragged: the preview holds its bar (Inspect
// and two page buttons) and one specimen card; the editor its bar's buttons
// and a readable line of rules.
inline constexpr double preview_minimum_width = 430.0;
inline constexpr double editor_minimum_width = 400.0;

class PreviewPane final : public gui_forms::Control {
public:
    explicit PreviewPane(gui_forms::StableId id);
    // Adds the parts as children, in tab order.
    void set_parts(std::shared_ptr<gui_forms::CheckBox> inspect,
                   std::vector<std::shared_ptr<gui_forms::Button>> page_buttons,
                   std::shared_ptr<SpecimenStage> stage, std::shared_ptr<gui_forms::Label> info);
    void arrange(gui_forms::Rect bounds) override;
    void on_paint(gui_forms::Painter &painter, gui_forms::Rect damage) override;

private:
    std::shared_ptr<gui_forms::CheckBox> inspect_{};
    std::vector<std::shared_ptr<gui_forms::Button>> page_buttons_{};
    std::shared_ptr<SpecimenStage> stage_{};
    std::shared_ptr<gui_forms::Label> info_{};
};

class EditorPane final : public gui_forms::Control {
public:
    explicit EditorPane(gui_forms::StableId id);
    // Adds the parts as children, in tab order.
    void set_parts(std::shared_ptr<gui_forms::Button> open, std::shared_ptr<gui_forms::Button> compile,
                   std::shared_ptr<gui_forms::ComboBox> base, std::shared_ptr<gui_forms::Label> verdict,
                   std::shared_ptr<swiftedit::CodeEditor> code);
    void arrange(gui_forms::Rect bounds) override;
    void on_paint(gui_forms::Painter &painter, gui_forms::Rect damage) override;

private:
    std::shared_ptr<gui_forms::Button> open_{};
    std::shared_ptr<gui_forms::Button> compile_{};
    std::shared_ptr<gui_forms::ComboBox> base_{};
    std::shared_ptr<gui_forms::Label> verdict_{};
    std::shared_ptr<swiftedit::CodeEditor> code_{};
};

} // namespace theme_editor
