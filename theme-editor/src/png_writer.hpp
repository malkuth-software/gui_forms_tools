// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#pragma once
// Writes premultiplied BGRA8 pixels (GUI.Forms' one surface format) as a PNG
// file's bytes, through stx_png's encoder (the one every GUI.Forms host
// uses): RGBA8, alpha un-premultiplied, deterministic output.
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace theme_editor {

struct BgraImage final {
    std::uint32_t width{};
    std::uint32_t height{};
    // Bytes per row, at least width * 4.
    std::uint64_t row_bytes{};
    // height * row_bytes bytes, borrowed.
    std::span<const std::byte> pixels{};
};

// The largest side the writer accepts, in pixels.
inline constexpr std::uint32_t maximum_png_side = 16384U;

// The PNG file for `image`. Refused with std::invalid_argument for an empty
// image, rows shorter than width * 4, or fewer pixel bytes than the rows
// need; with std::length_error past maximum_png_side pixels a side; with
// std::runtime_error when the encoder fails.
[[nodiscard]] std::string encode_png(const BgraImage &image);

} // namespace theme_editor
