// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 Joshuah Rainstar

#include "tool_arguments.hpp"

#include <charconv>
#include <cstdint>
#include <system_error>
#include <utility>

namespace winforms_converter {

namespace {

// A cursor over the arguments' bytes.
class JsonCursor final {
public:
    explicit JsonCursor(std::string_view json) noexcept : json_(json) {}

    void skip_space() noexcept {
        while (at_ < json_.size() &&
               (json_[at_] == ' ' || json_[at_] == '\t' || json_[at_] == '\n' || json_[at_] == '\r')) {
            at_ = at_ + 1U;
        }
    }

    [[nodiscard]] bool done() const noexcept { return at_ >= json_.size(); }
    [[nodiscard]] char peek() const noexcept { return at_ < json_.size() ? json_[at_] : '\0'; }

    [[nodiscard]] bool take(char expected) noexcept {
        skip_space();
        if (peek() != expected) return false;
        at_ = at_ + 1U;
        return true;
    }

    // A string, its escapes decoded to UTF-8.
    [[nodiscard]] bool string(std::string& out) {
        if (!take('"')) return false;
        while (at_ < json_.size()) {
            const char byte = json_[at_];
            at_ = at_ + 1U;
            if (byte == '"') return true;
            if (static_cast<unsigned char>(byte) < 0x20U) return false;
            if (byte != '\\') {
                out.push_back(byte);
                continue;
            }
            if (at_ >= json_.size()) return false;
            const char escape = json_[at_];
            at_ = at_ + 1U;
            switch (escape) {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u': {
                std::uint32_t code = 0U;
                if (!hex4(code)) return false;
                if (code >= 0xD800U && code <= 0xDBFFU) {
                    std::uint32_t low = 0U;
                    if (!(take_raw('\\') && take_raw('u') && hex4(low)) || low < 0xDC00U || low > 0xDFFFU) {
                        return false;
                    }
                    code = 0x10000U + ((code - 0xD800U) << 10U) + (low - 0xDC00U);
                } else if (code >= 0xDC00U && code <= 0xDFFFU) {
                    return false;
                }
                append_utf8(code, out);
                break;
            }
            default: return false;
            }
        }
        return false;
    }

    [[nodiscard]] bool number(double& out) noexcept {
        skip_space();
        const std::size_t start = at_;
        while (at_ < json_.size()) {
            const char byte = json_[at_];
            const bool part = (byte >= '0' && byte <= '9') || byte == '-' || byte == '+' || byte == '.' ||
                              byte == 'e' || byte == 'E';
            if (!part) break;
            at_ = at_ + 1U;
        }
        if (start == at_) return false;
        const char* const first = json_.data() + start;
        const char* const last = json_.data() + at_;
        const std::from_chars_result read = std::from_chars(first, last, out);
        const bool whole = read.ec == std::errc() && read.ptr == last;
        return whole;
    }

    [[nodiscard]] bool word(std::string_view expected) noexcept {
        skip_space();
        if (json_.substr(at_, expected.size()) != expected) return false;
        at_ = at_ + expected.size();
        return true;
    }

    // Skips one value of any kind; nesting deeper than `depth` is refused.
    [[nodiscard]] bool skip_value(std::size_t depth) {
        if (depth == 0U) return false;
        skip_space();
        const char first = peek();
        if (first == '"') {
            std::string ignored{};
            return string(ignored);
        }
        if (first == '{' || first == '[') {
            const char close = first == '{' ? '}' : ']';
            at_ = at_ + 1U;
            if (take(close)) return true;
            // A bounded walk: each round consumes at least one byte.
            while (!done()) {
                if (first == '{') {
                    std::string ignored{};
                    if (!string(ignored) || !take(':')) return false;
                }
                if (!skip_value(depth - 1U)) return false;
                if (take(close)) return true;
                if (!take(',')) return false;
            }
            return false;
        }
        if (first == 't') return word("true");
        if (first == 'f') return word("false");
        if (first == 'n') return word("null");
        double ignored = 0.0;
        return number(ignored);
    }

private:
    [[nodiscard]] bool take_raw(char expected) noexcept {
        if (peek() != expected) return false;
        at_ = at_ + 1U;
        return true;
    }

