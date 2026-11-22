// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#include "capture_sheet.hpp"
#include <algorithm>
#include <stdexcept>

namespace theme_editor {
namespace {

void append_json_string(std::string &out, const std::string &value) {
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

void append_number_field(std::string &out, const char *name, std::uint32_t value) {
    out += ",\"";
    out += name;
    out += "\":";
    out += std::to_string(value);
}

// The shelf in progress: its first entry, top, height and used width.
struct Shelf final {
    std::size_t first{};
    std::uint32_t top{};
    std::uint32_t height{};
    std::uint32_t right{};
};

} // namespace

SheetLayout shelf_layout(std::span<const CaptureEntry> entries, std::uint32_t maximum_width, std::uint32_t gap) {
    SheetLayout layout{};
    layout.places.resize(entries.size());
    if (entries.empty())
        return layout;
    std::uint32_t sheet_width = 0U;
    Shelf shelf{0U, gap, 0U, gap};
    // Centres the finished shelf's entries in its height.
    for (std::size_t index = 0U; index <= entries.size(); ++index) {
        const bool end = index == entries.size();
        const bool new_page = !end && index > 0U && entries[index].page != entries[index - 1U].page;
        const bool overflow = !end && index > shelf.first &&
                              shelf.right + entries[index].size.width + gap > maximum_width;
        if (end || new_page || overflow) {
            for (std::size_t placed = shelf.first; placed < index; ++placed) {
                PixelRect &place = layout.places[placed];
                place.y = shelf.top + (shelf.height - place.height) / 2U;
            }
            sheet_width = std::max(sheet_width, shelf.right);
            if (end)
                break;
            const std::uint32_t band_gap = new_page ? 2U * gap : gap;
            shelf = Shelf{index, shelf.top + shelf.height + band_gap, 0U, gap};
        }
        const PixelSize size = entries[index].size;
        PixelRect &place = layout.places[index];
        place.x = shelf.right;
        place.width = size.width;
        place.height = size.height;
        shelf.right += size.width + gap;
        shelf.height = std::max(shelf.height, size.height);
    }
    layout.width = sheet_width;
    layout.height = shelf.top + shelf.height + gap;
    return layout;
}

void compose_sheet(const SheetLayout &layout, std::span<const BgraImage> images, std::uint32_t background,
                   std::vector<std::byte> &pixels) {
    if (images.size() != layout.places.size())
        throw std::invalid_argument("A sheet needs one image per place.");
    for (std::size_t index = 0U; index < images.size(); ++index) {
        const BgraImage &image = images[index];
        const PixelRect &place = layout.places[index];
        const bool fits = image.width == place.width && image.height == place.height &&
                          image.row_bytes >= static_cast<std::uint64_t>(image.width) * 4U &&
                          image.pixels.size() >= image.row_bytes * image.height &&
                          place.x + place.width <= layout.width && place.y + place.height <= layout.height;
        if (!fits)
            throw std::invalid_argument("A capture does not match its place.");
    }
    const std::size_t row_bytes = static_cast<std::size_t>(layout.width) * 4U;
    pixels.assign(row_bytes * layout.height, std::byte{0});
    const std::byte blue{static_cast<unsigned char>(background)};
    const std::byte green{static_cast<unsigned char>(background >> 8U)};
    const std::byte red{static_cast<unsigned char>(background >> 16U)};
    for (std::size_t at = 0U; at < pixels.size(); at += 4U) {
        pixels[at] = blue;
        pixels[at + 1U] = green;
        pixels[at + 2U] = red;
        pixels[at + 3U] = std::byte{255};
    }
    for (std::size_t index = 0U; index < images.size(); ++index) {
        const BgraImage &image = images[index];
        const PixelRect &place = layout.places[index];
        for (std::uint32_t row = 0U; row < image.height; ++row) {
            const std::byte *source = image.pixels.data() + static_cast<std::size_t>(row) * image.row_bytes;
            std::byte *target = pixels.data() + static_cast<std::size_t>(place.y + row) * row_bytes +
                                static_cast<std::size_t>(place.x) * 4U;
            for (std::uint32_t column = 0U; column < image.width; ++column) {
                const std::size_t at = static_cast<std::size_t>(column) * 4U;
                const unsigned alpha = static_cast<unsigned>(source[at + 3U]);
                const unsigned keep = 255U - alpha;
                // Premultiplied source over: out = source + target * (1 - alpha).
                for (std::size_t channel = 0U; channel < 4U; ++channel) {
                    const unsigned under = static_cast<unsigned>(target[at + channel]);
                    const unsigned over = static_cast<unsigned>(source[at + channel]);
                    const unsigned blended = over + (under * keep + 127U) / 255U;
                    target[at + channel] = std::byte{static_cast<unsigned char>(blended > 255U ? 255U : blended)};
                }
            }
        }
    }
}

std::string sheet_manifest(std::span<const CaptureEntry> entries, const SheetLayout &layout) {
    std::string out = "{\"width\":" + std::to_string(layout.width) + ",\"height\":" + std::to_string(layout.height) +
                      ",\"captures\":[";
    for (std::size_t index = 0U; index < entries.size() && index < layout.places.size(); ++index) {
        if (index > 0U)
            out.push_back(',');
        const CaptureEntry &entry = entries[index];
        const PixelRect &place = layout.places[index];
        out += "{\"page\":";
        append_json_string(out, entry.page);
        out += ",\"id\":";
        append_json_string(out, entry.stable_id);
        out += ",\"type\":";
        append_json_string(out, entry.type);
        append_number_field(out, "x", place.x);
        append_number_field(out, "y", place.y);
        append_number_field(out, "width", place.width);
        append_number_field(out, "height", place.height);
        out.push_back('}');
    }
    out += "]}\n";
    return out;
}

} // namespace theme_editor
