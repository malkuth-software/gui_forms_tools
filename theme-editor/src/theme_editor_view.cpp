// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#include "theme_editor_view.hpp"
#include "code_editor/theme_bridge.hpp"
#include "malkuth_branding.hpp"
#include "sheet_manifest.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace theme_editor {
namespace gf = gui_forms;
namespace hl = swiftedit::highlight;

const std::string_view starter_sheet =
    "/* A theme sheet. Open one, or edit this: Compile checks it and shows it\n"
    "   on the specimen; with Inspect on, click a control to see its rules. */\n"
    "button { color: role(ink-on-paper); }\n"
    "button::part(face) { border-radius: 6px; }\n";

namespace {

std::string utf8_of(const std::filesystem::path &path) {
    const std::u8string bytes = path.u8string();
    const std::string result(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    return result;
}

std::filesystem::path path_of(const std::string &utf8) {
    const std::u8string bytes(reinterpret_cast<const char8_t *>(utf8.data()), utf8.size());
    const std::filesystem::path result(bytes);
    return result;
}

} // namespace

ThemeEditorView::ThemeEditorView(gf::StableId id) : Control(std::move(id)) {}

ThemeEditorView::~ThemeEditorView() { subscriptions_.clear(); }

std::weak_ptr<ThemeEditorView> ThemeEditorView::observe() {
    const std::shared_ptr<ThemeEditorView> self = std::static_pointer_cast<ThemeEditorView>(shared_from_this());
    const std::weak_ptr<ThemeEditorView> result = self;
    return result;
}

std::shared_ptr<gf::Button> ThemeEditorView::make_button(const char *id, const char *label, Action action,
                                                         std::size_t page) {
    std::shared_ptr<gf::Button> button = gf::make_control<gf::Button>(gf::StableId(std::string_view(id)));
    (*button).text = label;
    subscriptions_.push_back((*button).clicked().subscribe(*this, ButtonListener{observe(), action, page}));
    return button;
}

void ThemeEditorView::initialize_control_tree() {
    licence_ = malkuth_branding::make_licence_line(gf::StableId("theme-editor.licence"));
    add_child(licence_);
    inspect_ = gf::make_control<gf::CheckBox>(gf::StableId("theme-editor.inspect"));
    (*inspect_).text = "&Inspect";
    (*inspect_).checked = true;
    (*inspect_).tool_tip_text = "Click a control to highlight the rules that style it";
    subscriptions_.push_back(
        (*inspect_).checked_changed().subscribe(*this, InspectToggleListener{observe()}));

    stage_ = gf::make_control<SpecimenStage>(gf::StableId("theme-editor.stage"));
    const std::array<const char *, 2U> page_ids{"theme-editor.page.0", "theme-editor.page.1"};
    for (std::size_t index = 0U; index < (*stage_).pages().size() && index < page_ids.size(); ++index) {
        const std::string &title = (*stage_).pages()[index].title;
        page_buttons_.push_back(make_button(page_ids[index], title.c_str(), Action::page, index));
    }
    subscriptions_.push_back((*stage_).inspected().subscribe(*this, InspectListener{observe()}));
    info_ = gf::make_control<gf::Label>(gf::StableId("theme-editor.info"));
    (*info_).use_mnemonic = false;
    (*info_).classes = std::vector<std::string>{"status-line"};

    open_ = make_button("theme-editor.open", "&Open...", Action::open);
    compile_ = make_button("theme-editor.compile", "&Compile", Action::compile);
    (*compile_).tool_tip_text = "Check whether the sheet is legal and show it on the specimen";
    base_choices_ = theme_base_choices();
    base_picker_ = gf::make_control<gf::ComboBox>(gf::StableId("theme-editor.base"));
    std::vector<std::string> titles{};
    titles.reserve(base_choices_.size());
    for (const ThemeBaseChoice &choice : base_choices_)
        titles.push_back(choice.title);
    (*base_picker_).maximum_drop_down_items = titles.size();
    (*base_picker_).items = std::move(titles);
    (*base_picker_).tool_tip_text = "The theme the sheet compiles onto: none, GUI.Theme, or another registered theme";
    show_base();
    subscriptions_.push_back((*base_picker_).selected_index_changed().subscribe(*this, BaseListener{observe()}));
    verdict_label_ = gf::make_control<gf::Label>(gf::StableId("theme-editor.verdict"));
    (*verdict_label_).use_mnemonic = false;
    (*verdict_label_).classes = std::vector<std::string>{"verdict"};
    code_ = gf::make_control<swiftedit::CodeEditor>(gf::StableId("theme-editor.code"));

    // The divider between the two sides, each a pane filling its panel.
    split_ = gf::make_control<gf::SplitContainer>(gf::StableId("theme-editor.split"));
    (*split_).first_minimum = preview_minimum_width;
    (*split_).second_minimum = editor_minimum_width;
    preview_pane_ = gf::make_control<PreviewPane>(gf::StableId("theme-editor.preview"));
    (*preview_pane_).set_parts(inspect_, page_buttons_, stage_, info_);
    (*preview_pane_).dock = gf::DockStyle::fill;
    (*(*split_).first_panel()).add_child(preview_pane_);
    editor_pane_ = gf::make_control<EditorPane>(gf::StableId("theme-editor.editor"));
    (*editor_pane_).set_parts(open_, compile_, base_picker_, verdict_label_, code_);
    (*editor_pane_).dock = gf::DockStyle::fill;
    (*(*split_).second_panel()).add_child(editor_pane_);
    add_child(split_);
    subscriptions_.push_back((*code_).save_requested().subscribe(*this, SaveListener{observe()}));
    subscriptions_.push_back((*code_).changed().subscribe(*this, ChangeListener{observe()}));

    (*code_).load(starter_sheet, file_name_);
    (*verdict_label_).text = "Not compiled yet.";
    (*info_).text = "Inspect is on: click a control on the specimen.";
}

void ThemeEditorView::ButtonListener::operator()(gf::ButtonBase &) const {
    const std::shared_ptr<ThemeEditorView> target = owner.lock();
    if (target)
        (*target).act(action, page);
}

void ThemeEditorView::InspectToggleListener::operator()(bool) const {
    const std::shared_ptr<ThemeEditorView> target = owner.lock();
    if (target)
        (*target).act(Action::inspect_toggle, 0U);
}

void ThemeEditorView::InspectListener::operator()(const gf::Control::Ptr &control) const {
    const std::shared_ptr<ThemeEditorView> target = owner.lock();
    if (target)
        static_cast<void>((*target).inspect(control));
}

void ThemeEditorView::SaveListener::operator()() const {
    const std::shared_ptr<ThemeEditorView> target = owner.lock();
    if (target)
        (*target).save();
}

void ThemeEditorView::ChangeListener::operator()() const {
    const std::shared_ptr<ThemeEditorView> target = owner.lock();
    if (target)
        (*target).refresh_verdict_label();
}

void ThemeEditorView::BaseListener::operator()(stxlib::Optional<std::size_t> index) const {
    const std::shared_ptr<ThemeEditorView> target = owner.lock();
    if (target)
        (*target).base_picked(index);
}

void ThemeEditorView::show_base() {
    if (!base_picker_)
        return;
    std::size_t index = base_choices_.size();
    for (std::size_t slot = 0U; slot < base_choices_.size(); ++slot) {
        if (base_choices_[slot] == base_)
            index = slot;
    }
    showing_base_ = true;
    (*base_picker_).selected_index = index < base_choices_.size() ? stxlib::Optional<std::size_t>::of(index)
                                                                 : stxlib::Optional<std::size_t>::none();
    showing_base_ = false;
}

void ThemeEditorView::base_picked(stxlib::Optional<std::size_t> index) {
    const std::size_t *const slot = index.value();
    if (showing_base_ || slot == nullptr || *slot >= base_choices_.size())
        return;
    try {
        base_ = base_choices_[*slot];
        static_cast<void>(compile());
        report("The sheet compiles onto " + base_.title + ".");
    } catch (const std::exception &failure) {
        report_error(failure);
    }
}

void ThemeEditorView::choose_base(const ThemeBaseChoice &base) {
    base_ = base;
    show_base();
    static_cast<void>(compile());
}

void ThemeEditorView::act(Action action, std::size_t page) {
    try {
        switch (action) {
        case Action::open:
            choose_and_open();
            break;
        case Action::compile:
            static_cast<void>(compile());
            break;
        case Action::inspect_toggle:
            (*stage_).set_inspecting((*inspect_).checked.read());
            report((*inspect_).checked.read() ? "Inspect is on: click a control on the specimen."
                                              : "Inspect is off: the specimen's controls respond as usual.");
            break;
        case Action::page:
            (*stage_).show_page(page);
            break;
        }
    } catch (const std::exception &failure) {
        report_error(failure);
    }
}

gf::ApplicationResources &ThemeEditorView::compile_resources() {
    gf::Application *const application = gf::Application::current();
    if (application && (*application).resources())
        return *(*application).resources();
    if (!own_resources_)
        own_resources_ = std::make_shared<gf::ApplicationResources>();
    return *own_resources_;
}

std::string ThemeEditorView::sheet_path() const {
    const std::string result = package_sheet_path(file_name_);
    return result;
}

void ThemeEditorView::open_file(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        throw std::runtime_error("Cannot read " + utf8_of(path));
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (in.bad())
        throw std::runtime_error("Cannot read " + utf8_of(path));
    path_ = path;
    file_name_ = utf8_of(path.filename());
    (*code_).load(text, file_name_);
    // The base theme.json beside the sheet names; without one the sheet
    // stands alone.
    const ManifestBase named = read_manifest_base(path);
    base_ = named.base.has_value() ? *named.base : standing_alone();
    show_base();
    static_cast<void>(compile());
    if (named.malformed)
        report("theme.json beside the sheet is not a JSON object; the sheet stands alone.");
    else if (!named.unknown.empty())
        report("theme.json names the base " + named.unknown +
               ", which GUI.Forms does not register; the sheet stands alone.");
}

void ThemeEditorView::open_text(std::string_view text, std::string_view file_name) {
    // Not a file yet: Save asks where.
    path_.clear();
    file_name_ = file_name.empty() ? std::string(untitled_name) : std::string(file_name);
    (*code_).load(text, file_name_);
    static_cast<void>(compile());
}

void ThemeEditorView::save_to(const std::filesystem::path &path) {
    const std::string text = (*code_).text();
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out)
        throw std::runtime_error("Cannot write " + utf8_of(path));
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.close();
    if (!out)
        throw std::runtime_error("Cannot write " + utf8_of(path));
    path_ = path;
    file_name_ = utf8_of(path.filename());
    (*code_).mark_saved();
    // The base goes in theme.json beside the sheet, unless a package's own
    // manifest is there.
    const bool recorded = write_manifest_base(path, text, base_);
    std::string line = "Saved " + utf8_of(path);
    if (recorded)
        line += " on " + base_.title + " (theme.json)";
    else if (read_manifest_base(path).malformed)
        line += "; theme.json there is not a JSON object, so it is left as it is and the base is not recorded";
    else
        line += "; theme.json there is a package's own, so the base is not recorded";
    report(line);
}

