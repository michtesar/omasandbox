#pragma once

#include <charconv>
#include <string>

// Numbers in the app's own files always use a point. strtod() follows the
// desktop's language, where 0.5 may be the number 0 and some leftover text,
// so nothing here goes through it. Returns 0 for what isn't a number, and
// sets `rest` to whatever followed it.
inline double parseNumber(const std::string &text, std::string *rest = nullptr) {
    const char *begin = text.data(), *end = begin + text.size();
    if (begin != end && *begin == '+')
        ++begin;
    double value = 0;
    const auto [stop, error] = std::from_chars(begin, end, value);
    if (rest)
        *rest = error == std::errc() ? std::string(stop, end) : text;
    return error == std::errc() ? value : 0;
}
