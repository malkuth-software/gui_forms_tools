// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar

// winforms-converter: the converter's tools as a program. Each subcommand
// runs one tool, for people and for scripts; `serve` runs the converter as
// a GUI.Forms program whose model tools (winforms.*) a model calls when it
// is started with --mcp (GUI.Forms' automation).
//
//   winforms-converter serve [--mcp]
//   winforms-converter list <project>
//   winforms-converter convert <project> <form> [--out DIR] [--form-id ID] [--namespace NS]
//   winforms-converter validate <file.form>
//   winforms-converter diff <before.form> <after.form>
//   winforms-converter preview <file.form> --png OUT.png [--original IN.png] [--scale S]
//   winforms-converter tools
//
// `--json` before the subcommand prints the tool's structured reply
// instead of its text. Exit status: 0 done, 1 refused or not valid, 2 a
// usage error.

#include "converter_tools.hpp"
#include "form_preview.hpp"
#include "winforms_project.hpp"

#include "form_documents.hpp"
#include "winforms_tool_registration.hpp"

#include "gui_forms/application.hpp"
#include "gui_forms/controls/label.hpp"
#include "gui_forms/window.hpp"

#include <cstdio>
#include <exception>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using winforms_converter::ConverterToolReply;
using winforms_converter::ConverterToolSpec;

int usage() {
    std::fputs("usage: winforms-converter [--json] serve|list|convert|validate|diff|preview|tools ...\n"
               "  serve [--mcp]\n"
               "  list <project>\n"
               "  convert <project> <form> [--out DIR] [--form-id ID] [--namespace NS]\n"
               "  validate <file.form>\n"
               "  diff <before.form> <after.form>\n"
               "  preview <file.form> --png OUT.png [--original IN.png] [--scale S]\n"
               "  tools\n",
               stderr);
    return 2;
}

// The value after `flag` among `arguments` from `first`, or empty.
std::string option(const std::vector<std::string_view>& arguments, std::size_t first, std::string_view flag) {
    for (std::size_t index = first; index + 1U < arguments.size(); ++index) {
        if (arguments[index] == flag) return std::string(arguments[index + 1U]);
    }
    return std::string();
}

bool read_file(std::string_view file, std::string& text) {
    winforms_converter::ConversionDiagnosticList diagnostics{};
    const bool read = winforms_converter::read_source_file(file, text, diagnostics);
    for (const winforms_converter::ConversionDiagnostic& record : diagnostics.records()) {
        const std::string line = winforms_converter::conversion_diagnostic_line(record);
        std::fprintf(stderr, "%s\n", line.c_str());
    }
    return read;
}

int print(const ConverterToolReply& reply, bool json) {
    const std::string& shown = json ? reply.json : reply.text;
    std::fwrite(shown.data(), 1U, shown.size(), stdout);
    if (json) std::fputc('\n', stdout);
    const int status = reply.succeeded ? 0 : 1;
    return status;
}

int print_specs() {
    const std::span<const ConverterToolSpec> specs = winforms_converter::converter_tool_specs();
    std::string out = "[";
    for (std::size_t index = 0U; index < specs.size(); ++index) {
        const ConverterToolSpec& spec = specs[index];
        if (index != 0U) out.push_back(',');
        out.append("{\"name\":" + winforms_converter::json_string(spec.name) +
                   ",\"title\":" + winforms_converter::json_string(spec.title) +
                   ",\"description\":" + winforms_converter::json_string(spec.description) +
                   ",\"inputSchema\":" + std::string(spec.input_schema) + ",\"annotations\":{\"readOnlyHint\":" +
                   (spec.read_only ? "true" : "false") + ",\"destructiveHint\":" +
                   (spec.destructive ? "true" : "false") + "}}");
    }
    out.append("]\n");
    std::fwrite(out.data(), 1U, out.size(), stdout);
    return 0;
}

