// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
// The theme editor's view in a headless window: Compile on a legal and a
// refused sheet, rule highlighting for an inspected control, the specimen's
// pages and hit testing, saving, and the screencap's answer where nothing
// can be drawn offscreen.
#include "malkuth_branding.hpp"
#include "screencap.hpp"
#include "theme_editor_theme.hpp"
#include "theme_editor_view.hpp"
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace gf = gui_forms;
namespace te = theme_editor;

void check(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(message);
}

bool label_contains(const gf::Label &label, std::string_view words) {
    const std::string text(label.text.read());
    const bool result = text.find(words) != std::string::npos;
    return result;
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

std::filesystem::path scratch_directory() {
    const std::filesystem::path directory = std::filesystem::temp_directory_path() / "theme-editor-view-tests";
    std::filesystem::create_directories(directory);
    return directory;
}

const char *const refused_sheet = "button { color: role(ink-on-paper); }\n"
                                  "label { colr: red; }\n"
                                  "check-box { color: }\n";

// Every leaf control of `page` lies inside the stage horizontally: the
// specimen's cards wrap to the width they get instead of being cut off.
bool page_fits_stage(const te::ThemeEditorView &view, std::size_t page) {
    std::vector<gf::Control::Ptr> leaves{};
    (*view.stage()).append_leaf_controls(page, leaves);
    const gf::Rect stage = (*view.stage()).absolute_bounds();
    bool fits = !leaves.empty();
    for (const gf::Control::Ptr &leaf : leaves) {
        const gf::Rect area = (*leaf).absolute_bounds();
        if (area.x < stage.x || area.x + area.width > stage.x + stage.width + 0.5)
            fits = false;
    }
    return fits;
}

// The divider moves the boundary between the sides; at its narrowest and
// widest the specimen's cards reflow (one column, then rows) and nothing
// on either page is cut off.
void verify_divider_and_reflow() {
    const std::shared_ptr<te::ThemeEditorView> view = gf::make_control<te::ThemeEditorView>(gf::StableId("tests.split"));
    gf::Window window(view, {1280, 800});
    window.perform_layout();
    check((*view).splitter() != nullptr, "The sides are divided by a splitter");
    const gf::Rect first_stage = (*(*view).stage()).absolute_bounds();
    check(first_stage.width >= te::preview_minimum_width - 1.0 && first_stage.width <= 1280.0 * 0.5,
          "The divider starts near 45 % of the width");
    const gf::Control::Ptr commands = (*(*view).stage()).find_control("specimen.choices.commands");
    const gf::Control::Ptr options = (*(*view).stage()).find_control("specimen.choices.options");
    check(commands != nullptr && options != nullptr, "The specimen's cards are found");

    (*view).place_divider(te::preview_minimum_width);
    window.perform_layout();
    const gf::Rect narrow = (*(*view).stage()).absolute_bounds();
    check(narrow.width <= te::preview_minimum_width + 1.0, "The divider moves left");
    // One column of cards is taller than the stage: the flow scrolls to the
    // last card instead of cutting it off.
    (*(*view).stage()).show_page(1U);
    window.perform_layout();
    const gf::Control::Ptr flow = (*(*view).stage()).find_control("specimen.values.flow");
    const std::shared_ptr<gf::FlexPanel> values_flow = std::dynamic_pointer_cast<gf::FlexPanel>(flow);
    const gf::Control::Ptr rich = (*(*view).stage()).find_control("specimen.values.rich");
    check(values_flow != nullptr && rich != nullptr, "The values flow and its last card are found");
    const gf::Rect rich_area = (*rich).absolute_bounds();
    const gf::Rect flow_area = (*values_flow).absolute_bounds();
    const double rich_bottom = rich_area.y + rich_area.height - flow_area.y;
    check((*values_flow).auto_scroll_min_size.read().height >= rich_bottom,
          "The flow's scroll height reaches its last card");
    (*(*view).stage()).show_page(0U);
    check((*options).absolute_bounds().x == (*commands).absolute_bounds().x,
          "At the narrowest the cards stack in one column");
    for (std::size_t page = 0U; page < (*(*view).stage()).pages().size(); ++page) {
        (*(*view).stage()).show_page(page);
        window.perform_layout();
        check(page_fits_stage(*view, page), "No control is cut off at the narrowest divider");
    }

    (*(*view).stage()).show_page(0U);
    (*view).place_divider(1280.0 - te::editor_minimum_width);
    window.perform_layout();
    const gf::Rect wide = (*(*view).stage()).absolute_bounds();
    check(wide.width >= 1280.0 - te::editor_minimum_width - 8.0, "The divider moves right");
    check((*options).absolute_bounds().y == (*commands).absolute_bounds().y,
          "When wide the cards share a row");
    check(page_fits_stage(*view, 0U), "No control is cut off at the widest divider");
    check((*(*view).code_editor()).absolute_bounds().width >= te::editor_minimum_width - 8.0,
          "The rule text keeps its minimum width");

    std::vector<gf::Control::Ptr> leaves{};
    (*(*view).stage()).append_leaf_controls(0U, leaves);
    check(leaves.size() >= 16U, "The first page shows more stock controls");
    leaves.clear();
    (*(*view).stage()).append_leaf_controls(1U, leaves);
    check(leaves.size() >= 14U, "The second page shows more stock controls");
}

void verify_compile_and_inspect() {
    const std::shared_ptr<te::ThemeEditorView> view = gf::make_control<te::ThemeEditorView>(gf::StableId("tests.view"));
    gf::Window window(view, {1280, 800});
    window.perform_layout();
    check((*view).stale(), "Nothing is compiled before Compile");
    check(std::string((*(*view).licence_label()).text.read()) == malkuth_branding::licence_text,
          "The licence line is along the top");
    // No capture buttons: captures are the screenshot run and a hidden command.
    check(find_by_id(view, "theme-editor.capture.page") == nullptr &&
              find_by_id(view, "theme-editor.capture.controls") == nullptr,
          "The capture buttons are gone");
    check(malkuth_branding::branded_title("Theme Editor") == "Theme Editor - MALKUTH SOFTWARE CONSULTING" &&
              malkuth_branding::branded_title("") == malkuth_branding::vendor_title,
          "The title carries the vendor");
    check(label_contains(*(*view).verdict_label(), "Not compiled"), "The verdict says so");

    const te::SheetVerdict &verdict = (*view).compile();
    check(verdict.legal && verdict.theme, "The starter sheet is legal");
    check(!(*view).stale(), "A compiled text is not stale");
    check(label_contains(*(*view).verdict_label(), "Legal"), "The verdict label says legal");
    check((*(*view).stage()).theme_override() == verdict.theme, "The specimen wears the compiled sheet");

    const te::SpecimenStage &stage = *(*view).stage();
    const gf::Control::Ptr ok = find_by_id(stage.pages()[0].root, "specimen.ok");
    check(ok != nullptr, "The first page holds the OK button");
    const std::size_t rules = (*view).inspect(ok);
    check(rules >= 1U, "Rules style the OK button");
    check((*(*view).code_editor()).document().rules().items().size() == rules, "The rules are highlighted");
    check(label_contains(*(*view).info_label(), "button specimen.ok"), "The status line names the control");

    // Selecting on the stage (what a press does while inspecting) inspects.
    const gf::Control::Ptr check_box = find_by_id(stage.pages()[0].root, "specimen.check");
    (*(*view).stage()).select(check_box);
    check(label_contains(*(*view).info_label(), "check_box specimen.check"), "A selection is inspected");

    gf::TextBox &text = *(*(*view).code_editor()).text_control();
    text.select(gf::Utf8Offset(0U), gf::Utf8Offset(0U));
    text.replace_selection("/* edited */\n");
    check((*view).stale(), "An edit makes the verdict stale");
    check(label_contains(*(*view).verdict_label(), "compile again"), "The verdict label says so");
    static_cast<void>((*view).inspect(ok));
    check(label_contains(*(*view).info_label(), "compile again"), "Inspecting after an edit warns");
    check((*view).compile().legal && !(*view).stale(), "A comment keeps the sheet legal");
}

void verify_refused_sheet() {
    const std::shared_ptr<te::ThemeEditorView> view =
        gf::make_control<te::ThemeEditorView>(gf::StableId("tests.view.refused"));
    gf::Window window(view, {1280, 800});
    window.perform_layout();
    static_cast<void>((*view).compile());
    const std::shared_ptr<const gf::Theme> worn = (*(*view).stage()).theme_override();
    (*view).open_text(refused_sheet, "broken.theme.css");
    const te::SheetVerdict &verdict = *(*view).verdict();
    check(!verdict.diagnostics.empty(), "The findings are marked in the text");
    check(verdict.errors + verdict.warnings >= 1U, "The verdict counts the findings");
    if (!verdict.legal) {
        check(label_contains(*(*view).verdict_label(), "Refused"), "The verdict label says refused");
        check((*(*view).stage()).theme_override() == worn, "A refused sheet leaves the specimen as it was");
        const gf::Control::Ptr ok = find_by_id((*(*view).stage()).pages()[0].root, "specimen.ok");
        check((*view).inspect(ok) == 0U, "A refused sheet highlights nothing");
    }
}

void verify_stage_pages_and_hits() {
    const std::shared_ptr<te::ThemeEditorView> view = gf::make_control<te::ThemeEditorView>(gf::StableId("tests.view.stage"));
    gf::Window window(view, {1280, 800});
    window.perform_layout();
    te::SpecimenStage &stage = *(*view).stage();
    check(stage.pages().size() == 2U && stage.current_page() == 0U, "Two pages, the first shown");
    const gf::Control::Ptr ok = find_by_id(stage.pages()[0].root, "specimen.ok");
    const gf::Rect bounds = (*ok).absolute_bounds();
    const gf::Point centre{bounds.x + bounds.width / 2.0, bounds.y + bounds.height / 2.0};
    check(stage.control_at(centre) == ok, "The deepest control under a point is found");
    check(te::control_type_name(*ok) == "button", "Types are the anatomy's names");
    check(te::control_visual_role(*ok) == gf::ControlVisualRole::button, "A button's role");

    stage.select(ok);
    check(stage.selected() == ok, "The selection is kept");
    stage.show_page(1U);
    window.perform_layout();
    check(stage.current_page() == 1U && (*stage.pages()[1].root).visible.read() &&
              !(*stage.pages()[0].root).visible.read(),
          "Showing a page hides the other");
    check(stage.selected() == nullptr, "A selection on a hidden page is dropped");
    const gf::Control::Ptr track = find_by_id(stage.pages()[1].root, "specimen.track");
    check(track != nullptr && te::control_visual_role(*track) == gf::ControlVisualRole::progress,
          "The second page holds the track bar");
    check(stage.find_control("specimen.track") == track && stage.find_control("specimen.ok") == ok &&
              stage.find_control("no.such") == nullptr,
          "Controls are found by stable ID on any page");
    std::vector<gf::Control::Ptr> leaves{};
    stage.append_leaf_controls(1U, leaves);
    check(leaves.size() >= 8U, "Every control of the page is a leaf to capture");

    bool refused = false;
    try {
        stage.show_page(2U);
    } catch (const std::out_of_range &) {
        refused = true;
    }
    check(refused, "There is no third page");
}

void verify_save_and_capture() {
    const std::shared_ptr<te::ThemeEditorView> view = gf::make_control<te::ThemeEditorView>(gf::StableId("tests.view.save"));
    gf::Window window(view, {1280, 800});
    window.perform_layout();
    const std::filesystem::path directory = scratch_directory();
    const std::filesystem::path path = directory / "saved.theme.css";
    (*view).open_text("button { opacity: 0.9 }\n", "saved.theme.css");
    (*view).save_to(path);
    check((*view).path() == path && !(*(*view).code_editor()).modified(), "Saving remembers the path");
    std::ifstream in(path, std::ios::binary);
    const std::string written((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    check(written == "button { opacity: 0.9 }\n", "The text is written byte for byte");
    in.close();
    (*view).open_file(path);
    check((*(*view).code_editor()).text() == written && (*view).verdict().has_value(), "Opening compiles");

    const std::array<std::size_t, 2U> pages{0U, 1U};
    const te::CaptureReport report = te::capture_pages(window, *(*view).stage(), pages, directory);
    check(report.written.empty() && report.message.find("Nothing captured") != std::string::npos,
          "A headless window captures nothing and says so");
    const te::CaptureReport sheet = te::capture_sheet(window, *(*view).stage(), pages, directory);
    check(sheet.written.empty(), "No contact sheet either");
    check((*(*view).stage()).current_page() == 0U, "The shown page is put back");
    std::filesystem::remove(path);
}

} // namespace

// The shipped theme package compiles onto GUI.Theme without a
// finding, as main compiles it when it makes the application.
void verify_theme_package() {
    gf::ApplicationConfig config{};
    config.theme.packages.push_back(theme_editor::theme_editor_theme());
    gf::ApplicationCreateResult created = gf::Application::create(std::move(config));
    for (const gf::ThemeCompileDiagnostic &finding : created.findings)
        std::cerr << "theme finding " << finding.code << ' ' << finding.file << ':' << finding.line
                  << ' ' << finding.detail << '\n';
    check(static_cast<bool>(created), "The theme editor's theme package compiles");
    check(created.findings.empty(), "The theme editor's theme package compiles without a warning");
}

// The base picker: its choices are none, Depth, Color and every other theme
// the registry lists, in that order; a new sheet is on Depth and an opened
// one takes the base its theme.json names, Save writing it there, and stands
// alone without one; each choice compiles a sheet that needs no base, and the
// specimen wears the result.
void verify_base_picker() {
    const std::shared_ptr<te::ThemeEditorView> view =
        gf::make_control<te::ThemeEditorView>(gf::StableId("tests.view.base"));
    gf::Window window(view, {1280, 800});
    window.perform_layout();
    const std::vector<te::ThemeBaseChoice> &choices = (*view).base_choices();
    check(choices.size() >= 3U && choices[0].kind == te::BaseKind::none && choices[1].kind == te::BaseKind::depth &&
              choices[2].kind == te::BaseKind::color,
          "The picker offers none, Depth and Color first");
    for (const gf::BuiltInTheme &theme : gf::built_in_themes()) {
        bool offered = theme.familiar == stxlib::Optional<gf::FamiliarTheme>::of(gf::FamiliarTheme::gui_theme);
        for (const te::ThemeBaseChoice &choice : choices)
            offered = offered || (choice.kind == te::BaseKind::registered && choice.id == theme.id);
        check(offered, "The picker offers every registered theme: " + std::string(theme.id));
    }
    const std::shared_ptr<gf::ComboBox> picker = (*view).base_picker();
    check(picker && (*picker).items.read().size() == choices.size(), "The picker lists every choice once");
    check((*view).base() == te::new_sheet_base(), "A new sheet starts on GUI.Theme Depth");
    (*view).open_text("button { opacity: 0.9 }\n", "standalone.theme.css");
    for (const te::ThemeBaseChoice &choice : choices) {
        (*view).choose_base(choice);
        const te::SheetVerdict &verdict = *(*view).verdict();
        check(verdict.legal && verdict.theme && (*(*view).stage()).theme_override() == verdict.theme,
              "The specimen wears the sheet on " + choice.title);
    }
    const std::filesystem::path directory = scratch_directory() / "base-picker";
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory);
    const std::filesystem::path path = directory / "standalone.theme.css";
    for (const te::ThemeBaseChoice &choice : choices) {
        (*view).choose_base(choice);
        (*view).save_to(path);
        (*view).choose_base(choice.kind == te::BaseKind::depth ? te::standing_alone() : te::new_sheet_base());
        (*view).open_file(path);
        check((*view).base() == choice, "Save records the base and opening takes it: " + choice.title);
    }
    std::filesystem::remove(directory / "theme.json");
    (*view).open_file(path);
    check((*view).base().kind == te::BaseKind::none, "A sheet without a manifest stands alone");
    {
        std::ofstream other(directory / "theme.json", std::ios::binary | std::ios::trunc);
        other << "{\"format\": \"gui-forms-theme/2\", \"name\": \"other\", \"base\": \"none\", "
                 "\"sheet\": {\"path\": \"other.theme.css\", \"sha256\": \"0\"}}\n";
    }
    (*view).choose_base(te::new_sheet_base());
    (*view).save_to(path);
    std::ifstream kept(directory / "theme.json", std::ios::binary);
    const std::string manifest((std::istreambuf_iterator<char>(kept)), std::istreambuf_iterator<char>());
    check(manifest.find("\"other\"") != std::string::npos, "A package's own manifest is never replaced");
    kept.close();
    {
        std::ofstream broken(directory / "theme.json", std::ios::binary | std::ios::trunc);
        broken << "{\"base\": \"none\", ";
    }
    (*view).save_to(path);
    std::ifstream left(directory / "theme.json", std::ios::binary);
    const std::string unread((std::istreambuf_iterator<char>(left)), std::istreambuf_iterator<char>());
    check(unread == "{\"base\": \"none\", ", "A manifest that is not a JSON object is never replaced");
    left.close();
    (*view).choose_base(te::new_sheet_base());
    (*view).open_file(path);
    check((*view).base().kind == te::BaseKind::none && label_contains(*(*view).info_label(), "not a JSON object"),
          "A malformed manifest is reported and the sheet stands alone");
    std::filesystem::remove_all(directory);
}

int main() {
    try {
        verify_theme_package();
        verify_compile_and_inspect();
        verify_divider_and_reflow();
        verify_refused_sheet();
        verify_stage_pages_and_hits();
        verify_save_and_capture();
        verify_base_picker();
        std::cout << "Theme editor view tests passed\n";
        return 0;
    } catch (const std::exception &failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
