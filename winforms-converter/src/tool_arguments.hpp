// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar

#pragma once

// A tool call's arguments: one JSON object, of which the converter's tools
// read only string and number members. The object is read by stx_json (the
// SDK's JSON reader); nested objects and arrays are allowed to a bounded
// depth, so a client may send members a tool does not read. A name given
// twice keeps its first member.

#include <stx_json/json.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace winforms_converter {

// The deepest nesting a skipped member may have.
inline constexpr std::size_t maximum_argument_depth = 32U;

class ToolArguments final {
public:
    // Reads `json`; false, with the reason in error(), when it is not one
    // JSON object.
    [[nodiscard]] bool read(std::string_view json);
    [[nodiscard]] const std::string& error() const& noexcept { return error_; }
    const std::string& error() const&& = delete;

    // The member `name` when it is a string.
    [[nodiscard]] std::optional<std::string> text(std::string_view name) const;
    // The member `name` when it is a string, else empty.
    [[nodiscard]] std::string text_or_empty(std::string_view name) const;
    // The member `name` when it is a number.
    [[nodiscard]] std::optional<double> number(std::string_view name) const;

private:
    stx_json::Document document_{};
    std::string error_{};
};

} // namespace winforms_converter
