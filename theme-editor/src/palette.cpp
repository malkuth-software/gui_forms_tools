// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#include "palette.hpp"
#include "png_writer.hpp"
#include "sheet_compiler.hpp"
#include "specimen_stage.hpp"
#include "code_editor/theme_bridge.hpp"
#include <stx_json/json.hpp>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <exception>
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace theme_editor {
namespace gf = gui_forms;

namespace {

// -- sizes and limits ------------------------------------------------------------------

// Logical units of window around each specimen, captured with it: room for
// focus and default rings and shadows drawn outside the control's bounds.
constexpr double stage_padding = 8.0;
// The sheets' width before a band wraps, and the gap between captures, in
// logical units (multiplied by the scale).
constexpr double sheet_width_logical = 1600.0;
constexpr double sheet_gap_logical = 12.0;
// A band's name cell.
constexpr gf::Size label_size{200.0, 24.0};
// A theme package directory: at most this many files of at most this many
// bytes each (a package is a sheet and its images).
constexpr std::size_t maximum_package_files = 512U;
constexpr std::uintmax_t maximum_package_file_bytes = 16U * 1024U * 1024U;
// Idle frames a capture may take for the engine's procedural patterns
// (made one per frame); a control whose patterns never settle keeps their
// grounds.
constexpr std::size_t maximum_settle_frames = 64U;
// The sheets' ground between captures (B, G, R in the low bytes), by scheme.
constexpr std::uint32_t light_sheet_ground = 0xD8D8D8U;
constexpr std::uint32_t dark_sheet_ground = 0x2A2A2AU;

// -- arguments -------------------------------------------------------------------------

// A command-line argument read as UTF-8.
std::filesystem::path path_from_utf8(std::string_view text) {
    const std::u8string units(text.begin(), text.end());
    std::filesystem::path result(units);
    return result;
}

// Splits "a,b,c" into its non-empty items.
std::vector<std::string> comma_items(std::string_view text) {
    std::vector<std::string> items{};
    std::size_t start = 0U;
    while (start <= text.size()) {
        const std::size_t comma = text.find(',', start);
        const std::size_t end = comma == std::string_view::npos ? text.size() : comma;
        if (end > start)
            items.push_back(std::string(text.substr(start, end - start)));
        if (comma == std::string_view::npos)
            break;
        start = comma + 1U;
    }
    return items;
}

bool parse_scale(std::string_view text, double &scale) {
    double value = 0.0;
    const char *const first = text.data();
    const char *const last = text.data() + text.size();
    const std::from_chars_result read = std::from_chars(first, last, value);
    const bool whole = read.ec == std::errc() && read.ptr == last;
    if (!whole || !(value > 0.0) || value > 8.0)
        return false;
    scale = value;
    return true;
}

// -- the source --------------------------------------------------------------------------

std::string read_file(const std::filesystem::path &path, std::uintmax_t limit) {
    std::error_code error{};
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    if (error)
        throw std::runtime_error("Cannot read " + path.string());
    if (size > limit)
        throw std::runtime_error(path.string() + " is larger than a theme file may be");
    std::ifstream in(path, std::ios::binary);
    if (!in)
        throw std::runtime_error("Cannot read " + path.string());
    std::string bytes(static_cast<std::size_t>(size), '\0');
    in.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!in)
        throw std::runtime_error("Cannot read " + path.string());
    return bytes;
}

// A theme to wear: the package and the path of its sheet inside it (where
// findings and rule offsets point).
struct LoadedSource final {
    gf::ThemePackage package{};
    std::string sheet_path{};
};

// The manifest's `sheet.path`, read with stx_json, or empty when the
// manifest is not a JSON object or names none: enough to name the sheet
// for findings; the theme compiler reads and checks the manifest itself.
std::string manifest_sheet_path(std::string_view manifest) {
    stx_json::ReadResult result = stx_json::read(manifest);
    const stx_json::Document *const document = result.document();
    if (document == nullptr)
        return std::string();
    const std::optional<stx_json::ValueRef> sheet = (*document).member((*document).root(), "sheet");
    const std::optional<stx_json::ValueRef> path =
        sheet.has_value() ? (*document).member(*sheet, "path") : std::nullopt;
    const std::optional<std::string_view> text = path.has_value() ? (*document).string(*path) : std::nullopt;
    const std::string result_path = text.has_value() ? std::string(*text) : std::string();
    return result_path;
}

// A theme package directory: theme.json as the manifest and every other
// regular file below it, named by its path relative to the directory with
// '/' separators.
LoadedSource load_package(const std::filesystem::path &directory) {
    LoadedSource loaded{};
    loaded.package.manifest = read_file(directory / "theme.json", maximum_package_file_bytes);
    std::vector<std::filesystem::path> files{};
    for (const std::filesystem::directory_entry &entry : std::filesystem::recursive_directory_iterator(directory)) {
        if (!entry.is_regular_file() || entry.path().filename() == "theme.json")
            continue;
        if (files.size() == maximum_package_files)
            throw std::runtime_error(directory.string() + " holds more files than a theme package may");
        files.push_back(entry.path());
    }
    // Directory order is the file system's; the package's is by path.
    std::sort(files.begin(), files.end());
    for (const std::filesystem::path &file : files) {
        gf::ThemePackageFile packaged{};
        packaged.path = std::filesystem::relative(file, directory).generic_string();
        packaged.bytes = read_file(file, maximum_package_file_bytes);
        loaded.package.files.push_back(std::move(packaged));
    }
    loaded.sheet_path = manifest_sheet_path(loaded.package.manifest);
    return loaded;
}

// A sheet file, wrapped as the Compile button wraps the editor's text.
LoadedSource load_sheet(const std::filesystem::path &file) {
    LoadedSource loaded{};
    const std::string bytes = read_file(file, maximum_package_file_bytes);
    loaded.sheet_path = package_sheet_path(file.filename().generic_string());
    loaded.package = preview_package(loaded.sheet_path, bytes);
    return loaded;
}

// -- names -----------------------------------------------------------------------------

std::string_view scheme_name(gf::ColourScheme scheme) noexcept {
    if (scheme == gf::ColourScheme::dark)
        return "dark";
    return "light";
}

// "Value setting" as "value-setting".
std::string family_slug(std::string_view family) {
    std::string slug{};
    slug.reserve(family.size());
    for (const char character : family) {
        const bool upper = character >= 'A' && character <= 'Z';
        const bool kept = upper || (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9');
        if (upper)
            slug.push_back(static_cast<char>(character - 'A' + 'a'));
        else if (kept)
            slug.push_back(character);
        else if (!slug.empty() && slug.back() != '-')
            slug.push_back('-');
    }
    while (!slug.empty() && slug.back() == '-')
        slug.pop_back();
    if (slug.empty())
        slug = "family";
    return slug;
}

// "2" for scale 2, "1.5" for 1.5.
std::string scale_text(double scale) {
    std::ostringstream text{};
    text << scale;
    return text.str();
}

std::string config_suffix(gf::ColourScheme scheme, double scale) {
    const std::string suffix = std::string(scheme_name(scheme)) + "-" + scale_text(scale) + "x";
    return suffix;
}

std::uint64_t fnv1a(std::span<const std::byte> bytes) noexcept {
    std::uint64_t hash = 14695981039346656037ULL;
    for (const std::byte value : bytes) {
        hash ^= static_cast<std::uint64_t>(value);
        hash *= 1099511628211ULL;
    }
    return hash;
}

// -- the plan ----------------------------------------------------------------------------

// What one capture shows: the control at rest (the overview and the
// baseline), a standard state or a custom state.
using PlannedState = std::variant<std::monostate, gf::AnatomyState, gf::CustomStateIndex>;

std::string planned_name(const gf::ControlAnatomy &anatomy, const PlannedState &planned) {
    const gf::AnatomyState *const standard = std::get_if<gf::AnatomyState>(&planned);
    if (standard != nullptr)
        return std::string(gf::anatomy_state_name(*standard));
    const gf::CustomStateIndex *const custom = std::get_if<gf::CustomStateIndex>(&planned);
    if (custom != nullptr && static_cast<std::size_t>((*custom).value) < anatomy.custom_states.size())
        return std::string(anatomy.custom_states[(*custom).value].name);
    return std::string("rest");
}

bool wanted(const PaletteRequest &request, const std::string &name) {
    if (request.states.empty())
        return true;
    const bool listed = std::find(request.states.begin(), request.states.end(), name) != request.states.end();
    return listed;
}

// The states of `anatomy` to draw, in declaration order: standard, then
// custom.
std::vector<PlannedState> planned_states(const PaletteRequest &request, const gf::ControlAnatomy &anatomy) {
    std::vector<PlannedState> states{};
    for (const gf::AnatomyState state : anatomy.states) {
        const PlannedState planned{state};
        if (wanted(request, planned_name(anatomy, planned)))
            states.push_back(planned);
    }
    for (std::size_t index = 0U; index < anatomy.custom_states.size(); ++index) {
        const PlannedState planned{gf::CustomStateIndex{static_cast<std::uint8_t>(index)}};
        if (wanted(request, planned_name(anatomy, planned)))
            states.push_back(planned);
    }
    return states;
}

// -- one capture ------------------------------------------------------------------------

struct CaptureContext final {
    gf::OffscreenRaster &raster;
    std::shared_ptr<gf::ApplicationResources> resources{};
    std::shared_ptr<const gf::Theme> theme{};
    std::string sheet_path{};
};

struct CaptureOutcome final {
    PaletteStatus status{PaletteStatus::captured};
    gf::SpecimenStateRoute route{gf::SpecimenStateRoute::rest};
    std::string detail{};
    std::optional<gf::WindowCapture> pixels{};
    std::vector<std::size_t> rule_offsets{};
};

gf::PresentationSettings settled_settings(const gf::PresentationSettings &base) {
    gf::PresentationSettings settings = base;
    settings.reduced_motion = true;
    settings.ambient_motion = false;
    settings.high_contrast = false;
    return settings;
}

// Lets the engine make the procedural patterns a paint asked for, in idle
// frames, bounded.
void settle_patterns(gf::Window &window) {
    gf::FrameTime now = gf::FrameClock::now();
    std::size_t frame = 0U;
    while (frame < maximum_settle_frames && window.engine_parts().patterns_waiting()) {
        static_cast<void>(window.take_damage());
        now += std::chrono::milliseconds(16);
        static_cast<void>(window.poll_frame_schedule(now));
        frame = frame + 1U;
    }
}

gf::SpecimenStateResult show_planned(gf::Control &control, const PlannedState &planned) {
    const gf::AnatomyState *const standard = std::get_if<gf::AnatomyState>(&planned);
    if (standard != nullptr) {
        gf::SpecimenStateResult result = gf::show_specimen_state(control, *standard);
        return result;
    }
    const gf::CustomStateIndex *const custom = std::get_if<gf::CustomStateIndex>(&planned);
    if (custom != nullptr) {
        gf::SpecimenStateResult result = gf::show_specimen_custom_state(control, *custom);
        return result;
    }
    gf::SpecimenStateResult rest{};
    return rest;
}

// `subject` (an instance's frame) captured in its window at `scheme` and
// `scale`, after the patterns settle; the window is laid out by the
// capture.
std::optional<gf::WindowCapture> capture_subject(gf::OffscreenAttachment &attached, const gf::Control::Ptr &subject,
                                                 gf::ColourScheme scheme, double scale, bool high_contrast) {
    gf::OffscreenCaptureOptions options{};
    options.scale = scale;
    options.colour_scheme.set(scheme);
    if (high_contrast)
        options.high_contrast.set(true);
    options.margin = stage_padding;
    options.include_backplane = true;
    std::optional<gf::WindowCapture> picture = attached.capture_control(subject, options);
    if (picture && attached.window().engine_parts().patterns_waiting()) {
        settle_patterns(attached.window());
        picture = attached.capture_control(subject, options);
    }
    return picture;
}

// The pixels left out around a capture at rest when it is tested for
// uniformity: the stage padding captured with it and three units of the
// subject's own border.
std::uint32_t rest_inset(double scale) {
    const double logical = stage_padding + 3.0;
    const std::uint32_t pixels = static_cast<std::uint32_t>(std::ceil(logical * scale));
    return pixels;
}

// One capture: a fresh instance of `specimen` in a fresh windowless window
// (with stage_padding around it), `planned` shown, captured.
CaptureOutcome capture_state(CaptureContext &context, const gf::StockSpecimen &specimen,
                             const PlannedState &planned, gf::ColourScheme scheme, double scale, bool want_rules) {
    CaptureOutcome outcome{};
    gf::StockSpecimenInstance instance{};
    try {
        instance = gf::make_stock_specimen(specimen, gf::StableId("palette." + std::string(specimen.control_id)));
    } catch (const std::exception &failure) {
        outcome.status = PaletteStatus::maker_refused;
        outcome.detail = failure.what();
        return outcome;
    }
    const std::shared_ptr<gf::Panel> stage = gf::make_control<gf::Panel>(gf::StableId("palette.stage"));
    (*instance.root).set_requested_bounds(
        gf::Rect{stage_padding, stage_padding, specimen.size.width, specimen.size.height});
    (*stage).add_child(instance.root);
    const gf::Size client{specimen.size.width + 2.0 * stage_padding, specimen.size.height + 2.0 * stage_padding};
    gf::Window window(stage, client, context.resources);
    // A headless window starts inactive; a palette shows an active one.
    window.set_active(true);
    window.set_presentation_settings(settled_settings(window.presentation_settings()));
    // Declared after the window and the raster, so it ends first.
    gf::OffscreenAttachment attached(context.raster, window);
    window.perform_layout();
    try {
        gf::present_stock_specimen(specimen, instance, window);
    } catch (const std::exception &failure) {
        outcome.status = PaletteStatus::maker_refused;
        outcome.detail = failure.what();
        return outcome;
    }
    const gf::SpecimenStateResult shown = show_planned(*instance.subject, planned);
    outcome.route = shown.route;
    if (shown.route == gf::SpecimenStateRoute::refused || shown.route == gf::SpecimenStateRoute::not_declared) {
        outcome.status = PaletteStatus::refused;
        outcome.detail = shown.route == gf::SpecimenStateRoute::refused ? shown.detail
                                                                        : std::string("not declared by the instance");
        return outcome;
    }
    const gf::AnatomyState *const standard = std::get_if<gf::AnatomyState>(&planned);
    const bool high_contrast = standard != nullptr && *standard == gf::AnatomyState::high_contrast;
    // The frame: the subject, or the container a part shows inside.
    outcome.pixels = capture_subject(attached, instance.frame, scheme, scale, high_contrast);
    if (!outcome.pixels) {
        outcome.status = PaletteStatus::not_drawn;
        outcome.detail = "the window drew nothing for the control";
    }
    if (want_rules && context.theme) {
        std::vector<swiftedit::highlight::ByteOffset> offsets{};
        swiftedit::append_rule_offsets(*context.theme, *instance.subject, control_visual_role(*instance.subject),
                                       context.sheet_path, offsets);
        for (const swiftedit::highlight::ByteOffset offset : offsets)
            outcome.rule_offsets.push_back(offset.value);
    }
    return outcome;
}

// A band's name: a Label in the same theme, scheme and scale.
std::optional<gf::WindowCapture> capture_label(CaptureContext &context, std::string_view text,
                                               gf::ColourScheme scheme, double scale) {
    const std::shared_ptr<gf::Label> label = gf::make_control<gf::Label>(gf::StableId("palette.label"), std::string(text));
    gf::Window window(label, label_size, context.resources);
    window.set_active(true);
    window.set_presentation_settings(settled_settings(window.presentation_settings()));
    gf::OffscreenAttachment attached(context.raster, window);
    gf::OffscreenCaptureOptions options{};
    options.scale = scale;
    options.colour_scheme.set(scheme);
    std::optional<gf::WindowCapture> picture = attached.capture_window(options);
    return picture;
}

// -- sheets ------------------------------------------------------------------------------

// One cell of a sheet in the making: what it is and its pixels. A band is
// the cells of one control (or, on the overview, one family).
struct SheetCell final {
    std::string band{};
    std::string name{};
    std::string type{};
    gf::WindowCapture pixels{};
    // The record it places (records index), or none for a name cell.
    std::optional<std::size_t> record{};
    std::optional<std::size_t> overview_record{};
};

BgraImage image_of(const gf::WindowCapture &capture) {
    const BgraImage image{capture.pixel_width, capture.pixel_height,
                          static_cast<std::uint64_t>(capture.pixel_width) * 4U, capture.bgra};
    return image;
}

void write_file(const std::filesystem::path &path, const std::string &bytes) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out)
        throw std::runtime_error("Cannot write " + path.string());
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!out)
        throw std::runtime_error("Cannot write " + path.string());
}

