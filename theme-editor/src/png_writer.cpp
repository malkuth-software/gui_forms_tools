// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#include "png_writer.hpp"
#include <stdexcept>
#include <stx_png/encoder.hpp>
#include <vector>

namespace theme_editor {

std::string encode_png(const BgraImage &image) {
    if (image.width == 0U || image.height == 0U)
        throw std::invalid_argument("An empty image has no PNG.");
    if (image.width > maximum_png_side || image.height > maximum_png_side)
        throw std::length_error("The image is too large to capture.");
    const std::uint64_t row_pixels_bytes = static_cast<std::uint64_t>(image.width) * 4U;
    if (image.row_bytes < row_pixels_bytes)
        throw std::invalid_argument("The image's rows are shorter than its width.");
    if (image.pixels.size() < image.row_bytes * image.height)
        throw std::invalid_argument("The image has fewer pixel bytes than its rows need.");
    stx_png::PngEncodeInput input{};
    input.width = image.width;
    input.height = image.height;
    input.row_bytes = image.row_bytes;
    input.pixels = image.pixels;
    input.order = stx_png::PngChannelOrder::bgra;
    input.alpha = stx_png::PngSourceAlpha::premultiplied;
    std::vector<std::byte> encoded{};
    if (!stx_png::encode_png(input, encoded))
        throw std::runtime_error("The PNG encoder refused the capture.");
    const std::string file(reinterpret_cast<const char *>(encoded.data()), encoded.size());
    return file;
}

} // namespace theme_editor
