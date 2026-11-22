// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
// The windowless pieces: the PNG writer (stx_png underneath), the contact
// sheet's shelves, composition and manifest, and the preview package the
// Compile button builds (its SHA-256 is GUI.Forms' own).
#include "capture_sheet.hpp"
#include "png_writer.hpp"
#include "sheet_compiler.hpp"
#include <stx_png/decoder.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace te = theme_editor;

void check(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(message);
}

std::uint32_t big_endian_at(const std::string &bytes, std::size_t at) {
    std::uint32_t value = 0U;
    for (std::size_t index = 0U; index < 4U; ++index)
        value = (value << 8U) | static_cast<std::uint8_t>(bytes[at + index]);
    return value;
}

std::span<const std::byte> bytes_of(const std::string &file) {
    const std::span<const std::byte> result(reinterpret_cast<const std::byte *>(file.data()), file.size());
    return result;
}

void verify_png() {
    // Two pixels in rows padded to 12 bytes: opaque B=10 G=20 R=30, then
    // premultiplied half-transparent red.
    const std::array<std::byte, 12U> pixels{std::byte{10}, std::byte{20}, std::byte{30},  std::byte{255},
                                            std::byte{0},  std::byte{0},  std::byte{128}, std::byte{128},
                                            std::byte{0},  std::byte{0},  std::byte{0},   std::byte{0}};
    const std::string png = te::encode_png(te::BgraImage{2U, 1U, 12U, pixels});
    check(png.compare(0U, 8U, std::string("\x89PNG\r\n\x1a\n", 8U)) == 0, "The PNG signature");
    check(big_endian_at(png, 8U) == 13U && png.compare(12U, 4U, "IHDR") == 0, "IHDR comes first");
    check(big_endian_at(png, 16U) == 2U && big_endian_at(png, 20U) == 1U, "IHDR holds the size");
    check(png.compare(png.size() - 8U, 4U, "IEND") == 0, "IEND ends the file");
    const stx_png::PngDecodeResult inspected = stx_png::inspect_png_samples(bytes_of(png), stx_png::PngDecodeLimits{});
    check(inspected.error == stx_png::PngDecodeError::none && inspected.layout.width == 2U &&
              inspected.layout.height == 1U && inspected.layout.depth == 8U && inspected.layout.color == 6U,
          "An eight-bit RGBA PNG the decoder accepts");
    check(te::encode_png(te::BgraImage{2U, 1U, 12U, pixels}) == png, "The output is deterministic");

    bool refused = false;
    try {
        static_cast<void>(te::encode_png(te::BgraImage{4U, 1U, 12U, pixels}));
    } catch (const std::invalid_argument &) {
        refused = true;
    }
    check(refused, "Rows shorter than the width are refused");
    refused = false;
    try {
        static_cast<void>(te::encode_png(te::BgraImage{0U, 1U, 4U, pixels}));
    } catch (const std::invalid_argument &) {
        refused = true;
    }
    check(refused, "An empty image is refused");
    refused = false;
    try {
        static_cast<void>(te::encode_png(te::BgraImage{te::maximum_png_side + 1U, 1U, 12U, pixels}));
    } catch (const std::length_error &) {
        refused = true;
    }
    check(refused, "An image past the largest side is refused");
}

te::CaptureEntry entry(const char *page, const char *id, std::uint32_t width, std::uint32_t height) {
    te::CaptureEntry result{};
    result.page = page;
    result.stable_id = id;
    result.type = "button";
    result.size = te::PixelSize{width, height};
    return result;
}