const SheetVerdict &ThemeEditorView::compile() {
    gf::ApplicationResources &resources = compile_resources();
    const std::string path = sheet_path();
    SheetVerdict verdict = compile_sheet(resources, path, (*code_).text(), base_);
    (*code_).set_diagnostics(verdict.diagnostics, hl::ColumnUnit::unicode_scalar);
    if (verdict.legal)
        (*stage_).apply_theme(verdict.theme);
    (*code_).clear_rules();
    verdict_ = std::move(verdict);
    refresh_verdict_label();
    const gf::Control::Ptr selected = (*stage_).selected();
    if (selected && (*verdict_).legal)
        static_cast<void>(inspect(selected));
    return *verdict_;
}

bool ThemeEditorView::stale() const {
    const bool result = !verdict_ || (*verdict_).compiled_text != (*code_).text();
    return result;
}

std::size_t ThemeEditorView::inspect(const gf::Control::Ptr &control) {
    if (!control)
        return 0U;
    const std::string name = control_type_name(*control) + " " + std::string((*control).stable_id().value());
    if (!verdict_ || !(*verdict_).legal || !(*verdict_).theme) {
        (*code_).clear_rules();
        report(name + ": compile a legal sheet to see the rules that style it.");
        return 0U;
    }
    offsets_.clear();
    swiftedit::append_rule_offsets(*(*verdict_).theme, *control, control_visual_role(*control), sheet_path(),
                                   offsets_);
    (*code_).set_rule_offsets(offsets_);
    const std::size_t count = (*code_).document().rules().items().size();
    std::string line = name + ": " + std::to_string(count) + (count == 1U ? " rule styles it" : " rules style it");
    if (count == 0U)
        line += base_.kind == BaseKind::none ? " (no base: the engine's defaults)"
                                             : " (the base, " + base_.title + ", alone)";
    if (stale())
        line += "; edited since the last Compile, so compile again to refresh";
    report(line + ".");
    if (count > 0U && (*code_).text_control()) {
        (*(*code_).text_control()).select(gf::Utf8Offset(0U), gf::Utf8Offset(0U));
        static_cast<void>((*code_).go_to_next_rule());
    }
    return count;
}