SheetLayout layout_of(std::span<const SheetCell> cells, double scale) {
    std::vector<CaptureEntry> entries(cells.size());
    for (std::size_t index = 0U; index < cells.size(); ++index) {
        entries[index].page = cells[index].band;
        entries[index].stable_id = cells[index].name;
        entries[index].type = cells[index].type;
        entries[index].size = PixelSize{cells[index].pixels.pixel_width, cells[index].pixels.pixel_height};
    }
    const SheetLayout layout = shelf_layout(entries, static_cast<std::uint32_t>(sheet_width_logical * scale),
                                            static_cast<std::uint32_t>(sheet_gap_logical * scale));
    return layout;
}

// Writes `cells` as one or more sheets named `stem`.png, `stem`-2.png ...:
// whole bands per sheet, a new sheet when the next band would pass the
// largest PNG side. Fills the places and sheet names of the records the
// cells place.
void write_sheets(const std::vector<SheetCell> &cells, const std::string &stem, double scale, std::uint32_t ground,
                  const std::filesystem::path &directory, PaletteReport &report) {
    // Band boundaries: the first cell of each band, then the end.
    std::vector<std::size_t> band_starts{};
    for (std::size_t index = 0U; index < cells.size(); ++index) {
        if (index == 0U || cells[index].band != cells[index - 1U].band)
            band_starts.push_back(index);
    }
    band_starts.push_back(cells.size());
    std::size_t part = 0U;
    std::size_t first_band = 0U;
    while (first_band + 1U < band_starts.size()) {
        // The most whole bands from first_band that fit; at least one.
        std::size_t last_band = first_band + 1U;
        while (last_band + 1U < band_starts.size()) {
            const std::span<const SheetCell> trial(cells.data() + band_starts[first_band],
                                                   band_starts[last_band + 1U] - band_starts[first_band]);
            const SheetLayout trial_layout = layout_of(trial, scale);
            if (trial_layout.height > maximum_png_side || trial_layout.width > maximum_png_side)
                break;
            last_band = last_band + 1U;
        }
        const std::size_t begin = band_starts[first_band];
        const std::size_t end = band_starts[last_band];
        const std::span<const SheetCell> chosen(cells.data() + begin, end - begin);
        const SheetLayout layout = layout_of(chosen, scale);
        std::vector<BgraImage> images{};
        images.reserve(chosen.size());
        for (const SheetCell &cell : chosen)
            images.push_back(image_of(cell.pixels));
        part = part + 1U;
        const std::string name = part == 1U ? stem + ".png" : stem + "-" + std::to_string(part) + ".png";
        const std::filesystem::path path = directory / name;
        std::string encoded{};
        try {
            std::vector<std::byte> pixels{};
            compose_sheet(layout, images, ground, pixels);
            const BgraImage sheet{layout.width, layout.height, static_cast<std::uint64_t>(layout.width) * 4U,
                                  pixels};
            encoded = encode_png(sheet);
        } catch (const std::exception &failure) {
            // One band past the largest PNG side, or the encoder refused:
            // its captures are reported as not drawn.
            for (const SheetCell &cell : chosen) {
                if (!cell.record)
                    continue;
                report.records[*cell.record].status = PaletteStatus::not_drawn;
                report.records[*cell.record].detail = name + " could not be written: " + failure.what();
            }
            report.problems.push_back(name + " could not be written: " + failure.what());
            report.exit_code = palette_exit_capture_failed;
            first_band = last_band;
            continue;
        }
        write_file(path, encoded);
        report.written.push_back(path);
        for (std::size_t index = 0U; index < chosen.size(); ++index) {
            const SheetCell &cell = chosen[index];
            if (cell.record) {
                report.records[*cell.record].sheet = name;
                report.records[*cell.record].place = layout.places[index];
            }
            if (cell.overview_record) {
                report.overview[*cell.overview_record].sheet = name;
                report.overview[*cell.overview_record].place = layout.places[index];
            }
        }
        first_band = last_band;
    }
}