    [[nodiscard]] bool hex4(std::uint32_t& code) noexcept {
        if (at_ + 4U > json_.size()) return false;
        for (std::size_t index = 0U; index < 4U; ++index) {
            const char byte = json_[at_ + index];
            std::uint32_t digit = 0U;
            if (byte >= '0' && byte <= '9') {
                digit = static_cast<std::uint32_t>(byte - '0');
            } else if (byte >= 'a' && byte <= 'f') {
                digit = static_cast<std::uint32_t>(byte - 'a') + 10U;
            } else if (byte >= 'A' && byte <= 'F') {
                digit = static_cast<std::uint32_t>(byte - 'A') + 10U;
            } else {
                return false;
            }
            code = (code << 4U) | digit;
        }
        at_ = at_ + 4U;
        return true;
    }

    static void append_utf8(std::uint32_t code, std::string& out) {
        if (code < 0x80U) {
            out.push_back(static_cast<char>(code));
        } else if (code < 0x800U) {
            out.push_back(static_cast<char>(0xC0U | (code >> 6U)));
            out.push_back(static_cast<char>(0x80U | (code & 0x3FU)));
        } else if (code < 0x10000U) {
            out.push_back(static_cast<char>(0xE0U | (code >> 12U)));
            out.push_back(static_cast<char>(0x80U | ((code >> 6U) & 0x3FU)));
            out.push_back(static_cast<char>(0x80U | (code & 0x3FU)));
        } else {
            out.push_back(static_cast<char>(0xF0U | (code >> 18U)));
            out.push_back(static_cast<char>(0x80U | ((code >> 12U) & 0x3FU)));
            out.push_back(static_cast<char>(0x80U | ((code >> 6U) & 0x3FU)));
            out.push_back(static_cast<char>(0x80U | (code & 0x3FU)));
        }
    }

    std::string_view json_;
    std::size_t at_{};
};

} // namespace

bool ToolArguments::read(std::string_view json) {
    members_.clear();
    error_.clear();
    JsonCursor cursor(json);
    std::vector<Member> members{};
    bool read = cursor.take('{');
    bool closed = read && cursor.take('}');
    if (read && !closed) {
        // A bounded walk: each member consumes at least one byte.
        while (read && !cursor.done()) {
            Member member{};
            read = cursor.string(member.name) && cursor.take(':');
            if (!read) break;
            cursor.skip_space();
            if (cursor.peek() == '"') {
                member.is_text = cursor.string(member.text);
                read = member.is_text;
            } else if (cursor.peek() == '-' || (cursor.peek() >= '0' && cursor.peek() <= '9')) {
                member.is_number = cursor.number(member.number);
                read = member.is_number;
            } else {
                read = cursor.skip_value(maximum_argument_depth);
            }
            if (!read) break;
            members.push_back(std::move(member));
            closed = cursor.take('}');
            if (closed) break;
            read = cursor.take(',');
        }
    }
    cursor.skip_space();
    if (!read || !closed || !cursor.done()) {
        error_ = "the arguments are not one JSON object";
        return false;
    }
    members_ = std::move(members);
    return true;
}

const ToolArguments::Member* ToolArguments::find(std::string_view name) const noexcept {
    for (const Member& member : members_) {
        if (member.name == name) return &member;
    }
    return nullptr;
}

std::optional<std::string> ToolArguments::text(std::string_view name) const {
    const Member* const member = find(name);
    if (member == nullptr || !(*member).is_text) return std::nullopt;
    return (*member).text;
}

std::string ToolArguments::text_or_empty(std::string_view name) const {
    const std::optional<std::string> found = text(name);
    std::string value = found ? *found : std::string();
    return value;
}

std::optional<double> ToolArguments::number(std::string_view name) const {
    const Member* const member = find(name);
    if (member == nullptr || !(*member).is_number) return std::nullopt;
    return (*member).number;
}

} // namespace winforms_converter
