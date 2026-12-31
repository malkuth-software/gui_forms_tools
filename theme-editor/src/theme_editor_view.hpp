// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#pragma once
// The theme editor's window content: under the licence line, a divider the
// user drags (a SplitContainer) between the specimen with its tools on the
// left (PreviewPane) and, on the right, the Compile bar above the rule text
// (EditorPane: gfedit's CodeEditor, whose own small bar has Save, Undo,
// Redo and Find). The specimen's cards wrap to the left side's width.
//
// The flow the owner asked for:
// 1. Click a control (Inspect on): the rules that style it are highlighted
//    in the text, and the caret moves to the first.
// 2. Compile says whether the sheet is legal; its findings are marked in the
//    text (F8 steps through them) and a legal sheet is shown on the specimen
//    at once. The base picker beside Compile chooses what the sheet compiles
//    onto (theme_base.hpp): a new sheet starts on GUI.Theme Depth; a sheet
//    opened from a file takes the base theme.json beside it names, and
//    stands alone without one; Save records the base there
//    (sheet_manifest.hpp); a change compiles again, so the specimen and the
//    rule provenance follow it.
// 3. Save, undo, redo, search and find are on the editor's bar.
// Captures (screencap.hpp) are for automated use: the screenshot run
// (--screenshots) and a hidden command, Ctrl+Shift+F12, which writes every
// page and the contact sheet to a chosen folder. They have no buttons.
//
// Rule highlights come from the last compiled theme (its rule provenance:
// the winning rule for each field of the control's recipe). After edits the
// offsets may be stale until the next Compile; the editor says so.
#include "editor_panes.hpp"
#include "screencap.hpp"
#include "sheet_compiler.hpp"
#include "specimen_stage.hpp"
#include "code_editor/code_editor.hpp"
#include <filesystem>
#include <gui_forms/gui_forms.hpp>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace theme_editor {

// The sheet the editor starts with when no file is given.
extern const std::string_view starter_sheet;

class ThemeEditorView final : public gui_forms::Control {
public:
    static constexpr std::string_view untitled_name = "untitled.theme.css";
    static constexpr bool initialize_tree_after_construction = true;

    explicit ThemeEditorView(gui_forms::StableId id);
    ~ThemeEditorView() override;
    void initialize_control_tree();

    // Opens `path` (UTF-8 text); a file that cannot be read is
    // std::runtime_error and changes nothing. Compiles it.
    void open_file(const std::filesystem::path &path);
    // Puts `text` in the editor as `file_name` (untitled when empty), as if
    // opened but not yet a file (Save asks where), and compiles it on the
    // base chosen now.
    void open_text(std::string_view text, std::string_view file_name);
    // Writes the text to `path` and marks it saved; the path is remembered.
    // The base goes in theme.json beside it (sheet_manifest.hpp).
    void save_to(const std::filesystem::path &path);
    [[nodiscard]] const std::filesystem::path &path() const noexcept { return path_; }

    // The base the sheet compiles onto, and the picker's choices (from the
    // registry, theme_base_choices()).
    [[nodiscard]] const ThemeBaseChoice &base() const noexcept { return base_; }
    [[nodiscard]] const std::vector<ThemeBaseChoice> &base_choices() const noexcept { return base_choices_; }
    // Chooses `base` (the picker shows it) and compiles again.
    void choose_base(const ThemeBaseChoice &base);
    [[nodiscard]] std::shared_ptr<gui_forms::ComboBox> base_picker() const noexcept { return base_picker_; }

    // Compiles the text (the Compile button) and returns the verdict.
    const SheetVerdict &compile();
    [[nodiscard]] const std::optional<SheetVerdict> &verdict() const noexcept { return verdict_; }
    // Whether the text differs from the text last compiled.
    [[nodiscard]] bool stale() const;

    // The screenshot run (--screenshots): once the window is up, shows the
    // editor in a few states and writes theme_editor_<state>.png to
    // `directory` (the whole window, then the contact sheet), then asks
    // `handle` to close the window. Each step runs on its own UI timer tick,
    // so the window paints between steps. Failures are written to
    // screenshot_failures() and the run goes on.
    void take_screenshots(std::filesystem::path directory, gui_forms::ApplicationWindowHandle handle);
    [[nodiscard]] const std::vector<std::string> &screenshot_failures() const noexcept {
        return screenshot_failures_;
    }

    // Highlights the rules that style `control` (what a click does while
    // inspecting) and returns how many rules were highlighted.
    std::size_t inspect(const gui_forms::Control::Ptr &control);

    [[nodiscard]] std::shared_ptr<SpecimenStage> stage() const noexcept { return stage_; }
    [[nodiscard]] std::shared_ptr<swiftedit::CodeEditor> code_editor() const noexcept { return code_; }
    [[nodiscard]] std::shared_ptr<gui_forms::Label> verdict_label() const noexcept { return verdict_label_; }
    [[nodiscard]] std::shared_ptr<gui_forms::Label> info_label() const noexcept { return info_; }
    [[nodiscard]] std::shared_ptr<gui_forms::Label> licence_label() const noexcept { return licence_; }
    [[nodiscard]] std::shared_ptr<gui_forms::SplitContainer> splitter() const noexcept { return split_; }
    // Moves the divider so the preview is `preview_width` wide (the
    // splitter clamps it to both sides' minimums).
    void place_divider(double preview_width);