// -- the manifest ----------------------------------------------------------------------

void append_json_string(std::string &out, std::string_view value) {
    out.push_back('"');
    for (const char character : value) {
        const unsigned char byte = static_cast<unsigned char>(character);
        if (character == '"' || character == '\\') {
            out.push_back('\\');
            out.push_back(character);
        } else if (byte < 0x20U) {
            const char *const digits = "0123456789abcdef";
            out += "\\u00";
            out.push_back(digits[byte >> 4U]);
            out.push_back(digits[byte & 0x0FU]);
        } else {
            out.push_back(character);
        }
    }
    out.push_back('"');
}

void append_field(std::string &out, std::string_view name, std::string_view value) {
    out += ",\"";
    out += name;
    out += "\":";
    append_json_string(out, value);
}

void append_number(std::string &out, std::string_view name, std::uint64_t value) {
    out += ",\"";
    out += name;
    out += "\":";
    out += std::to_string(value);
}

void append_place(std::string &out, const PixelRect &place) {
    append_number(out, "x", place.x);
    append_number(out, "y", place.y);
    append_number(out, "width", place.width);
    append_number(out, "height", place.height);
}

std::string hex64(std::uint64_t value) {
    const char *const digits = "0123456789abcdef";
    std::string text(16U, '0');
    for (std::size_t index = 0U; index < 16U; ++index) {
        const std::uint64_t nibble = (value >> (60U - 4U * index)) & 0x0FU;
        text[index] = digits[nibble];
    }
    return text;
}

} // namespace

