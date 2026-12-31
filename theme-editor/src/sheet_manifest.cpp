// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#include "sheet_manifest.hpp"
#include "sheet_compiler.hpp"
#include <cstddef>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace theme_editor {
namespace gf = gui_forms;

namespace {

constexpr std::size_t most_name_bytes = 64U;

// The package's name from the sheet's file name: its first part, as a
// package name may be spelled (lowercase letters, digits and '-', a letter
// or digit first).
std::string package_name_of(std::string_view sheet_file) {
    const std::size_t dot = sheet_file.find('.');
    const std::string_view stem = dot == std::string_view::npos ? sheet_file : sheet_file.substr(0U, dot);
    std::string name{};
    for (const char character : stem) {
        if (name.size() == most_name_bytes)
            break;
        const char lower = character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a') : character;
        const bool kept = (lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9');
        if (kept)
            name.push_back(lower);
        else if (!name.empty())
            name.push_back('-');
    }
    while (!name.empty() && name.back() == '-')
        name.pop_back();
    return name.empty() ? std::string("sheet") : name;
}

// The manifest's spelling of `base`: its `"base"`, and its `"base-variant"`
// (empty for none).
struct BaseSpelling final {
    std::string base{};
    std::string variant{};
};

BaseSpelling spelling_of(const ThemeBaseChoice &base) {
    BaseSpelling spelled{};
    spelled.base = base.kind == BaseKind::none ? std::string("none") : std::string(base.id);
    if (base.kind == BaseKind::color)
        spelled.variant = "color";
    return spelled;
}

std::size_t skip_space(std::string_view text, std::size_t at) noexcept {
    while (at < text.size() && (text[at] == ' ' || text[at] == '\t' || text[at] == '\r' || text[at] == '\n'))
        ++at;
    return at;
}

// The end of the string starting at `at` (a '"'), past its closing quote;
// its text, \" and \\ unescaped, into `value`.
std::size_t read_string(std::string_view text, std::size_t at, std::string &value) {
    value.clear();
    std::size_t index = at + 1U;
    while (index < text.size() && text[index] != '"') {
        if (text[index] == '\\' && index + 1U < text.size()) {
            ++index;
        }
        value.push_back(text[index]);
        ++index;
    }
    return index < text.size() ? index + 1U : text.size();
}

// The end of the value starting at `at`: a string, or anything up to the
// ',' or '}' at its own depth.
std::size_t skip_value(std::string_view text, std::size_t at) {
    std::size_t depth = 0U;
    std::size_t index = at;
    std::string ignored{};
    while (index < text.size()) {
        const char character = text[index];
        if (character == '"') {
            index = read_string(text, index, ignored);
            if (depth == 0U)
                return index;
            continue;
        }
        if (character == '{' || character == '[')
            ++depth;
        if (character == '}' || character == ']') {
            if (depth == 0U)
                return index;
            --depth;
            if (depth == 0U)
                return index + 1U;
        }
        if (character == ',' && depth == 0U)
            return index;
        ++index;
    }
    return index;
}

std::string text_of(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return text;
}

std::string utf8_name(const std::filesystem::path &path) {
    const std::u8string bytes = path.filename().u8string();
    const std::string name(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    return name;
}

} // namespace

std::string sheet_manifest(std::string_view sheet_file, std::string_view sheet_bytes, const ThemeBaseChoice &base) {
    const BaseSpelling spelled = spelling_of(base);
    std::string manifest = "{\n  \"format\": \"gui-forms-theme/2\",\n  \"name\": \"" + package_name_of(sheet_file) + "\",\n";
    manifest += "  \"version\": \"1.0.0\",\n  \"engine\": \">=0.3\",\n  \"provenance\": \"";
    manifest += editor_manifest_provenance;
    manifest += "\",\n  \"base\": \"" + spelled.base + "\",\n";
    if (!spelled.variant.empty())
        manifest += "  \"base-variant\": \"" + spelled.variant + "\",\n";
    manifest += "  \"sheet\": {\"path\": \"" + package_sheet_path(sheet_file) + "\", \"sha256\": \"";
    manifest += gf::sha256_hex(gf::sha256_of_text(sheet_bytes));
    manifest += "\"}\n}\n";
    return manifest;
}

std::optional<std::string> manifest_member(std::string_view text, std::string_view key) {
    std::size_t index = skip_space(text, 0U);
    if (index >= text.size() || text[index] != '{')
        return std::nullopt;
    index = skip_space(text, index + 1U);
    std::string name{};
    while (index < text.size() && text[index] == '"') {
        index = skip_space(text, read_string(text, index, name));
        if (index >= text.size() || text[index] != ':')
            return std::nullopt;
        const std::size_t start = skip_space(text, index + 1U);
        const std::size_t end = skip_value(text, start);
        if (name == key) {
            if (start < text.size() && text[start] == '"') {
                std::string value{};
                static_cast<void>(read_string(text, start, value));
                return value;
            }
            return std::string(text.substr(start, end - start));
        }
        index = skip_space(text, end);
        if (index < text.size() && text[index] == ',')
            index = skip_space(text, index + 1U);
    }
    return std::nullopt;
}

ManifestBase read_manifest_base(const std::filesystem::path &sheet) {
    ManifestBase found{};
    const std::filesystem::path manifest_path = sheet.parent_path() / "theme.json";
    std::error_code ignored{};
    if (!std::filesystem::is_regular_file(manifest_path, ignored))
        return found;
    const std::string text = text_of(manifest_path);
    const std::optional<std::string> provenance = manifest_member(text, "provenance");
    found.written_by_editor = provenance.has_value() && *provenance == editor_manifest_provenance;
    const std::optional<std::string> sheet_member = manifest_member(text, "sheet");
    const std::optional<std::string> path =
        sheet_member.has_value() ? manifest_member(*sheet_member, "path") : std::nullopt;
    found.names_sheet = path.has_value() && *path == package_sheet_path(utf8_name(sheet));
    if (!found.names_sheet)
        return found;
    const std::optional<std::string> base = manifest_member(text, "base");
    if (!base.has_value())
        return found;
    const std::optional<std::string> variant = manifest_member(text, "base-variant");
    std::optional<ThemeBaseChoice> choice = base_named(*base);
    if (choice.has_value() && (*choice).kind == BaseKind::depth && variant.has_value() && *variant == "color")
        choice = base_named("color");
    if (!choice.has_value())
        found.unknown = *base;
    found.base = choice;
    return found;
}

bool write_manifest_base(const std::filesystem::path &sheet, std::string_view sheet_bytes,
                         const ThemeBaseChoice &base) {
    const std::filesystem::path manifest_path = sheet.parent_path() / "theme.json";
    std::error_code ignored{};
    if (std::filesystem::exists(manifest_path, ignored) && !read_manifest_base(sheet).written_by_editor)
        return false;
    const std::string manifest = sheet_manifest(utf8_name(sheet), sheet_bytes, base);
    std::ofstream out(manifest_path, std::ios::binary | std::ios::trunc);
    if (!out)
        throw std::runtime_error("Cannot write the manifest beside the sheet");
    out.write(manifest.data(), static_cast<std::streamsize>(manifest.size()));
    out.close();
    if (!out)
        throw std::runtime_error("Cannot write the manifest beside the sheet");
    return true;
}

} // namespace theme_editor
