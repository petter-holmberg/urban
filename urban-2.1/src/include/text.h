#pragma once

#include <charconv>
#include <format>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace urban {
template <typename... Args>
void format_to(std::string& output, std::format_string<Args...> format, Args&&... args)
{
    output.clear();
    std::format_to(std::back_inserter(output), format, std::forward<Args>(args)...);
}

// Map TIME historically accepts whitespace, a sign and a numeric prefix.
inline int parse_decimal_prefix(std::string_view text)
{
    const auto start = text.find_first_not_of(" \t\n\r\f\v");
    if (start == std::string_view::npos) return 0;
    text.remove_prefix(start);
    if (text.front() == '+') {
        text.remove_prefix(1);
        if (text.empty() || text.front() < '0' || text.front() > '9') return 0;
    }
    int value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec == std::errc::result_out_of_range) throw std::runtime_error("Map integer is out of range");
    return result.ec == std::errc::invalid_argument ? 0 : value;
}
}