// -- PaletteArguments ---------------------------------------------------------------------

PaletteArguments::PaletteArguments(std::variant<PaletteRequest, std::string> state) : state_(std::move(state)) {}

PaletteArguments PaletteArguments::parsed(PaletteRequest request) {
    std::variant<PaletteRequest, std::string> state(std::move(request));
    PaletteArguments result(std::move(state));
    return result;
}

PaletteArguments PaletteArguments::refused(std::string message) {
    std::variant<PaletteRequest, std::string> state(std::in_place_type<std::string>, std::move(message));
    PaletteArguments result(std::move(state));
    return result;
}

bool PaletteArguments::accepted() const noexcept {
    const bool held = std::holds_alternative<PaletteRequest>(state_);
    return held;
}

const PaletteRequest *PaletteArguments::request() const noexcept {
    const PaletteRequest *const held = std::get_if<PaletteRequest>(&state_);
    return held;
}

std::string PaletteArguments::message() const {
    const std::string *const held = std::get_if<std::string>(&state_);
    std::string text{};
    if (held != nullptr)
        text = *held;
    return text;
}

bool asks_for_palette(std::span<const std::string_view> arguments) noexcept {
    const bool asked = !arguments.empty() && arguments[0] == "--palette";
    return asked;
}

PaletteArguments parse_palette_arguments(std::span<const std::string_view> arguments) {
    if (!asks_for_palette(arguments) || arguments.size() < 2U)
        return PaletteArguments::refused("--palette needs a theme sheet or a theme package directory");
    PaletteRequest request{};
    request.source = std::filesystem::absolute(path_from_utf8(arguments[1]));
    bool schemes_given = false;
    bool scales_given = false;
    for (std::size_t index = 2U; index < arguments.size(); index += 2U) {
        const std::string_view option = arguments[index];
        if (index + 1U >= arguments.size())
            return PaletteArguments::refused(std::string(option) + " needs a value");
        const std::string_view value = arguments[index + 1U];
        if (option == "--out") {
            request.out = std::filesystem::absolute(path_from_utf8(value));
        } else if (option == "--fonts") {
            request.font_directory = std::filesystem::absolute(path_from_utf8(value));
        } else if (option == "--scheme") {
            request.schemes.clear();
            if (value == "light" || value == "both")
                request.schemes.push_back(gf::ColourScheme::light);
            if (value == "dark" || value == "both")
                request.schemes.push_back(gf::ColourScheme::dark);
            if (request.schemes.empty())
                return PaletteArguments::refused("--scheme is light, dark or both, not " + std::string(value));
            schemes_given = true;
        } else if (option == "--scale") {
            request.scales.clear();
            for (const std::string &item : comma_items(value)) {
                double scale = 0.0;
                if (!parse_scale(item, scale))
                    return PaletteArguments::refused("--scale takes numbers in (0, 8], not " + item);
                if (std::find(request.scales.begin(), request.scales.end(), scale) == request.scales.end())
                    request.scales.push_back(scale);
            }
            if (request.scales.empty())
                return PaletteArguments::refused("--scale needs at least one scale");
            scales_given = true;
        } else if (option == "--base") {
            const std::optional<ThemeBaseChoice> base = base_named(value);
            if (!base)
                return PaletteArguments::refused("--base is none, depth, color or a registered theme's id, not " +
                                                 std::string(value));
            request.base = *base;
        } else if (option == "--states") {
            request.states.clear();
            if (value != "all")
                request.states = comma_items(value);
        } else {
            return PaletteArguments::refused("unknown option " + std::string(option));
        }
    }
    if (request.out.empty())
        return PaletteArguments::refused("--palette needs --out <directory>");
    if (!schemes_given) {
        request.schemes.push_back(gf::ColourScheme::light);
        request.schemes.push_back(gf::ColourScheme::dark);
    }
    if (!scales_given)
        request.scales.push_back(1.0);
    return PaletteArguments::parsed(std::move(request));
}