    void arrange(gui_forms::Rect bounds) override;
    void on_paint(gui_forms::Painter &painter, gui_forms::Rect damage) override;
    void on_key_preview(gui_forms::KeyEvent &event) override;

private:
    enum class Action { open, compile, inspect_toggle, page };
    struct ButtonListener {
        std::weak_ptr<ThemeEditorView> owner{};
        Action action{Action::open};
        std::size_t page{};
        void operator()(gui_forms::ButtonBase &) const;
    };
    struct InspectToggleListener {
        std::weak_ptr<ThemeEditorView> owner{};
        void operator()(bool checked) const;
    };
    struct InspectListener {
        std::weak_ptr<ThemeEditorView> owner{};
        void operator()(const gui_forms::Control::Ptr &) const;
    };
    struct SaveListener {
        std::weak_ptr<ThemeEditorView> owner{};
        void operator()() const;
    };
    struct ScreenshotTick {
        std::weak_ptr<ThemeEditorView> owner{};
        void operator()(gui_forms::FrameTime) const;
    };
    struct ChangeListener {
        std::weak_ptr<ThemeEditorView> owner{};
        void operator()() const;
    };
    struct BaseListener {
        std::weak_ptr<ThemeEditorView> owner{};
        void operator()(stxlib::Optional<std::size_t> index) const;
    };

    [[nodiscard]] std::weak_ptr<ThemeEditorView> observe();
    std::shared_ptr<gui_forms::Button> make_button(const char *id, const char *label, Action action,
                                                   std::size_t page = 0U);
    void act(Action action, std::size_t page);
    void choose_and_open();
    void save();
    // The hidden capture command: every page and the contact sheet.
    void capture_everything();
    [[nodiscard]] std::optional<std::filesystem::path> choose_capture_directory();
    [[nodiscard]] std::string sheet_path() const;
    // The running application's resources; without one (a test), resources
    // the view makes on first use and keeps.
    [[nodiscard]] gui_forms::ApplicationResources &compile_resources();
    void refresh_verdict_label();
    // Shows `base_` in the picker without compiling.
    void show_base();
    // The picker's choice, as the user made it.
    void base_picked(stxlib::Optional<std::size_t> index);
    void report(const std::string &message);
    void report_error(const std::exception &failure);
    // One step of the screenshot run; returns false when the run is over.
    bool screenshot_step();
    void screenshot(const char *state);

    std::filesystem::path path_{};
    // The sheet's name in the editor and the preview package: the file's
    // name, or the untitled name.
    std::string file_name_{untitled_name};
    std::optional<SheetVerdict> verdict_{};
    std::filesystem::path capture_directory_{};
    std::shared_ptr<gui_forms::ApplicationResources> own_resources_{};

    // The licence line every GUI.Forms tools program carries (malkuth_branding).
    std::shared_ptr<gui_forms::Label> licence_{};
    std::shared_ptr<gui_forms::CheckBox> inspect_{};
    std::vector<std::shared_ptr<gui_forms::Button>> page_buttons_{};
    std::shared_ptr<SpecimenStage> stage_{};
    std::shared_ptr<gui_forms::Label> info_{};
    std::shared_ptr<gui_forms::Button> open_{};
    std::shared_ptr<gui_forms::Button> compile_{};
    std::shared_ptr<gui_forms::ComboBox> base_picker_{};
    std::shared_ptr<gui_forms::Label> verdict_label_{};
    std::vector<ThemeBaseChoice> base_choices_{};
    ThemeBaseChoice base_{new_sheet_base()};
    // Set while the view itself moves the picker, so its change does not
    // compile a second time.
    bool showing_base_{};
    std::shared_ptr<swiftedit::CodeEditor> code_{};
    // The divider and its two sides; the panes own the controls above
    // through the control tree.
    std::shared_ptr<gui_forms::SplitContainer> split_{};
    std::shared_ptr<PreviewPane> preview_pane_{};
    std::shared_ptr<EditorPane> editor_pane_{};
    // Whether the divider has had its first position (45 % of the width).
    bool divider_placed_{};
    // Made on first use.
    std::unique_ptr<gui_forms::OpenFileDialog> open_dialog_{};
    std::unique_ptr<gui_forms::SaveFileDialog> save_dialog_{};
    std::unique_ptr<gui_forms::FolderBrowserDialog> folder_dialog_{};
    // The screenshot run: where it writes, the window to close after it,
    // its next step and its timer.
    std::filesystem::path screenshot_directory_{};
    gui_forms::ApplicationWindowHandle screenshot_handle_{};
    std::size_t screenshot_next_{};
    std::vector<std::string> screenshot_failures_{};
    gui_forms::FrameRequestToken screenshot_frame_{};
    // Reused by inspect.
    std::vector<swiftedit::highlight::ByteOffset> offsets_{};
    // Declared last so they are revoked first.
    std::vector<gui_forms::SubscriptionToken> subscriptions_{};
};

} // namespace theme_editor
