// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
// The palette (palette.hpp): its arguments, and its completeness. Every
// stock control GUI.Forms registers (stock_control_anatomies, the control
// schema) must appear in the manifest in every state its anatomy declares,
// captured, and must show content at rest (not near-uniform, unless its
// stock specimen states why blank is its look); a newly registered control
// fails here until GUI.Forms has a stock specimen for it
// (tools/stock_specimens.py) with content and its states draw.
// The run has no window: nothing is shown or activated.
#include "palette.hpp"
#include "theme_editor_view.hpp"
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace te = theme_editor;
namespace gf = gui_forms;

void check(bool value, const std::string &message) {
    if (!value)
        throw std::runtime_error(message);
}

te::PaletteArguments parse(std::vector<std::string_view> arguments) {
    te::PaletteArguments parsed = te::parse_palette_arguments(arguments);
    return parsed;
}

void verify_arguments() {
    const std::vector<std::string_view> none{};
    check(!te::asks_for_palette(none), "No arguments ask for no palette");
    const std::vector<std::string_view> sheet_only{"--palette", "a.theme.css"};
    check(te::asks_for_palette(sheet_only), "--palette first asks for a palette");
    check(!parse(sheet_only).accepted(), "A palette needs --out");
    const te::PaletteArguments defaults = parse({"--palette", "a.theme.css", "--out", "out"});
    check(defaults.accepted() && defaults.message().empty(), "A sheet and --out are enough");
    const te::PaletteRequest &request = *defaults.request();
    check(request.schemes.size() == 2U && request.schemes[0] == gf::ColourScheme::light &&
              request.schemes[1] == gf::ColourScheme::dark,
          "Both schemes by default, light first");
    check(request.scales.size() == 1U && request.scales[0] == 1.0 && request.states.empty(),
          "Scale 1 and every state by default");
    check(request.base == te::standing_alone(), "An opened sheet stands alone by default");
    const te::PaletteArguments chosen = parse({"--palette", "theme", "--out", "out", "--scheme", "dark", "--scale",
                                               "1,2,2", "--states", "hot,pressed", "--fonts", "fonts"});
    check(chosen.accepted(), "Every option together is accepted");
    const te::PaletteRequest &picked = *chosen.request();
    check(picked.schemes.size() == 1U && picked.schemes[0] == gf::ColourScheme::dark, "--scheme dark");
    check(picked.scales.size() == 2U && picked.scales[1] == 2.0, "--scale keeps each scale once");
    check(picked.states.size() == 2U && picked.states[1] == "pressed", "--states lists names");
    check(!picked.font_directory.empty(), "--fonts names the font directory");
    check(!parse({"--palette", "a", "--out", "o", "--scheme", "sepia"}).accepted(), "An unknown scheme is refused");
    check(!parse({"--palette", "a", "--out", "o", "--scale", "9"}).accepted(), "A scale past 8 is refused");
    check(!parse({"--palette", "a", "--out", "o", "--scale", "x"}).accepted(), "A scale that is no number is refused");
    check(!parse({"--palette", "a", "--out", "o", "--colour"}).accepted(), "An unknown option is refused");
    check(!parse({"--palette", "a", "--out"}).accepted(), "An option without its value is refused");
    // Every base the picker offers is a word --base takes.
    for (const te::ThemeBaseChoice &choice : te::theme_base_choices()) {
        const std::string word = choice.kind == te::BaseKind::none    ? std::string("none")
                                 : choice.kind == te::BaseKind::depth ? std::string("depth")
                                 : choice.kind == te::BaseKind::color ? std::string("color")
                                                                      : std::string(choice.id);
        const te::PaletteArguments based = parse({"--palette", "a", "--out", "o", "--base", word});
        check(based.accepted() && (*based.request()).base == choice, "--base " + word + " chooses " + choice.title);
    }
    check(!parse({"--palette", "a", "--out", "o", "--base", "no-such-theme"}).accepted(),
          "A base the registry does not hold is refused");
    const te::PaletteArguments every = parse({"--palette", "a", "--out", "o", "--states", "all"});
    check(every.accepted() && (*every.request()).states.empty(), "--states all draws every state");
}