void verify_shelves() {
    check(te::shelf_layout({}, 100U, 4U).places.empty(), "No captures, no places");
    std::vector<te::CaptureEntry> entries{};
    entries.push_back(entry("a", "a.one", 10U, 6U));
    entries.push_back(entry("a", "a.two", 10U, 2U));
    entries.push_back(entry("a", "a.three", 10U, 4U));
    entries.push_back(entry("b", "b.one", 5U, 5U));
    const te::SheetLayout layout = te::shelf_layout(entries, 40U, 4U);
    check(layout.places.size() == 4U, "One place per capture");
    check(layout.places[0] == te::PixelRect{4U, 4U, 10U, 6U}, "The first capture sits a gap from the corner");
    check(layout.places[1] == te::PixelRect{18U, 6U, 10U, 2U}, "A shorter capture is centred in its shelf");
    check(layout.places[2] == te::PixelRect{4U, 14U, 10U, 4U}, "A capture past the width starts a shelf");
    check(layout.places[3] == te::PixelRect{4U, 26U, 5U, 5U}, "A new page starts a band two gaps down");
    check(layout.width == 32U && layout.height == 35U, "The sheet holds every shelf and its margins");

    std::vector<te::CaptureEntry> wide{};
    wide.push_back(entry("a", "a.wide", 60U, 3U));
    const te::SheetLayout widened = te::shelf_layout(wide, 40U, 4U);
    check(widened.width == 68U && widened.places[0].x == 4U, "A capture wider than the sheet widens it");
}

void verify_compose_and_manifest() {
    std::vector<te::CaptureEntry> entries{};
    entries.push_back(entry("a", "a.\"quoted\"", 1U, 1U));
    const te::SheetLayout layout = te::shelf_layout(entries, 100U, 1U);
    check(layout.width == 3U && layout.height == 3U, "One pixel and its margins");
    const std::array<std::byte, 4U> half{std::byte{0}, std::byte{0}, std::byte{128}, std::byte{128}};
    const std::array<te::BgraImage, 1U> images{te::BgraImage{1U, 1U, 4U, half}};
    std::vector<std::byte> pixels{};
    te::compose_sheet(layout, images, 0xFFFFFFU, pixels);
    check(pixels.size() == 36U, "The sheet is width * height * 4 bytes");
    check(pixels[0] == std::byte{255} && pixels[3] == std::byte{255}, "The background is opaque");
    const std::size_t centre = 16U;
    check(pixels[centre] == std::byte{127} && pixels[centre + 1U] == std::byte{127} &&
              pixels[centre + 2U] == std::byte{255} && pixels[centre + 3U] == std::byte{255},
          "Premultiplied source over white");

    bool refused = false;
    try {
        te::compose_sheet(layout, {}, 0U, pixels);
    } catch (const std::invalid_argument &) {
        refused = true;
    }
    check(refused, "A sheet needs one image per place");

    const std::string manifest = te::sheet_manifest(entries, layout);
    check(manifest.find("\"width\":3") != std::string::npos && manifest.find("\"x\":1") != std::string::npos,
          "The manifest gives the sheet and each place");
    check(manifest.find("a.\\\"quoted\\\"") != std::string::npos, "Strings are escaped for JSON");
}

void verify_preview_package() {
    check(te::package_sheet_path("X:\\themes\\dark.theme.css") == "dark.theme.css", "Only the file name is kept");
    check(te::package_sheet_path("/themes/light.css") == "light.css", "POSIX separators too");
    check(te::package_sheet_path("") == "sheet.theme.css", "An untitled sheet has a default name");
    check(te::package_sheet_path("odd\"name.css") == "odd_name.css", "Characters JSON would need are replaced");
    const std::string manifest = te::preview_manifest("dark.theme.css", "abc");
    check(manifest.find("\"format\": \"gui-forms-theme/1\"") != std::string::npos, "The manifest's format");
    check(manifest.find(std::string("\"name\": \"") + std::string(te::preview_package_name) + "\"") !=
              std::string::npos,
          "The preview package's name");
    check(manifest.find("\"path\": \"dark.theme.css\"") != std::string::npos, "The sheet's path");
    check(manifest.find("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") != std::string::npos,
          "The sheet's SHA-256");
}

} // namespace

int main() {
    try {
        verify_png();
        verify_shelves();
        verify_compose_and_manifest();
        verify_preview_package();
        std::cout << "Theme editor core tests passed\n";
        return 0;
    } catch (const std::exception &failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
