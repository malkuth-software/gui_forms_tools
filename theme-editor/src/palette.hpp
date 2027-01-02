// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#pragma once
// The palette (owner request 2026-11-11): one call draws every stock control
// of GUI.Forms' registry in every state its anatomy declares, in each colour
// scheme and scale asked for, wearing a theme sheet or a theme package, with
// no window: nothing is shown, activated or focused on screen.
//
//   theme-editor --palette <sheet-or-theme> --out <dir> [--scheme light|dark|both]
//                [--scale 1,2] [--states all|<name>,<name>...] [--fonts <dir>]
//                [--base none|depth|color|<theme id>]
//
// <sheet-or-theme> is a theme sheet (a .css file, compiled as the Compile
// button compiles it) or a theme package directory (theme.json and its
// files). The defaults are both schemes, scale 1 and every state. --fonts
// names a directory of the bundled faces (GUI.Forms' assets/fonts) to draw
// with in place of the font pack compiled into GUI.Forms. --base names the
// base the sheet compiles onto (theme_base.hpp): `none` by default, as an
// opened sheet stands alone; `depth` or `color` for GUI.Theme; or the id of
// a registered theme. A package with its own floor stands on it whatever
// the base.
//
// Completeness: the controls come from gui_forms::stock_control_anatomies()
// (the registry's control schema) and their states from each anatomy's
// declaration, never from hand-made forms; each control's instance is the
// GUI.Forms stock specimen of that id (gui_forms::stock_specimens(), one row
// per schema type). A registered control without a specimen is a record
// with status "no_specimen" and fails the run and the completeness test.
//
// How a state is shown: gui_forms::show_specimen_state routes it, through
// the control's own value (checked, disabled, read only, invalid) or as a
// specimen state (hot, pressed, focused, custom states), never by sending
// input; high contrast is drawn with the window's high contrast setting.
// Each capture is a fresh instance in a fresh windowless Window, so no state
// shows on another. Sample content, sizes and dates are GUI.Forms' (the
// stock specimens: fixed values, no wall-clock "today").
//
// Written to <dir> (made when missing; files of the same names replaced):
// - <family>-<scheme>-<scale>x.png per registry category (-2, -3 ... when a
//   family passes the largest PNG side): one band per control, its name and
//   then its states in declaration order;
// - overview-<scheme>-<scale>x.png: every control at rest, one band per
//   family;
// - palette.json: every capture's control, family, state, route, status,
//   scheme, scale, sheet and place, pixel hash, whether it differs from the
//   control at rest, and the byte offsets in the sheet of the rules that
//   style the control (the compiled theme's rule provenance); and per
//   control at rest its overview place and dominant colour share.
//
// A control whose capture at rest is near-uniform (most pixels one colour,
// gui_forms::stock_specimen_uniform_share) shows no content: it is a
// problem unless its GUI.Forms specimen states why blank is its real look
// (StockSpecimen::blank_reason). A part that only shows inside a container
// (a tab page, a plot's axis) is captured with the container
// (StockSpecimenInstance::frame); what needs the window (a picture's
// image, a modal layer shown over a form) is done once the window exists
// (gui_forms::present_stock_specimen).
//
// Exit status: 0 everything drawn; 1 bad arguments; 2 the sheet or theme was
// refused (its findings on stderr); 3 no raster (the --fonts directory lacks
// the faces, or the embedded font pack does not open); 4 some capture failed or a control came out blank (each named on
// stderr, the files still written).
#include "capture_sheet.hpp"
#include "theme_base.hpp"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <gui_forms/gui_forms.hpp>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace theme_editor {

inline constexpr int palette_exit_drawn = 0;
inline constexpr int palette_exit_arguments = 1;
inline constexpr int palette_exit_refused = 2;
inline constexpr int palette_exit_no_raster = 3;
inline constexpr int palette_exit_capture_failed = 4;

struct PaletteRequest final {
    std::filesystem::path source{};
    std::filesystem::path out{};
    // In drawing order, without repeats.
    std::vector<gui_forms::ColourScheme> schemes{};
    // In drawing order, each in (0, 8].
    std::vector<double> scales{};
    // The state names to draw (AnatomyState names such as "hot", or a
    // custom state's name); empty draws every declared state.
    std::vector<std::string> states{};
    // A directory of the bundled faces to read in place of the embedded font
    // pack; empty takes the pack (OffscreenRasterOptions::font_directory).
    std::filesystem::path font_directory{};
    // The base the sheet compiles onto; it stands alone unless --base says.
    ThemeBaseChoice base{standing_alone()};
};

