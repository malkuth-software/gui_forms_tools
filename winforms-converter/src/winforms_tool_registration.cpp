// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar

#include "winforms_tool_registration.hpp"

#include "converter_tools.hpp"
#include "tool_arguments.hpp"
#include "winforms_tool_registration_internal.hpp"

#include "gui_forms/automation/tools/model_tools.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace winforms_converter {

using gui_forms::automation::ModelToolCall;
using gui_forms::automation::ModelToolHandler;
using gui_forms::automation::ModelToolRegistration;
using gui_forms::automation::ModelToolReply;
using gui_forms::automation::ModelToolSpec;

namespace registration_detail {

ModelToolSpec converter_spec(const ConverterToolSpec& spec) noexcept {
    ModelToolSpec made{};
    made.name = spec.name.data();
    made.title = spec.title.data();
    made.description = spec.description.data();
    made.input_schema = spec.input_schema.data();
    made.access = spec.read_only ? gui_forms::automation::ModelToolAccess::read_only
                                 : gui_forms::automation::ModelToolAccess::acting;
    made.destructive = spec.destructive;
    made.thread = gui_forms::automation::ModelToolThread::any;
    return made;
}

void fill_reply(const ConverterToolReply& converted, ModelToolReply& reply) {
    if (!converted.succeeded) {
        reply.fail(gui_forms::automation::ModelToolError::invalid_arguments, converted.text.c_str(), nullptr);
        return;
    }
    static_cast<void>(reply.text(converted.text.data(), converted.text.size()));
    if (!converted.json.empty()) static_cast<void>(reply.structured(converted.json.data(), converted.json.size()));
}

bool read_arguments(const ModelToolCall& call, ToolArguments& arguments, ModelToolReply& reply) {
    const std::string_view json(call.arguments_json, call.arguments_bytes);
    if (arguments.read(json)) return true;
    refuse_arguments(reply, arguments.error().c_str());
    return false;
}

void refuse_arguments(ModelToolReply& reply, const char* message) {
    reply.fail(gui_forms::automation::ModelToolError::invalid_arguments, message, nullptr);
}

} // namespace registration_detail

namespace {

using registration_detail::fill_reply;
using registration_detail::read_arguments;
using registration_detail::refuse_arguments;

void list_forms_tool(void* context, const ModelToolCall& call, ModelToolReply& reply) {
    static_cast<void>(context);
    ToolArguments arguments{};
    if (!read_arguments(call, arguments, reply)) return;
    ListFormsRequest request{};
    request.project = arguments.text_or_empty("project");
    if (request.project.empty()) {
        refuse_arguments(reply, "project is required");
        return;
    }
    fill_reply(run_list_forms(request), reply);
}

void convert_tool(void* context, const ModelToolCall& call, ModelToolReply& reply) {
    ToolArguments arguments{};
    if (!read_arguments(call, arguments, reply)) return;
    ConvertRequest request{};
    request.project = arguments.text_or_empty("project");
    request.form = arguments.text_or_empty("form");
    request.output_directory = arguments.text_or_empty("output_directory");
    request.options.form_id = arguments.text_or_empty("form_id");
    request.options.csharp_namespace = arguments.text_or_empty("csharp_namespace");
    if (request.project.empty() || request.form.empty()) {
        refuse_arguments(reply, "project and form are required");
        return;
    }
    fill_reply(run_convert(request, *static_cast<const FormsSchema*>(context)), reply);
}

void validate_tool(void* context, const ModelToolCall& call, ModelToolReply& reply) {
    ToolArguments arguments{};
    if (!read_arguments(call, arguments, reply)) return;
    ValidateRequest request{};
    request.file = arguments.text_or_empty("file");
    const std::optional<std::string> document = arguments.text("document");
    if (!document) {
        refuse_arguments(reply, "document is required");
        return;
    }
    request.document = *document;
    fill_reply(run_validate(request, *static_cast<const FormsSchema*>(context)), reply);
}

void diff_tool(void* context, const ModelToolCall& call, ModelToolReply& reply) {
    static_cast<void>(context);
    ToolArguments arguments{};
    if (!read_arguments(call, arguments, reply)) return;
    const std::optional<std::string> before = arguments.text("before");
    const std::optional<std::string> after = arguments.text("after");
    if (!before || !after) {
        refuse_arguments(reply, "before and after are required");
        return;
    }
    DiffRequest request{};
    request.before = *before;
    request.after = *after;
    fill_reply(run_diff(request), reply);
}

} // namespace

std::size_t register_winforms_tools(const FormsSchema& schema) {
    const std::span<const ConverterToolSpec> specs = converter_tool_specs();
    const ModelToolHandler handlers[] = {&list_forms_tool, &convert_tool, &validate_tool, &diff_tool};
    // The schema is only read; the registry's context is untyped.
    void* const context = const_cast<FormsSchema*>(&schema);
    std::size_t added = 0U;
    // The first four specs; the fifth, the preview, registers apart.
    for (std::size_t index = 0U; index < 4U && index < specs.size(); ++index) {
        const ModelToolRegistration registered = gui_forms::automation::register_model_tool(
            registration_detail::converter_spec(specs[index]), handlers[index], context);
        if (registered == ModelToolRegistration::added) added = added + 1U;
    }
    return added;
}

} // namespace winforms_converter