std::string_view palette_status_name(PaletteStatus status) noexcept {
    switch (status) {
    case PaletteStatus::captured:
        return "captured";
    case PaletteStatus::not_drawn:
        return "not_drawn";
    case PaletteStatus::refused:
        return "refused";
    case PaletteStatus::no_specimen:
        return "no_specimen";
    case PaletteStatus::maker_refused:
        return "maker_refused";
    }
    return "unknown";
}

// -- the run ------------------------------------------------------------------------------

// Four stages: load and compile the theme (refused: exit 2); make the
// raster (none: exit 3); per scheme and scale, per family, per control,
// capture the control at rest and in each planned state, then compose the
// family's sheets and the overview; write the manifest.
PaletteReport generate_palette(const PaletteRequest &request) {
    PaletteReport report{};
    // Stage 1: the theme.
    LoadedSource source{};
    try {
        source = std::filesystem::is_directory(request.source) ? load_package(request.source)
                                                               : load_sheet(request.source);
    } catch (const std::exception &failure) {
        report.problems.push_back(failure.what());
        report.exit_code = palette_exit_refused;
        return report;
    }
    const std::shared_ptr<gf::ApplicationResources> resources = std::make_shared<gf::ApplicationResources>();
    const SheetVerdict verdict = compile_package(*resources, source.package, source.sheet_path, request.base);
    for (const gf::ThemeCompileDiagnostic &finding : verdict.findings) {
        std::ostringstream line{};
        line << finding.code << ' ' << finding.file << ':' << finding.line << ':' << finding.column << ' '
             << finding.detail;
        report.problems.push_back(line.str());
    }
    if (!verdict.legal || !verdict.theme) {
        report.problems.push_back("The theme was refused: " + verdict.summary());
        report.exit_code = palette_exit_refused;
        return report;
    }
    (*resources).set_theme(verdict.theme);

    // Stage 2: the raster. Declared before every window, which borrow it.
    gf::OffscreenRasterOptions raster_options{};
    raster_options.font_directory = request.font_directory;
    gf::OffscreenRasterCreateResult made = gf::OffscreenRaster::create(raster_options);
    const std::unique_ptr<gf::OffscreenRaster> raster = made.take_raster();
    if (!raster) {
        report.problems.push_back("No raster: " + made.detail());
        report.exit_code = palette_exit_no_raster;
        return report;
    }
    CaptureContext context{*raster, resources, verdict.theme, source.sheet_path};
    std::filesystem::create_directories(request.out);

    // Stage 3: the captures, family by family in the specimens' order.
    const std::span<const gf::ControlAnatomy> anatomies = gf::stock_control_anatomies();
    std::vector<std::string> families{};
    for (const gf::StockSpecimen &specimen : gf::stock_specimens()) {
        const std::string family(specimen.family);
        if (std::find(families.begin(), families.end(), family) == families.end())
            families.push_back(family);
    }
    // A registered control without a specimen is recorded once per scheme
    // and scale under this family.
    const std::string unspecified = "No specimen";
    for (const gf::ColourScheme scheme : request.schemes) {
        for (const double scale : request.scales) {
            const std::uint32_t ground = scheme == gf::ColourScheme::dark ? dark_sheet_ground : light_sheet_ground;
            std::vector<SheetCell> overview_cells{};
            for (const std::string &family : families) {
                std::vector<SheetCell> cells{};
                for (const gf::ControlAnatomy &anatomy : anatomies) {
                    const gf::StockSpecimen *const specimen = gf::find_stock_specimen(anatomy.control_id);
                    if (specimen == nullptr || (*specimen).family != family)
                        continue;
                    const std::string control(anatomy.control_id);
                    // The control at rest: the overview's cell and the baseline.
                    const PlannedState rest_state{};
                    CaptureOutcome rest = capture_state(context, *specimen, rest_state, scheme, scale, true);
                    const std::uint64_t rest_hash = rest.pixels ? fnv1a((*rest.pixels).bgra) : 0U;
                    if (rest.pixels) {
                        PaletteOverviewRecord overview{};
                        overview.control = control;
                        overview.family = family;
                        overview.scheme = scheme;
                        overview.scale = scale;
                        overview.dominant_share = gf::stock_specimen_dominant_share(*rest.pixels, rest_inset(scale));
                        overview.blank = overview.dominant_share >= gf::stock_specimen_uniform_share &&
                                         (*specimen).blank_reason.empty();
                        if (overview.blank) {
                            report.problems.push_back(control + " (" + std::string(scheme_name(scheme)) + ", " +
                                                      scale_text(scale) +
                                                      "x): near-uniform at rest: the specimen shows no content");
                            report.exit_code = palette_exit_capture_failed;
                        }
                        report.overview.push_back(std::move(overview));
                        SheetCell cell{};
                        cell.band = family;
                        cell.name = control;
                        cell.type = control;
                        cell.pixels = std::move(*rest.pixels);
                        cell.overview_record = report.overview.size() - 1U;
                        overview_cells.push_back(std::move(cell));
                    }
                    std::optional<gf::WindowCapture> name = capture_label(context, control, scheme, scale);
                    if (name) {
                        SheetCell cell{};
                        cell.band = control;
                        cell.name = "name";
                        cell.type = "label";
                        cell.pixels = std::move(*name);
                        cells.push_back(std::move(cell));
                    }
                    for (const PlannedState &planned : planned_states(request, anatomy)) {
                        CaptureOutcome outcome = capture_state(context, *specimen, planned, scheme, scale, false);
                        PaletteRecord record{};
                        record.control = control;
                        record.family = family;
                        record.state = planned_name(anatomy, planned);
                        record.route = outcome.route;
                        record.status = outcome.status;
                        record.scheme = scheme;
                        record.scale = scale;
                        record.rule_offsets = rest.rule_offsets;
                        record.detail = outcome.detail;
                        if (outcome.pixels) {
                            record.hash = fnv1a((*outcome.pixels).bgra);
                            record.differs_from_rest = record.hash != rest_hash;
                        }
                        report.records.push_back(std::move(record));
                        if (outcome.pixels) {
                            SheetCell cell{};
                            cell.band = control;
                            cell.name = planned_name(anatomy, planned);
                            cell.type = control;
                            cell.pixels = std::move(*outcome.pixels);
                            cell.record = report.records.size() - 1U;
                            cells.push_back(std::move(cell));
                        }
                    }
                }
                const std::string stem = family_slug(family) + "-" + config_suffix(scheme, scale);
                write_sheets(cells, stem, scale, ground, request.out, report);
            }
            for (const gf::ControlAnatomy &anatomy : anatomies) {
                if (gf::find_stock_specimen(anatomy.control_id) != nullptr)
                    continue;
                for (const PlannedState &planned : planned_states(request, anatomy)) {
                    PaletteRecord record{};
                    record.control = std::string(anatomy.control_id);
                    record.family = unspecified;
                    record.state = planned_name(anatomy, planned);
                    record.status = PaletteStatus::no_specimen;
                    record.scheme = scheme;
                    record.scale = scale;
                    record.detail = "GUI.Forms has no stock specimen for this control (tools/stock_specimens.py)";
                    report.records.push_back(std::move(record));
                }
            }
            write_sheets(overview_cells, "overview-" + config_suffix(scheme, scale), scale, ground, request.out,
                         report);
        }
    }

    // Stage 4: the manifest and the verdict.
    for (const PaletteRecord &record : report.records) {
        if (record.status == PaletteStatus::captured)
            continue;
        report.problems.push_back(record.control + " " + record.state + " (" + std::string(scheme_name(record.scheme)) +
                                  ", " + scale_text(record.scale) + "x): " +
                                  std::string(palette_status_name(record.status)) + ": " + record.detail);
        report.exit_code = palette_exit_capture_failed;
    }
    const std::filesystem::path manifest_path = request.out / "palette.json";
    write_file(manifest_path, palette_manifest(request, report));
    report.written.push_back(manifest_path);
    return report;
}