// parse_palette_arguments' outcome: the request, or the message saying
// what is wrong. Made only through `parsed` and `refused`.
class PaletteArguments final {
public:
    [[nodiscard]] static PaletteArguments parsed(PaletteRequest request);
    [[nodiscard]] static PaletteArguments refused(std::string message);
    [[nodiscard]] bool accepted() const noexcept;
    // The request, or null when refused.
    [[nodiscard]] const PaletteRequest *request() const noexcept;
    // The refusal's message, or empty when accepted.
    [[nodiscard]] std::string message() const;

private:
    explicit PaletteArguments(std::variant<PaletteRequest, std::string> state);
    std::variant<PaletteRequest, std::string> state_;
};

// Whether the command line asks for a palette: its first argument after
// the program name is --palette.
[[nodiscard]] bool asks_for_palette(std::span<const std::string_view> arguments) noexcept;
// Reads the arguments after the program name (the first is --palette).
[[nodiscard]] PaletteArguments parse_palette_arguments(std::span<const std::string_view> arguments);

enum class PaletteStatus : std::uint8_t {
    captured,
    // The state was shown but the window drew nothing for the control (not
    // shown, empty, or the framebuffer refused).
    not_drawn,
    // A value write refused the state (show_specimen_state's detail).
    refused,
    // The registry has the control but GUI.Forms has no stock specimen.
    no_specimen,
    // The specimen's maker threw (its message is the detail).
    maker_refused,
};

[[nodiscard]] std::string_view palette_status_name(PaletteStatus status) noexcept;

// One capture of one control in one state, scheme and scale.
struct PaletteRecord final {
    std::string control{};
    std::string family{};
    std::string state{};
    gui_forms::SpecimenStateRoute route{gui_forms::SpecimenStateRoute::rest};
    PaletteStatus status{PaletteStatus::captured};
    gui_forms::ColourScheme scheme{gui_forms::ColourScheme::light};
    double scale{1.0};
    // The sheet's file name and the place on it; empty and zero when not
    // captured.
    std::string sheet{};
    PixelRect place{};
    // FNV-1a over the capture's BGRA bytes; 0 when not captured.
    std::uint64_t hash{};
    // Whether the pixels differ from the control at rest in the same
    // scheme and scale. A state that does not show (its paint reads flags
    // of its own, or the theme draws it as rest) is false.
    bool differs_from_rest{};
    // Byte offsets in the sheet of the rules that style the control.
    std::vector<std::size_t> rule_offsets{};
    std::string detail{};
};

// One control at rest on an overview sheet.
struct PaletteOverviewRecord final {
    std::string control{};
    std::string family{};
    gui_forms::ColourScheme scheme{gui_forms::ColourScheme::light};
    double scale{1.0};
    std::string sheet{};
    PixelRect place{};
    // The share of the capture's pixels (inside the stage padding and the
    // control's border) that have its most frequent colour, and whether
    // that makes it blank: at least gui_forms::stock_specimen_uniform_share
    // for a specimen without a stated blank_reason. A blank control is a
    // problem and exit status 4. The manifest writes the share in
    // thousandths ("dominant_permille").
    double dominant_share{};
    bool blank{};
};

struct PaletteReport final {
    std::vector<PaletteRecord> records{};
    std::vector<PaletteOverviewRecord> overview{};
    std::vector<std::filesystem::path> written{};
    // Lines for stderr: findings, refusals, failed captures.
    std::vector<std::string> problems{};
    int exit_code{palette_exit_drawn};
};

// Draws the palette `request` asks for and writes its files, on the calling
// thread (which becomes the UI thread of the palette's windows). A refused
// sheet, a missing raster or a failed capture is the report's exit code and
// problems, not an exception; std::runtime_error when a file cannot be
// written. Run it while no gui_forms::Application is current, so that the
// palette's windows do not join one.
[[nodiscard]] PaletteReport generate_palette(const PaletteRequest &request);

// palette.json's text for `report`.
[[nodiscard]] std::string palette_manifest(const PaletteRequest &request, const PaletteReport &report);

} // namespace theme_editor
