// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#include "editor_panes.hpp"
#include <algorithm>
#include <utility>

namespace theme_editor {
namespace gf = gui_forms;

namespace {

constexpr double gap = 6.0;
constexpr double inspect_width = 90.0;
constexpr double page_button_width = 150.0;
constexpr double open_width = 90.0;
constexpr double compile_width = 100.0;
constexpr double base_width = 180.0;

} // namespace

PreviewPane::PreviewPane(gf::StableId id) : Control(std::move(id)) {}

void PreviewPane::set_parts(std::shared_ptr<gf::CheckBox> inspect, std::vector<std::shared_ptr<gf::Button>> page_buttons,
                            std::shared_ptr<SpecimenStage> stage, std::shared_ptr<gf::Label> info) {
    inspect_ = std::move(inspect);
    page_buttons_ = std::move(page_buttons);
    stage_ = std::move(stage);
    info_ = std::move(info);
    add_child(inspect_);
    for (const std::shared_ptr<gf::Button> &button : page_buttons_)
        add_child(button);
    add_child(stage_);
    add_child(info_);
}

void PreviewPane::arrange(gf::Rect bounds) {
    arrange_self(bounds);
    const double button_top = 5.0;
    const double button_height = pane_bar_height - 10.0;
    double x = 8.0;
    set_child_layout(inspect_, {x, button_top, inspect_width, button_height});
    x += inspect_width + gap;
    for (const std::shared_ptr<gf::Button> &button : page_buttons_) {
        set_child_layout(button, {x, button_top, page_button_width, button_height});
        x += page_button_width + gap;
    }
    const double stage_height = std::max(0.0, bounds.height - pane_bar_height - pane_info_height);
    set_child_layout(stage_, {0.0, pane_bar_height, bounds.width, stage_height});
    set_child_layout(info_, {8.0, pane_bar_height + stage_height + 3.0, std::max(0.0, bounds.width - 16.0),
                             pane_info_height - 6.0});
}

void PreviewPane::on_paint(gf::Painter &painter, gf::Rect) {
    const gf::Rect bounds = committed_arranged_bounds();
    const gf::BasicControlStyle &style = effective_theme().basic_style();
    painter.fill_rect({0, 0, bounds.width, pane_bar_height}, style.face);
    painter.draw_line({0, pane_bar_height - 0.5}, {bounds.width, pane_bar_height - 0.5}, style.border, 1);
    const double info_top = std::max(pane_bar_height, bounds.height - pane_info_height);
    painter.fill_rect({0, info_top, bounds.width, pane_info_height}, style.face);
    painter.draw_line({0, info_top + 0.5}, {bounds.width, info_top + 0.5}, style.border, 1);
}

EditorPane::EditorPane(gf::StableId id) : Control(std::move(id)) {}

void EditorPane::set_parts(std::shared_ptr<gf::Button> open, std::shared_ptr<gf::Button> compile,
                           std::shared_ptr<gf::ComboBox> base, std::shared_ptr<gf::Label> verdict,
                           std::shared_ptr<swiftedit::CodeEditor> code) {
    open_ = std::move(open);
    compile_ = std::move(compile);
    base_ = std::move(base);
    verdict_ = std::move(verdict);
    code_ = std::move(code);
    add_child(open_);
    add_child(compile_);
    add_child(base_);
    add_child(verdict_);
    add_child(code_);
}

void EditorPane::arrange(gf::Rect bounds) {
    arrange_self(bounds);
    const double button_top = 5.0;
    const double button_height = pane_bar_height - 10.0;
    double x = 8.0;
    set_child_layout(open_, {x, button_top, open_width, button_height});
    x += open_width + gap;
    set_child_layout(compile_, {x, button_top, compile_width, button_height});
    x += compile_width + gap;
    set_child_layout(base_, {x, button_top, base_width, button_height});
    x += base_width + gap;
    set_child_layout(verdict_, {x, button_top + 4.0, std::max(0.0, bounds.width - x - 8.0), button_height - 4.0});
    set_child_layout(code_, {0.0, pane_bar_height, bounds.width, std::max(0.0, bounds.height - pane_bar_height)});
}

void EditorPane::on_paint(gf::Painter &painter, gf::Rect) {
    const gf::Rect bounds = committed_arranged_bounds();
    const gf::BasicControlStyle &style = effective_theme().basic_style();
    painter.fill_rect({0, 0, bounds.width, pane_bar_height}, style.face);
    painter.draw_line({0, pane_bar_height - 0.5}, {bounds.width, pane_bar_height - 0.5}, style.border, 1);
}

} // namespace theme_editor