std::string palette_manifest(const PaletteRequest &request, const PaletteReport &report) {
    std::string out = "{\"format\":\"theme-editor-palette/1\"";
    append_field(out, "source", request.source.generic_string());
    out += ",\"schemes\":[";
    for (std::size_t index = 0U; index < request.schemes.size(); ++index) {
        if (index > 0U)
            out.push_back(',');
        append_json_string(out, scheme_name(request.schemes[index]));
    }
    out += "],\"scales\":[";
    for (std::size_t index = 0U; index < request.scales.size(); ++index) {
        if (index > 0U)
            out.push_back(',');
        out += scale_text(request.scales[index]);
    }
    out += "],\"captures\":[";
    for (std::size_t index = 0U; index < report.records.size(); ++index) {
        const PaletteRecord &record = report.records[index];
        out += index > 0U ? ",\n{" : "\n{";
        out += "\"control\":";
        append_json_string(out, record.control);
        append_field(out, "family", record.family);
        append_field(out, "state", record.state);
        append_field(out, "route", gf::specimen_state_route_name(record.route));
        append_field(out, "status", palette_status_name(record.status));
        append_field(out, "scheme", scheme_name(record.scheme));
        out += ",\"scale\":" + scale_text(record.scale);
        append_field(out, "sheet", record.sheet);
        append_place(out, record.place);
        append_field(out, "hash", hex64(record.hash));
        out += record.differs_from_rest ? ",\"differs_from_rest\":true" : ",\"differs_from_rest\":false";
        out += ",\"rules\":[";
        for (std::size_t offset = 0U; offset < record.rule_offsets.size(); ++offset) {
            if (offset > 0U)
                out.push_back(',');
            out += std::to_string(record.rule_offsets[offset]);
        }
        out.push_back(']');
        append_field(out, "detail", record.detail);
        out.push_back('}');
    }
    out += "],\"overview\":[";
    for (std::size_t index = 0U; index < report.overview.size(); ++index) {
        const PaletteOverviewRecord &record = report.overview[index];
        out += index > 0U ? ",\n{" : "\n{";
        out += "\"control\":";
        append_json_string(out, record.control);
        append_field(out, "family", record.family);
        append_field(out, "scheme", scheme_name(record.scheme));
        out += ",\"scale\":" + scale_text(record.scale);
        append_field(out, "sheet", record.sheet);
        append_place(out, record.place);
        const std::uint32_t permille = static_cast<std::uint32_t>(record.dominant_share * 1000.0);
        out += ",\"dominant_permille\":" + std::to_string(permille);
        out += record.blank ? ",\"blank\":true" : ",\"blank\":false";
        out.push_back('}');
    }
    out += "]}\n";
    return out;
}

} // namespace theme_editor