void ThemeEditorView::refresh_verdict_label() {
    if (!verdict_label_)
        return;
    if (!verdict_) {
        (*verdict_label_).text = "Not compiled yet.";
        return;
    }
    std::string line = (*verdict_).summary();
    if (stale())
        line += "  Edited since; compile again.";
    (*verdict_label_).text = line;
    (*verdict_label_).classes =
        std::vector<std::string>{"verdict", (*verdict_).legal ? "verdict-legal" : "verdict-refused"};
}

void ThemeEditorView::choose_and_open() {
    const gf::BorrowedPointer<gf::Window> owner = window();
    if (!owner)
        return;
    if (!open_dialog_)
        open_dialog_ = std::make_unique<gf::OpenFileDialog>();
    gf::OpenFileDialog &dialog = *open_dialog_;
    dialog.title = "Open Theme Sheet";
    dialog.filter = "Theme sheets|*.css|All files|*.*";
    dialog.multiselect = false;
    if (!path_.empty())
        dialog.initial_directory = utf8_of(path_.parent_path());
    const gf::DialogResult answer = dialog.show_dialog(*owner);
    if (answer != gf::DialogResult::ok || dialog.file_names().empty())
        return;
    open_file(path_of(dialog.file_names().front()));
}

void ThemeEditorView::save() {
    try {
        if (!path_.empty()) {
            save_to(path_);
            return;
        }
        const gf::BorrowedPointer<gf::Window> owner = window();
        if (!owner)
            return;
        if (!save_dialog_)
            save_dialog_ = std::make_unique<gf::SaveFileDialog>();
        gf::SaveFileDialog &dialog = *save_dialog_;
        dialog.title = "Save Theme Sheet";
        dialog.filter = "Theme sheets|*.css|All files|*.*";
        dialog.default_ext = "css";
        dialog.file_name = file_name_;
        const gf::DialogResult answer = dialog.show_dialog(*owner);
        if (answer != gf::DialogResult::ok)
            return;
        save_to(path_of(dialog.file_name.read()));
    } catch (const std::exception &failure) {
        report_error(failure);
    }
}