// The serving run: one small window saying what the program offers, with
// the five tools registered for the automation (served with --mcp, read by
// GUI.Forms from the process's arguments). Ends when the window closes.
int serve() {
    gui_forms::ApplicationCreateResult created = gui_forms::Application::create(gui_forms::ApplicationConfig{});
    if (created.application == nullptr) {
        std::fputs("winforms-converter: the application was refused\n", stderr);
        return 1;
    }
    gui_forms::Application& application = *created.application;
    // Made here, on the UI thread, before any any-thread call reads it.
    const winforms_converter::FormsSchema& schema = winforms_converter::registry_schema();
    const std::size_t registered =
        winforms_converter::register_winforms_tools(schema) + winforms_converter::register_winforms_preview_tool(schema);
    const std::string status = "Serving " + std::to_string(registered) +
                               " WinForms conversion tools (winforms.*) to a model connected with --mcp.";
    const std::shared_ptr<gui_forms::Label> root =
        gui_forms::make_control<gui_forms::Label>(gui_forms::StableId("converter.status"), status);
    gui_forms::ApplicationWindowOptions options{};
    options.title = "WinForms converter";
    options.initial_size = gui_forms::Size{560.0, 120.0};
    std::unique_ptr<gui_forms::Window> window = std::make_unique<gui_forms::Window>(root, options.initial_size);
    const gui_forms::ApplicationResult ran = application.run(std::move(window), std::move(options));
    const int status_code = ran.accepted() ? 0 : 1;
    return status_code;
}

int run(const std::vector<std::string_view>& arguments) {
    std::size_t at = 0U;
    bool json = false;
    if (at < arguments.size() && arguments[at] == "--json") {
        json = true;
        at = at + 1U;
    }
    if (at >= arguments.size()) return usage();
    const std::string_view command = arguments[at];
    const std::size_t rest = at + 1U;
    const std::size_t count = arguments.size() - rest;
    if (command == "tools") return print_specs();
    // GUI.Forms reads --mcp itself.
    if (command == "serve") return serve();
    if (command == "list" && count >= 1U) {
        winforms_converter::ListFormsRequest request{};
        request.project = std::string(arguments[rest]);
        return print(winforms_converter::run_list_forms(request), json);
    }
    const winforms_converter::FormsSchema& schema = winforms_converter::registry_schema();
    if (command == "convert" && count >= 2U) {
        winforms_converter::ConvertRequest request{};
        request.project = std::string(arguments[rest]);
        request.form = std::string(arguments[rest + 1U]);
        request.output_directory = option(arguments, rest, "--out");
        request.options.form_id = option(arguments, rest, "--form-id");
        request.options.csharp_namespace = option(arguments, rest, "--namespace");
        return print(winforms_converter::run_convert(request, schema), json);
    }
    if (command == "validate" && count >= 1U) {
        winforms_converter::ValidateRequest request{};
        request.file = std::string(arguments[rest]);
        if (!read_file(request.file, request.document)) return 1;
        return print(winforms_converter::run_validate(request, schema), json);
    }
    if (command == "diff" && count >= 2U) {
        winforms_converter::DiffRequest request{};
        if (!read_file(arguments[rest], request.before) || !read_file(arguments[rest + 1U], request.after)) return 1;
        return print(winforms_converter::run_diff(request), json);
    }
    if (command == "preview" && count >= 1U) {
        winforms_converter::PreviewRequest request{};
        request.file = std::string(arguments[rest]);
        request.output_png = option(arguments, rest, "--png");
        request.original_png = option(arguments, rest, "--original");
        const std::string scale = option(arguments, rest, "--scale");
        if (!scale.empty()) request.scale = std::stod(scale);
        if (request.output_png.empty()) return usage();
        if (!read_file(request.file, request.document)) return 1;
        return print(winforms_converter::run_preview(request, schema), json);
    }
    return usage();
}

} // namespace

int main(int argc, char** argv) {
    std::vector<std::string_view> arguments{};
    for (int index = 1; index < argc; ++index) arguments.emplace_back(argv[index]);
    try {
        return run(arguments);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "winforms-converter: %s\n", error.what());
        return 2;
    }
}