bool listed(const std::vector<te::PaletteRecord> &records, std::string_view control, std::string_view state) {
    for (const te::PaletteRecord &record : records) {
        if (record.control == control && record.state == state && record.status == te::PaletteStatus::captured &&
            !record.sheet.empty())
            return true;
    }
    return false;
}

void verify_completeness() {
    const std::filesystem::path directory = std::filesystem::temp_directory_path() / "theme-editor-palette-tests";
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory);
    const std::filesystem::path sheet = directory / "starter.theme.css";
    {
        std::ofstream out(sheet, std::ios::binary | std::ios::trunc);
        out << te::starter_sheet;
        check(static_cast<bool>(out), "The starter sheet is written");
    }
    te::PaletteRequest request{};
    request.source = sheet;
    request.out = directory / "palette";
    request.schemes.push_back(gf::ColourScheme::light);
    request.scales.push_back(1.0);
    // The sheets are written for a new sheet's base, GUI.Theme Depth.
    request.base = te::new_sheet_base();
    // No font directory: the faces come from GUI.Forms' embedded font pack.
    const te::PaletteReport report = te::generate_palette(request);
    for (const std::string &problem : report.problems)
        std::cerr << "palette: " << problem << '\n';
    check(report.exit_code == te::palette_exit_drawn, "The starter sheet's palette draws everything");
    std::size_t expected = 0U;
    for (const gf::ControlAnatomy &anatomy : gf::stock_control_anatomies()) {
        const std::string control(anatomy.control_id);
        for (const gf::AnatomyState state : anatomy.states) {
            const std::string name(gf::anatomy_state_name(state));
            check(listed(report.records, control, name), control + " " + name + " is captured on a sheet");
            expected = expected + 1U;
        }
        for (const gf::CustomStateDeclaration &custom : anatomy.custom_states) {
            check(listed(report.records, control, custom.name), control + " " + std::string(custom.name) +
                                                                    " is captured on a sheet");
            expected = expected + 1U;
        }
        bool overview = false;
        for (const te::PaletteOverviewRecord &record : report.overview) {
            if (record.control != control)
                continue;
            overview = overview || !record.sheet.empty();
            // An empty specimen cannot pass: near-uniform at rest is blank
            // unless GUI.Forms states why blank is the control's look.
            const gf::StockSpecimen *const specimen = gf::find_stock_specimen(anatomy.control_id);
            const bool exempt = specimen != nullptr && !(*specimen).blank_reason.empty();
            check(!record.blank && (exempt || record.dominant_share < gf::stock_specimen_uniform_share),
                  control + " shows content at rest (dominant colour share " +
                      std::to_string(record.dominant_share) + ")");
        }
        check(overview, control + " is on the overview");
    }
    check(report.records.size() == expected, "One record per control and declared state, no more");
    check(std::filesystem::is_regular_file(request.out / "palette.json"), "The manifest is written");
    check(std::filesystem::is_regular_file(request.out / "overview-light-1x.png"), "The overview is written");
    std::filesystem::remove_all(directory);
}

void verify_refusal() {
    const std::filesystem::path directory = std::filesystem::temp_directory_path() / "theme-editor-palette-refusal";
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory);
    const std::filesystem::path sheet = directory / "broken.theme.css";
    {
        std::ofstream out(sheet, std::ios::binary | std::ios::trunc);
        out << "check-box { color: }\n";
        check(static_cast<bool>(out), "The broken sheet is written");
    }
    te::PaletteRequest request{};
    request.source = sheet;
    request.out = directory / "palette";
    request.schemes.push_back(gf::ColourScheme::light);
    request.scales.push_back(1.0);
    // The sheets are written for a new sheet's base, GUI.Theme Depth.
    request.base = te::new_sheet_base();
    // No font directory: the faces come from GUI.Forms' embedded font pack.
    const te::PaletteReport report = te::generate_palette(request);
    check(report.exit_code == te::palette_exit_refused && !report.problems.empty() && report.records.empty(),
          "A refused sheet draws nothing and says why");
    std::filesystem::remove_all(directory);
}

} // namespace

int main() {
    try {
        verify_arguments();
        verify_refusal();
        verify_completeness();
        std::cout << "Theme editor palette tests passed\n";
        return 0;
    } catch (const std::exception &failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