std::optional<std::filesystem::path> ThemeEditorView::choose_capture_directory() {
    const gf::BorrowedPointer<gf::Window> owner = window();
    if (!owner)
        return std::nullopt;
    if (!folder_dialog_)
        folder_dialog_ = std::make_unique<gf::FolderBrowserDialog>();
    gf::FolderBrowserDialog &dialog = *folder_dialog_;
    dialog.description = "Choose where to write the captures";
    if (!capture_directory_.empty())
        dialog.initial_directory = utf8_of(capture_directory_);
    const gf::DialogResult answer = dialog.show_dialog(*owner);
    if (answer != gf::DialogResult::ok || dialog.selected_path.read().empty())
        return std::nullopt;
    capture_directory_ = path_of(dialog.selected_path.read());
    return capture_directory_;
}

void ThemeEditorView::capture_everything() {
    const gf::BorrowedPointer<gf::Window> owner = window();
    if (!owner)
        return;
    const std::optional<std::filesystem::path> directory = choose_capture_directory();
    if (!directory)
        return;
    std::vector<std::size_t> pages{};
    for (std::size_t index = 0U; index < (*stage_).pages().size(); ++index)
        pages.push_back(index);
    const CaptureReport shown = capture_pages(*owner, *stage_, pages, *directory);
    const CaptureReport sheet = capture_sheet(*owner, *stage_, pages, *directory);
    report(shown.message + " " + sheet.message);
}

void ThemeEditorView::on_key_preview(gf::KeyEvent &event) {
    if (event.action != gf::KeyAction::down || event.handled)
        return;
    const gf::Modifier hidden = gf::Modifier::control | gf::Modifier::shift;
    if (event.physical_key != gf::PhysicalKey::f12 || event.modifiers != hidden)
        return;
    event.handled = true;
    try {
        capture_everything();
    } catch (const std::exception &failure) {
        report_error(failure);
    }
}

void ThemeEditorView::place_divider(double preview_width) {
    (*split_).splitter_distance = preview_width;
    divider_placed_ = true;
}

void ThemeEditorView::report(const std::string &message) {
    if (info_)
        (*info_).text = message;
}

void ThemeEditorView::report_error(const std::exception &failure) { report(std::string("Error: ") + failure.what()); }

void ThemeEditorView::ScreenshotTick::operator()(gf::FrameTime) const {
    const std::shared_ptr<ThemeEditorView> target = owner.lock();
    if (!target)
        return;
    if (!(*target).screenshot_step()) {
        (*target).screenshot_frame_.disconnect();
        static_cast<void>((*target).screenshot_handle_.request_close());
    }
}

