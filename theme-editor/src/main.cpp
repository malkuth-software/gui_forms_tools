// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
// The theme editor: one window (forms/theme_editor.form) holding the view.
// Arguments: an optional sheet to open; `--screenshots <dir>`, which shows
// the editor in a few states, writes theme_editor_*.png there and exits
// (non-zero when a capture failed); or `--palette <sheet-or-theme> --out
// <dir> ...` (palette.hpp), which draws every stock control in every
// declared state with no window at all and exits with the palette's
// status.
#include "theme_editor_form.hpp"  // generated from forms/theme_editor.form
#include "theme_editor_theme.hpp" // generated from themes/theme_editor
#include "malkuth_branding.hpp"
#include "palette.hpp"
#include "theme_editor_view.hpp"
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#ifdef __linux__
#include <clocale>
#endif

namespace {

// The window's ready callback for a screenshot run.
struct ScreenshotReady {
    std::weak_ptr<theme_editor::ThemeEditorView> view{};
    std::filesystem::path directory{};
    void operator()(gui_forms::Window &, gui_forms::ApplicationWindowHandle handle) const {
        const std::shared_ptr<theme_editor::ThemeEditorView> target = view.lock();
        if (target)
            (*target).take_screenshots(directory, handle);
    }
};

// A command-line argument read as UTF-8 (std::filesystem::u8path is
// deprecated in C++20; a char8_t string says the same).
std::filesystem::path path_from_utf8(std::string_view text) {
    const std::u8string units(text.begin(), text.end());
    std::filesystem::path result(units);
    return result;
}

// The palette run: no application and no window, so nothing is shown or
// activated. Its problems go to stderr, one line each.
int run_palette(std::span<const std::string_view> arguments) {
    const theme_editor::PaletteArguments parsed = theme_editor::parse_palette_arguments(arguments);
    const theme_editor::PaletteRequest *const request = parsed.request();
    if (request == nullptr) {
        std::cerr << "Theme editor palette: " << parsed.message() << '\n'
                  << "Usage: theme-editor --palette <sheet-or-theme> --out <dir> [--scheme light|dark|both] "
                     "[--scale 1,2] [--states all|<name>,...] [--fonts <dir>] "
                     "[--base none|depth|color|<theme id>]\n";
        return theme_editor::palette_exit_arguments;
    }
    const theme_editor::PaletteReport report = theme_editor::generate_palette(*request);
    for (const std::string &problem : report.problems)
        std::cerr << "Theme editor palette: " << problem << '\n';
    std::cout << "Theme editor palette: " << report.records.size() << " captures, " << report.written.size()
              << " files in " << (*request).out.string() << '\n';
    // Once, after the raster and every window have ended: ends the
    // rendering library for the process.
    const gui_forms::ApplicationResult ended = gui_forms::Application::shutdown();
    static_cast<void>(ended);
    return report.exit_code;
}

} // namespace

int main(int argc, char **argv) {
#ifdef __linux__
    // The process locale is the program's: GUI.Forms' Linux host no longer
    // sets it (D15), and its X input method follows LC_CTYPE, so the sheet
    // editor's input methods (ibus, fcitx) and compose sequences need the
    // environment's character type. Only LC_CTYPE.
    // std-rules: allow(locale-change) the program, not the library, chooses its locale
    std::setlocale(LC_CTYPE, "");
#endif
    try {
        std::vector<std::string_view> arguments{};
        for (int index = 1; index < argc; ++index)
            arguments.push_back(std::string_view(argv[index]));
        if (theme_editor::asks_for_palette(arguments))
            return run_palette(arguments);
        std::filesystem::path initial{};
        std::filesystem::path screenshots{};
        if (argc > 2 && std::string_view(argv[1]) == "--screenshots")
            screenshots = std::filesystem::absolute(path_from_utf8(argv[2]));
        else if (argc > 1)
            initial = std::filesystem::absolute(path_from_utf8(argv[1]));
        // The application first: its own theme (GUI.Theme, the default base,
        // then the editor's package) is compiled once, as it is made. The sheet being
        // edited is compiled separately and worn only by the specimen.
        gui_forms::ApplicationConfig config{};
        config.theme.packages.push_back(theme_editor::theme_editor_theme());
        gui_forms::ApplicationCreateResult created = gui_forms::Application::create(std::move(config));
        if (!created) {
            for (const gui_forms::ThemeCompileDiagnostic &finding : created.findings)
                std::cerr << "Theme editor theme: " << finding.code << ' ' << finding.file << ':' << finding.line
                          << ':' << finding.column << ' ' << finding.detail << '\n';
            throw std::runtime_error("Cannot create the application.");
        }
        int exit_code = 1;
        {
            gui_forms::Application &application = *created.application;
            std::unique_ptr<theme_editor::EditorWindow> window =
                std::make_unique<theme_editor::EditorWindow>(application);
            const std::shared_ptr<theme_editor::ThemeEditorView> view = (*window).theme_editor_view;
            if (!initial.empty())
                (*view).open_file(initial);
            else
                static_cast<void>((*view).compile());
            gui_forms::ApplicationWindow main_window{};
            main_window.stable_id = "theme-editor.window";
            main_window.options.title = malkuth_branding::branded_title("Theme Editor");
            main_window.options.initial_size = gui_forms::Size{1280.0, 800.0};
            main_window.options.minimum_size = gui_forms::Size{800.0, 480.0};
            if (!screenshots.empty())
                main_window.options.ready = ScreenshotReady{view, screenshots};
            main_window.model = std::move(window);
            std::vector<gui_forms::ApplicationWindow> windows{};
            windows.push_back(std::move(main_window));
            const gui_forms::ApplicationResult result = application.run(std::move(windows));
            if (result.callback_exception)
                std::rethrow_exception(result.callback_exception);
            exit_code = result.accepted() ? 0 : 1;
            for (const std::string &failure : (*view).screenshot_failures()) {
                std::cerr << "Theme editor screenshot: " << failure << '\n';
                exit_code = 2;
            }
        }
        // Once, after the last run: ends the rendering library for the process.
        const gui_forms::ApplicationResult ended = gui_forms::Application::shutdown();
        static_cast<void>(ended);
        return exit_code;
    } catch (const std::exception &failure) {
        std::cerr << "Theme editor: " << failure.what() << '\n';
        return 1;
    }
}
