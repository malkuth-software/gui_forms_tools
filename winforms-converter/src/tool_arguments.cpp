// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#include "tool_arguments.hpp"

#include <cstdint>
#include <utility>

namespace winforms_converter {

bool ToolArguments::read(std::string_view json) {
    document_ = stx_json::Document{};
    error_.clear();
    stx_json::Limits limits{};
    // The object itself is at depth 1, its members' values below it.
    limits.depth = static_cast<std::uint32_t>(maximum_argument_depth + 1U);
    stx_json::Options options{};
    options.duplicates = stx_json::Duplicates::keep;
    stx_json::ReadResult result = stx_json::read(json, limits, options);
    stx_json::Document* const document = result.document();
    if (document == nullptr || !(*document).is((*document).root(), stx_json::Kind::object)) {
        error_ = "the arguments are not one JSON object";
        return false;
    }
    document_ = std::move(*document);
    return true;
}

std::optional<std::string> ToolArguments::text(std::string_view name) const {
    const std::optional<stx_json::ValueRef> member = document_.member(document_.root(), name);
    if (!member) return std::nullopt;
    const std::optional<std::string_view> value = document_.string(*member);
    if (!value) return std::nullopt;
    return std::string(*value);
}

std::string ToolArguments::text_or_empty(std::string_view name) const {
    const std::optional<std::string> found = text(name);
    std::string value = found ? *found : std::string();
    return value;
}

std::optional<double> ToolArguments::number(std::string_view name) const {
    const std::optional<stx_json::ValueRef> member = document_.member(document_.root(), name);
    if (!member) return std::nullopt;
    return document_.number(*member);
}

} // namespace winforms_converter
