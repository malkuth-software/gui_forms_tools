// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar

#pragma once

// Shared by the converter's two registration files. Internal.

#include "converter_tools.hpp"
#include "tool_arguments.hpp"

#include "gui_forms/automation/tools/model_tools.hpp"

#include <string_view>

namespace winforms_converter::registration_detail {

// The public spec of a converter tool spec (any thread). The texts are
// the specs' literals, which are NUL-terminated.
[[nodiscard]] gui_forms::automation::ModelToolSpec converter_spec(const ConverterToolSpec& spec) noexcept;

// Fills `reply` from a converter reply: its text and structured JSON, or a
// failure carrying the text.
void fill_reply(const ConverterToolReply& converted, gui_forms::automation::ModelToolReply& reply);

// Reads the call's arguments; false, failing `reply` with the reason, when
// they are not one JSON object.
[[nodiscard]] bool read_arguments(const gui_forms::automation::ModelToolCall& call, ToolArguments& arguments,
                                  gui_forms::automation::ModelToolReply& reply);

// Fails `reply` as invalid arguments with `message`.
void refuse_arguments(gui_forms::automation::ModelToolReply& reply, const char* message);

} // namespace winforms_converter::registration_detail
