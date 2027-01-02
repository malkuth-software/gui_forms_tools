// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#pragma once
// The screencap utensil's contact sheet: per-control captures arranged for
// reference work, without a window. Captures keep their pages' order and
// each page's document order, so a sheet reads like the pages it came from:
//
// - each page starts a new band, set apart from the one before by twice
//   the gap;
// - within a page, captures fill shelves left to right, a new shelf starting
//   when the next capture would pass the sheet's width;
// - a shelf is as tall as its tallest capture, and shorter ones are centred
//   in it, so baselines of like controls line up across a shelf.
//
// The sheet is composed over an opaque background in premultiplied BGRA8
// (the surface format), and a JSON manifest names each capture's page,
// stable ID, type and place, for tools that cut the sheet up again.
#include "png_writer.hpp"
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace theme_editor {

struct PixelSize final {
    std::uint32_t width{};
    std::uint32_t height{};
};

struct PixelRect final {
    std::uint32_t x{};
    std::uint32_t y{};
    std::uint32_t width{};
    std::uint32_t height{};
    friend constexpr bool operator==(const PixelRect &left, const PixelRect &right) noexcept {
        return left.x == right.x && left.y == right.y && left.width == right.width && left.height == right.height;
    }
};

// One capture to place: which page it belongs to (captures of one page are
// consecutive), what it is, and its size in pixels.
struct CaptureEntry final {
    std::string page{};
    std::string stable_id{};
    std::string type{};
    PixelSize size{};
};

struct SheetLayout final {
    std::uint32_t width{};
    std::uint32_t height{};
    // One place per entry, in the entries' order.
    std::vector<PixelRect> places{};
};

// Places `entries` as described above, within `maximum_width` (a capture
// wider than it gets a shelf of its own and widens the sheet), `gap` pixels
// apart and from the edges. An empty list gives an empty sheet.
[[nodiscard]] SheetLayout shelf_layout(std::span<const CaptureEntry> entries, std::uint32_t maximum_width,
                                       std::uint32_t gap);

// Composes the sheet: `background` (B, G, R, A=255 bytes) everywhere, then
// each image source-over at its place. `images` has one image per place,
// each the place's size. Fills `pixels` (resized to width * height * 4).
// Refused with std::invalid_argument when the counts or sizes differ.
void compose_sheet(const SheetLayout &layout, std::span<const BgraImage> images, std::uint32_t background,
                   std::vector<std::byte> &pixels);

// The manifest: {"width":..,"height":..,"captures":[{"page":..,"id":..,
// "type":..,"x":..,"y":..,"width":..,"height":..},...]}, with strings
// escaped for JSON.
[[nodiscard]] std::string sheet_manifest(std::span<const CaptureEntry> entries, const SheetLayout &layout);

} // namespace theme_editor
