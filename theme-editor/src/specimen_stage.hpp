// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#pragma once
// The specimen: pages of stock controls (forms/specimen_*.form) that wear
// the sheet being edited. One page shows at a time.
//
// Inspecting: while on, a primary press on the stage does not reach the
// control under it; the stage selects that control instead and raises
// `inspected` with it, so the editor can highlight the rules that style it.
// Off, the controls behave as they normally do, so states (hover, focus,
// pressed, checked) can be tried against the sheet.
//
// The edited theme is applied to the stage alone (a theme override on its
// subtree), so the editor's own controls keep the application's theme.
#include <gui_forms/gui_forms.hpp>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace theme_editor {

struct SpecimenPage final {
    // The page's name in file names and the manifest ("choices").
    std::string name{};
    // Its title on the page buttons ("Buttons and choices").
    std::string title{};
    gui_forms::Control::Ptr root{};
};

// The kind of control, as the control schema names it ("button",
// "check_box"; the anatomy's id).
[[nodiscard]] std::string control_type_name(const gui_forms::Control &control);
// The visual role the rule query asks for `control`'s recipe in: buttons
// are button, check and radio boxes choice, fields and lists editor, links
// link, ranges progress, everything else panel.
[[nodiscard]] gui_forms::ControlVisualRole control_visual_role(const gui_forms::Control &control);

class SpecimenStage final : public gui_forms::Control {
public:
    static constexpr bool initialize_tree_after_construction = true;

    explicit SpecimenStage(gui_forms::StableId id);
    // make_control's step: makes the pages from their forms and fills the
    // lists they show.
    void initialize_control_tree();

    [[nodiscard]] std::span<const SpecimenPage> pages() const noexcept { return pages_; }
    [[nodiscard]] std::size_t current_page() const noexcept { return current_; }
    // Shows page `index`; out of range is std::out_of_range. The selection
    // is cleared when it belongs to another page.
    void show_page(std::size_t index);

    void set_inspecting(bool inspecting) noexcept { inspecting_ = inspecting; }
    [[nodiscard]] bool inspecting() const noexcept { return inspecting_; }

    // The deepest control of the shown page whose bounds hold `window_point`
    // (window coordinates), or null when the point is outside every one; the
    // page itself counts.
    [[nodiscard]] gui_forms::Control::Ptr control_at(gui_forms::Point window_point) const;
    // Selects `control` (null clears) and raises `inspected` when it changes
    // to a control.
    void select(const gui_forms::Control::Ptr &control);
    [[nodiscard]] gui_forms::Control::Ptr selected() const noexcept { return selected_.lock(); }
    // The control on any page with stable ID `id`, or null.
    [[nodiscard]] gui_forms::Control::Ptr find_control(std::string_view id) const;
    [[nodiscard]] gui_forms::Event<const gui_forms::Control::Ptr &> &inspected() noexcept { return inspected_; }

    // Shows the specimen in `theme` (null: the application's again).
    void apply_theme(std::shared_ptr<const gui_forms::Theme> theme);

    // Appends page `index`'s controls that have no children (each control
    // once, depth first in document order): the units the screencap utensil
    // captures one by one. A group box and its contents are captured as
    // their parts; the page capture shows them together.
    void append_leaf_controls(std::size_t index, std::vector<gui_forms::Control::Ptr> &out) const;

    void arrange(gui_forms::Rect bounds) override;
    void on_pointer_preview(gui_forms::PointerEvent &event) override;

private:
    std::vector<SpecimenPage> pages_{};
    // Each page's card flow (a flex panel that wraps), in page order; the
    // page owns it. arrange gives it the scroll height its wrapped cards
    // need: FlexPanel's auto_scroll counts overflow along the main axis
    // only, not the wrapped lines below the viewport.
    std::vector<std::shared_ptr<gui_forms::FlexPanel>> flows_{};
    std::size_t current_{};
    bool inspecting_{true};
    // Observes; the page owns the control.
    std::weak_ptr<gui_forms::Control> selected_{};
    gui_forms::Event<const gui_forms::Control::Ptr &> inspected_{};
};

} // namespace theme_editor
