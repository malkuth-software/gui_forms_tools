// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#include "sheet_manifest.hpp"
#include "sheet_compiler.hpp"
#include <stx_json/json.hpp>
#include <stx_json/writer.hpp>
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

// The string member `name` of `object`, borrowed from `document`; none when
// it is absent or not a string.
std::optional<std::string_view> member_text(const stx_json::Document &document, stx_json::ValueRef object,
                                            std::string_view name) {
    const std::optional<stx_json::ValueRef> value = document.member(object, name);
    if (!value.has_value())
        return std::nullopt;
    return document.string(*value);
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
    std::string manifest{};
    stx_json::Writer writer(manifest);
    writer.begin_object();
    writer.member_string("format", "gui-forms-theme/2");
    writer.member_string("name", package_name_of(sheet_file));
    writer.member_string("version", "1.0.0");
    writer.member_string("engine", ">=0.3");
    writer.member_string("provenance", editor_manifest_provenance);
    writer.member_string("base", spelled.base);
    if (!spelled.variant.empty())
        writer.member_string("base-variant", spelled.variant);
    writer.key("sheet");
    writer.begin_object();
    writer.member_string("path", package_sheet_path(sheet_file));
    writer.member_string("sha256", gf::sha256_hex(gf::sha256_of_text(sheet_bytes)));
    writer.end_object();
    writer.end_object();
    if (!writer.complete())
        throw std::runtime_error("Cannot write the manifest for " + std::string(sheet_file));
    manifest.push_back('\n');
    return manifest;
}

ManifestBase read_manifest_base(const std::filesystem::path &sheet) {
    ManifestBase found{};
    const std::filesystem::path manifest_path = sheet.parent_path() / "theme.json";
    std::error_code ignored{};
    if (!std::filesystem::is_regular_file(manifest_path, ignored))
        return found;
    found.present = true;
    const std::string text = text_of(manifest_path);
    stx_json::ReadResult result = stx_json::read(text);
    const stx_json::Document *const document = result.document();
    if (document == nullptr || !(*document).is((*document).root(), stx_json::Kind::object)) {
        found.malformed = true;
        return found;
    }
    const stx_json::Document &manifest = *document;
    const stx_json::ValueRef root = manifest.root();
    const std::optional<std::string_view> provenance = member_text(manifest, root, "provenance");
    found.written_by_editor = provenance.has_value() && *provenance == editor_manifest_provenance;
    const std::optional<stx_json::ValueRef> sheet_member = manifest.member(root, "sheet");
    const std::optional<std::string_view> path =
        sheet_member.has_value() ? member_text(manifest, *sheet_member, "path") : std::nullopt;
    found.names_sheet = path.has_value() && *path == package_sheet_path(utf8_name(sheet));
    if (!found.names_sheet)
        return found;
    const std::optional<std::string_view> named = member_text(manifest, root, "base");
    if (!named.has_value())
        return found;
    const std::optional<std::string_view> variant = member_text(manifest, root, "base-variant");
    std::optional<ThemeBaseChoice> choice = base_named(*named);
    if (choice.has_value() && (*choice).kind == BaseKind::depth && variant.has_value() && *variant == "color")
        choice = base_named("color");
    if (!choice.has_value())
        found.unknown = std::string(*named);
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
