// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar
#include "malkuth_branding.hpp"
#include <vector>

namespace malkuth_branding {
namespace gf = gui_forms;

std::string branded_title(std::string_view tool_name) {
    std::string title{};
    if (!tool_name.empty()) {
        title += tool_name;
        title += " - ";
    }
    title += vendor_title;
    return title;
}

std::shared_ptr<gf::Label> make_licence_line(gf::StableId id) {
    std::shared_ptr<gf::Label> line = gf::make_control<gf::Label>(std::move(id));
    (*line).use_mnemonic = false;
    (*line).text = std::string(licence_text);
    (*line).classes = std::vector<std::string>{std::string(licence_line_class)};
    return line;
}

} // namespace malkuth_branding
