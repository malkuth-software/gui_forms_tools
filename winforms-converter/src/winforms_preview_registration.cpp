// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar

// winforms.preview, apart from winforms_tool_registration.cpp so that only a
// program that registers it needs the Application library's raster.

#include "winforms_tool_registration.hpp"

#include "form_preview.hpp"
#include "tool_arguments.hpp"
#include "winforms_tool_registration_internal.hpp"

#include "gui_forms/automation/tools/model_tools.hpp"

#include <optional>
#include <span>
#include <string>

namespace winforms_converter {

using gui_forms::automation::ModelToolCall;
using gui_forms::automation::ModelToolRegistration;
using gui_forms::automation::ModelToolReply;
using gui_forms::automation::ModelToolSpec;

namespace {

void preview_tool(void* context, const ModelToolCall& call, ModelToolReply& reply) {
    ToolArguments arguments{};
    if (!registration_detail::read_arguments(call, arguments, reply)) return;
    const std::optional<std::string> document = arguments.text("document");
    const std::optional<std::string> output = arguments.text("output_png");
    if (!document || !output) {
        registration_detail::refuse_arguments(reply, "document and output_png are required");
        return;
    }
    PreviewRequest request{};
    request.document = *document;
    request.output_png = *output;
    request.file = arguments.text_or_empty("file");
    request.original_png = arguments.text_or_empty("original_png");
    const std::optional<double> scale = arguments.number("scale");
    if (scale) request.scale = *scale;
    registration_detail::fill_reply(run_preview(request, *static_cast<const FormsSchema*>(context)), reply);
}

} // namespace

std::size_t register_winforms_preview_tool(const FormsSchema& schema) {
    const std::span<const ConverterToolSpec> specs = converter_tool_specs();
    if (specs.size() < 5U) return 0U;
    ModelToolSpec spec = registration_detail::converter_spec(specs[4]);
    // It makes a window to capture: the UI thread.
    spec.thread = gui_forms::automation::ModelToolThread::ui;
    const ModelToolRegistration registered = gui_forms::automation::register_model_tool(
        spec, &preview_tool, const_cast<FormsSchema*>(&schema));
    return registered == ModelToolRegistration::added ? 1U : 0U;
}

} // namespace winforms_converter
