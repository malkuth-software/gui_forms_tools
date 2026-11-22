// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#include "screencap.hpp"
#include "capture_sheet.hpp"
#include "png_writer.hpp"
#include <array>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <stxlib/optional.hpp>

namespace theme_editor {
namespace gf = gui_forms;

namespace {

// The sheet's width before shelves wrap, and the space around captures, in
// pixels at the window's scale.
constexpr double sheet_width_logical = 1200.0;
constexpr double sheet_gap_logical = 16.0;

// A snapshot's pixels, copied out of the image registry before the snapshot
// is released.
struct OwnedCapture final {
    std::uint32_t width{};
    std::uint32_t height{};
    std::uint64_t row_bytes{};
    std::vector<std::byte> pixels{};
};

std::optional<OwnedCapture> snapshot(gf::Window &window, const gf::Control::Ptr &control) {
    const stxlib::Optional<gf::ControlSnapshot> snapshot = window.snapshot_control(control, window.scale());
    const gf::ControlSnapshot *const taken = snapshot.value();
    if (taken == nullptr)
        return std::nullopt;
    std::optional<OwnedCapture> result{};
    const stxlib::Optional<gf::ImageResourceView> found = window.image_resources().find((*taken).image);
    const gf::ImageResourceView *const view = found.value();
    if (view != nullptr && (*view).encoding == gf::ImageResourceEncoding::bgra32_premultiplied) {
        OwnedCapture capture{};
        capture.width = (*taken).pixel_width;
        capture.height = (*taken).pixel_height;
        capture.row_bytes = (*view).row_bytes;
        capture.pixels.assign((*view).encoded.begin(), (*view).encoded.end());
        result = std::move(capture);
    }
    static_cast<void>(window.release_control_snapshot((*taken).image));
    return result;
}

BgraImage image_of(const OwnedCapture &capture) {
    const BgraImage image{capture.width, capture.height, capture.row_bytes, capture.pixels};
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

std::uint32_t background_of(const gf::Control &control) {
    const gf::Color face = control.effective_theme().basic_style().face;
    const std::uint32_t result = (static_cast<std::uint32_t>(face.red) << 16U) |
                                 (static_cast<std::uint32_t>(face.green) << 8U) |
                                 static_cast<std::uint32_t>(face.blue);
    return result;
}

// Shows the page that was shown when it goes out of scope.
struct PageRestore final {
    SpecimenStage &stage;
    gf::Window &window;
    std::size_t page{};
    ~PageRestore() {
        stage.show_page(page);
        window.perform_layout();
    }
};

} // namespace

CaptureReport capture_control(gf::Window &window, const gf::Control::Ptr &control,
                              const std::filesystem::path &file) {
    CaptureReport report{};
    window.perform_layout();
    const std::optional<OwnedCapture> capture = snapshot(window, control);
    if (!capture) {
        report.message = "Nothing captured: this window cannot draw offscreen (no framebuffer painter).";
        return report;
    }
    // Over the control's face colour: the snapshot leaves what the subtree
    // does not paint transparent, and the window's backplane is not drawn.
    std::vector<CaptureEntry> entries(1U);
    entries[0].stable_id = std::string((*control).stable_id().value());
    entries[0].type = control_type_name(*control);
    entries[0].size = PixelSize{(*capture).width, (*capture).height};
    const SheetLayout layout = shelf_layout(entries, (*capture).width, 0U);
    const std::array<BgraImage, 1U> images{image_of(*capture)};
    std::vector<std::byte> pixels{};
    compose_sheet(layout, images, background_of(*control), pixels);
    const BgraImage opaque{layout.width, layout.height, static_cast<std::uint64_t>(layout.width) * 4U, pixels};
    write_file(file, encode_png(opaque));
    report.written.push_back(file);
    report.message = "Captured " + file.string();
    return report;
}

CaptureReport capture_pages(gf::Window &window, SpecimenStage &stage, std::span<const std::size_t> pages,
                            const std::filesystem::path &directory) {
    CaptureReport report{};
    const PageRestore restore{stage, window, stage.current_page()};
    for (const std::size_t index : pages) {
        stage.show_page(index);
        window.perform_layout();
        const SpecimenPage &page = stage.pages()[index];
        const std::optional<OwnedCapture> capture = snapshot(window, page.root);
        if (!capture) {
            report.message = "Nothing captured: this window cannot draw offscreen (no framebuffer painter).";
            return report;
        }
        const std::filesystem::path path = directory / (page.name + ".png");
        write_file(path, encode_png(image_of(*capture)));
        report.written.push_back(path);
    }
    report.message = "Captured " + std::to_string(report.written.size()) +
                     (report.written.size() == 1U ? " page to " : " pages to ") + directory.string();
    return report;
}

CaptureReport capture_sheet(gf::Window &window, SpecimenStage &stage, std::span<const std::size_t> pages,
                            const std::filesystem::path &directory) {
    CaptureReport report{};
    std::vector<CaptureEntry> entries{};
    std::vector<OwnedCapture> captures{};
    {
        const PageRestore restore{stage, window, stage.current_page()};
        std::vector<gf::Control::Ptr> controls{};
        for (const std::size_t index : pages) {
            stage.show_page(index);
            window.perform_layout();
            controls.clear();
            stage.append_leaf_controls(index, controls);
            for (const gf::Control::Ptr &control : controls) {
                std::optional<OwnedCapture> capture = snapshot(window, control);
                if (!capture) {
                    report.message = "Nothing captured: this window cannot draw offscreen (no framebuffer painter).";
                    return report;
                }
                CaptureEntry entry{};
                entry.page = stage.pages()[index].name;
                entry.stable_id = std::string((*control).stable_id().value());
                entry.type = control_type_name(*control);
                entry.size = PixelSize{(*capture).width, (*capture).height};
                entries.push_back(std::move(entry));
                captures.push_back(std::move(*capture));
            }
        }
    }
    if (entries.empty()) {
        report.message = "Nothing to capture on those pages.";
        return report;
    }
    const double scale = window.scale() > 0.0 ? window.scale() : 1.0;
    const SheetLayout layout = shelf_layout(entries, static_cast<std::uint32_t>(sheet_width_logical * scale),
                                            static_cast<std::uint32_t>(sheet_gap_logical * scale));
    std::vector<BgraImage> images{};
    images.reserve(captures.size());
    for (const OwnedCapture &capture : captures)
        images.push_back(image_of(capture));
    std::vector<std::byte> pixels{};
    compose_sheet(layout, images, background_of(stage), pixels);
    const BgraImage sheet{layout.width, layout.height, static_cast<std::uint64_t>(layout.width) * 4U, pixels};
    const std::filesystem::path image_path = directory / "controls.png";
    const std::filesystem::path manifest_path = directory / "controls.json";
    write_file(image_path, encode_png(sheet));
    write_file(manifest_path, sheet_manifest(entries, layout));
    report.written.push_back(image_path);
    report.written.push_back(manifest_path);
    report.message = "Captured " + std::to_string(entries.size()) + " controls to " + image_path.string();
    return report;
}

} // namespace theme_editor
