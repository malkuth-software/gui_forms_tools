// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#include "specimen_stage.hpp"
#include "specimen_choices_form.hpp" // generated from forms/specimen_choices.form
#include "specimen_values_form.hpp"  // generated from forms/specimen_values.form
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace theme_editor {
namespace gf = gui_forms;

namespace {

bool holds(gf::Rect bounds, gf::Point point) noexcept {
    const bool result = point.x >= bounds.x && point.y >= bounds.y && point.x < bounds.x + bounds.width &&
                        point.y < bounds.y + bounds.height;
    return result;
}

// The deepest visible descendant of `control` (or `control`) holding `point`.
// Later children are drawn over earlier ones, so they are tried first.
gf::Control::Ptr deepest_at(const gf::Control::Ptr &control, gf::Point point) {
    if (!(*control).visible.read() || !holds((*control).absolute_bounds(), point))
        return nullptr;
    const std::span<const gf::Control::Ptr> children = (*control).children();
    for (std::size_t index = children.size(); index > 0U; --index) {
        const gf::Control::Ptr found = deepest_at(children[index - 1U], point);
        if (found)
            return found;
    }
    return control;
}

gf::Control::Ptr find_by_id(const gf::Control::Ptr &control, std::string_view id) {
    if ((*control).stable_id().value() == id)
        return control;
    for (const gf::Control::Ptr &child : (*control).children()) {
        const gf::Control::Ptr found = find_by_id(child, id);
        if (found)
            return found;
    }
    return nullptr;
}

void append_leaves(const gf::Control::Ptr &control, bool include_self, std::vector<gf::Control::Ptr> &out) {
    const std::span<const gf::Control::Ptr> children = (*control).children();
    if (children.empty()) {
        if (include_self)
            out.push_back(control);
        return;
    }
    for (const gf::Control::Ptr &child : children)
        append_leaves(child, true, out);
}

} // namespace

std::string control_type_name(const gf::Control &control) {
    const std::string result(control.anatomy().control_id);
    return result;
}

gf::ControlVisualRole control_visual_role(const gf::Control &control) {
    const std::string_view type = control.anatomy().control_id;
    if (type == "button")
        return gf::ControlVisualRole::button;
    if (type == "check_box" || type == "radio_button")
        return gf::ControlVisualRole::choice;
    if (type == "text_box" || type == "combo_box" || type == "list_box" || type == "numeric_up_down")
        return gf::ControlVisualRole::editor;
    if (type == "link_label")
        return gf::ControlVisualRole::link;
    if (type == "progress_bar" || type == "track_bar")
        return gf::ControlVisualRole::progress;
    return gf::ControlVisualRole::panel;
}

SpecimenStage::SpecimenStage(gf::StableId id) : Control(std::move(id)) {}

void SpecimenStage::initialize_control_tree() {
    const std::shared_ptr<ChoicesPage> choices = ChoicesPage::make();
    const std::shared_ptr<ValuesPage> values = ValuesPage::make();
    // A stage too short for its cards scrolls rather than cutting them off.
    flows_.push_back((*choices).specimen_choices_flow);
    flows_.push_back((*values).specimen_values_flow);
    for (const std::shared_ptr<gf::FlexPanel> &flow : flows_)
        (*flow).auto_scroll = true;
    // Collections are the program's data, not the form's.
    (*(*values).specimen_combo).items = std::vector<std::string>{"Light", "Dark", "High contrast"};
    (*(*values).specimen_list).items =
        std::vector<std::string>{"Button", "Check box", "Radio button", "Text box", "Track bar"};
    pages_.push_back(SpecimenPage{"choices", "Buttons and choices", choices});
    pages_.push_back(SpecimenPage{"values", "Text and values", values});
    for (const SpecimenPage &page : pages_) {
        add_child(page.root);
        (*page.root).visible = false;
    }
    (*pages_.front().root).visible = true;
}

void SpecimenStage::show_page(std::size_t index) {
    if (index >= pages_.size())
        throw std::out_of_range("The specimen has no such page.");
    (*pages_[current_].root).visible = false;
    current_ = index;
    (*pages_[current_].root).visible = true;
    const gf::Control::Ptr chosen = selected_.lock();
    if (chosen) {
        std::vector<gf::Control::Ptr> on_page{};
        on_page.push_back(pages_[current_].root);
        bool found = false;
        while (!on_page.empty() && !found) {
            const gf::Control::Ptr next = on_page.back();
            on_page.pop_back();
            found = next == chosen;
            const std::span<const gf::Control::Ptr> children = (*next).children();
            on_page.insert(on_page.end(), children.begin(), children.end());
        }
        if (!found)
            selected_.reset();
    }
    invalidate(gf::Dirty::layout);
}

gf::Control::Ptr SpecimenStage::control_at(gf::Point window_point) const {
    if (pages_.empty())
        return nullptr;
    const gf::Control::Ptr found = deepest_at(pages_[current_].root, window_point);
    return found;
}

void SpecimenStage::select(const gf::Control::Ptr &control) {
    const gf::Control::Ptr previous = selected_.lock();
    selected_ = control;
    if (control && control != previous)
        inspected_.emit(control);
}

gf::Control::Ptr SpecimenStage::find_control(std::string_view id) const {
    for (const SpecimenPage &page : pages_) {
        const gf::Control::Ptr found = find_by_id(page.root, id);
        if (found)
            return found;
    }
    return nullptr;
}

void SpecimenStage::apply_theme(std::shared_ptr<const gf::Theme> theme) {
    if (theme)
        set_theme_override(std::move(theme));
    else
        clear_theme_override();
}

void SpecimenStage::append_leaf_controls(std::size_t index, std::vector<gf::Control::Ptr> &out) const {
    if (index >= pages_.size())
        throw std::out_of_range("The specimen has no such page.");
    append_leaves(pages_[index].root, false, out);
}

void SpecimenStage::arrange(gf::Rect bounds) {
    arrange_self(bounds);
    // The height the wrapped cards take at this width, less room for a
    // vertical scroll bar so the cards measured are the cards laid out.
    const double scroll_bar_room = 24.0;
    const double flow_width = std::max(0.0, bounds.width - scroll_bar_room);
    for (const std::shared_ptr<gf::FlexPanel> &flow : flows_) {
        const gf::Size needed = (*flow).measure({flow_width, std::numeric_limits<double>::infinity()});
        const gf::Size minimum{0.0, needed.height};
        if ((*flow).auto_scroll_min_size.read() != minimum)
            (*flow).auto_scroll_min_size = minimum;
    }
    for (const SpecimenPage &page : pages_)
        set_child_layout(page.root, {0.0, 0.0, bounds.width, bounds.height});
}

void SpecimenStage::on_pointer_preview(gf::PointerEvent &event) {
    if (!inspecting_ || event.action != gf::PointerAction::down || event.button != gf::PointerButton::primary)
        return;
    const gf::Control::Ptr found = control_at(event.position);
    if (!found)
        return;
    // The press inspects; the control under it does not see it.
    event.handled = true;
    select(found);
}

} // namespace theme_editor