void ThemeEditorView::take_screenshots(std::filesystem::path directory, gf::ApplicationWindowHandle handle) {
    const gf::BorrowedPointer<gf::Window> owner = window();
    if (!owner)
        throw std::logic_error("Screenshots need the editor in a window.");
    std::filesystem::create_directories(directory);
    screenshot_directory_ = std::move(directory);
    screenshot_handle_ = handle;
    screenshot_next_ = 0U;
    // A tick a few frames apart, so each state is painted before it is taken.
    const gf::FrameTime first = gf::FrameClock::now() + std::chrono::milliseconds(250);
    screenshot_frame_ = (*owner).schedule_ui_timer(*this, gf::FrameInterval(std::chrono::milliseconds(250)), first,
                                                   ScreenshotTick{observe()});
}

void ThemeEditorView::screenshot(const char *state) {
    const gf::BorrowedPointer<gf::Window> owner = window();
    const std::filesystem::path file = screenshot_directory_ / (std::string("theme_editor_") + state + ".png");
    try {
        const CaptureReport result = capture_control(*owner, shared_from_this(), file);
        if (result.written.empty())
            screenshot_failures_.push_back(std::string(state) + ": " + result.message);
    } catch (const std::exception &failure) {
        screenshot_failures_.push_back(std::string(state) + ": " + failure.what());
    }
}

bool ThemeEditorView::screenshot_step() {
    const std::size_t step = screenshot_next_;
    ++screenshot_next_;
    const double width = committed_arranged_bounds().width;
    switch (step) {
    case 0U: {
        // The starter sheet compiled, the OK button inspected, the divider
        // as far left as it goes: the specimen's cards in one column.
        static_cast<void>(compile());
        (*stage_).show_page(0U);
        const gf::Control::Ptr ok = (*stage_).find_control("specimen.ok");
        (*stage_).select(ok);
        place_divider(preview_minimum_width);
        return true;
    }
    case 1U:
        screenshot("narrow");
        return true;
    case 2U:
        // The divider as far right as it goes: the cards in rows.
        place_divider(width - editor_minimum_width);
        return true;
    case 3U:
        screenshot("wide");
        return true;
    case 4U: {
        (*stage_).show_page(1U);
        const gf::Control::Ptr track = (*stage_).find_control("specimen.track");
        (*stage_).select(track);
        place_divider(std::floor(width * 0.55));
        return true;
    }
    case 5U:
        screenshot("values");
        return true;
    case 6U:
        open_text("button { color: role(ink-on-paper); }\n"
                  "label { colr: red; }\n"
                  "check-box { color: }\n",
                  "broken.theme.css");
        return true;
    case 7U:
        screenshot("refused");
        return true;
    case 8U: {
        const gf::BorrowedPointer<gf::Window> owner = window();
        open_text(starter_sheet, "");
        std::vector<std::size_t> pages{};
        for (std::size_t index = 0U; index < (*stage_).pages().size(); ++index)
            pages.push_back(index);
        try {
            const CaptureReport sheet = capture_sheet(*owner, *stage_, pages, screenshot_directory_);
            if (sheet.written.empty()) {
                screenshot_failures_.push_back("controls: " + sheet.message);
            } else {
                const std::filesystem::path renamed = screenshot_directory_ / "theme_editor_controls.png";
                std::filesystem::rename(screenshot_directory_ / "controls.png", renamed);
                std::filesystem::rename(screenshot_directory_ / "controls.json",
                                        screenshot_directory_ / "theme_editor_controls.json");
            }
        } catch (const std::exception &failure) {
            screenshot_failures_.push_back(std::string("controls: ") + failure.what());
        }
        return false;
    }
    default:
        return false;
    }
}

void ThemeEditorView::arrange(gf::Rect bounds) {
    arrange_self(bounds);
    // The licence line along the top, the divided sides below it. The
    // divider starts at 45 % of the width; after that it stays where it was
    // put (the splitter keeps its distance and clamps it).
    const double line = malkuth_branding::licence_line_height;
    set_child_layout(licence_, {8.0, 2.0, std::max(0.0, bounds.width - 16.0), line - 4.0});
    set_child_layout(split_, {0.0, line, bounds.width, std::max(0.0, bounds.height - line)});
    if (!divider_placed_ && bounds.width > preview_minimum_width + editor_minimum_width)
        place_divider(std::max(preview_minimum_width, std::floor(bounds.width * 0.45)));
}

void ThemeEditorView::on_paint(gf::Painter &painter, gf::Rect) {
    const gf::Rect bounds = committed_arranged_bounds();
    const gf::BasicControlStyle &style = effective_theme().basic_style();
    const double line = malkuth_branding::licence_line_height;
    painter.fill_rect({0, 0, bounds.width, line}, style.face);
    painter.draw_line({0, line - 0.5}, {bounds.width, line - 0.5}, style.border, 1);
}

} // namespace theme_editor
