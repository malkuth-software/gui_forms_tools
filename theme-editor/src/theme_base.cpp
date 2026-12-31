// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#include "theme_base.hpp"

namespace theme_editor {
namespace gf = gui_forms;

namespace {

// GUI.Theme's id, from the registry's own spelling.
std::string_view house_id() noexcept {
    const std::string_view id = gf::familiar_theme_id(gf::FamiliarTheme::gui_theme);
    return id;
}

bool is_house(const gf::BuiltInTheme &theme) noexcept {
    const bool house = theme.familiar == stxlib::Optional<gf::FamiliarTheme>::of(gf::FamiliarTheme::gui_theme);
    return house;
}

ThemeBaseChoice registered_choice(const gf::BuiltInTheme &theme) {
    ThemeBaseChoice choice{};
    choice.kind = BaseKind::registered;
    choice.id = theme.id;
    choice.title = std::string(theme.title);
    return choice;
}

ThemeBaseChoice house_choice(BaseKind kind) {
    ThemeBaseChoice choice{};
    choice.kind = kind;
    choice.id = house_id();
    choice.title = kind == BaseKind::color ? "GUI.Theme Color" : "GUI.Theme Depth";
    return choice;
}

} // namespace

ThemeBaseChoice standing_alone() {
    ThemeBaseChoice choice{};
    choice.kind = BaseKind::none;
    choice.title = "None (stands alone)";
    return choice;
}

ThemeBaseChoice new_sheet_base() {
    const ThemeBaseChoice choice = house_choice(BaseKind::depth);
    return choice;
}

std::vector<ThemeBaseChoice> theme_base_choices() {
    std::vector<ThemeBaseChoice> choices{};
    choices.push_back(standing_alone());
    choices.push_back(house_choice(BaseKind::depth));
    choices.push_back(house_choice(BaseKind::color));
    for (const gf::BuiltInTheme &theme : gf::built_in_themes()) {
        if (!is_house(theme))
            choices.push_back(registered_choice(theme));
    }
    return choices;
}

std::optional<ThemeBaseChoice> base_named(std::string_view word) {
    if (word == "none")
        return standing_alone();
    if (word == "depth")
        return house_choice(BaseKind::depth);
    if (word == "color")
        return house_choice(BaseKind::color);
    const gf::BuiltInTheme *const theme = gf::built_in_theme_named(word);
    if (theme == nullptr)
        return std::nullopt;
    if (is_house(*theme))
        return house_choice(BaseKind::depth);
    return registered_choice(*theme);
}

void apply_base(const ThemeBaseChoice &base, gf::ThemeCompileOptions &options) {
    options.bare_base = base.kind == BaseKind::none;
    options.base_theme = base.kind == BaseKind::none ? std::string_view{} : base.id;
    options.accent_seeding = gf::ThemeAccentSeeding{};
    if (base.kind == BaseKind::color) {
        options.accent_seeding.derivation = gf::ThemeAccentDerivation::gui_theme;
        options.accent_seeding.mode = gf::GuiThemeMode::color;
    }
}

} // namespace theme_editor
